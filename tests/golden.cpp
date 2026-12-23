// =============================================================================
// GOLDEN FILE TESTS
// =============================================================================
// Runs the synthetic layouts, calendars and feeds in tests/fixtures through
// LayoutFromJson and LayoutToJson, IcsEvents and ParseFeed, and compares what
// comes out with the golden file beside each, and checks what SeedLayout
// and the template first make; included by run.cpp after unit_ics.cpp,
// whose Wall and ShowTime it uses.

// A layout fixture: `exact` ones must come back byte for byte, and the others
// are compared with their .golden.json, what today's code makes of them.
struct LayoutFixture {
    wchar_t const* name;
    bool exact;
};
const LayoutFixture kLayoutFixtures[] = {
    {L"layout-minimal", true},  // what the template first saves
    {L"layout-full", true},     // every tile kind and every saved option
    {L"layout-legacy", false},  // hand-written: old, sparse and out of range
};

// A calendar fixture and the window it is expanded over, in Unix seconds.
struct IcsFixture {
    wchar_t const* name;
    int64_t from, to;
};
const IcsFixture kIcsFixtures[] = {
    {L"ics-basic", Wall(2026, 3, 2), Wall(2026, 3, 9)},
    {L"ics-recurring", Wall(2026, 3, 1), Wall(2026, 4, 1)},
    // Spans the test zone's change on 5 April and Europe's on 29 March.
    {L"ics-zones", Wall(2026, 3, 25), Wall(2026, 4, 8)},
};

// The feed fixtures, each a .xml with a .items.txt golden.
constexpr wchar_t const* kFeedFixtures[] = {
    L"feed-rss", L"feed-atom", L"feed-rdf",
    L"feed-doctype",  // a DOCTYPE with a subset that nothing uses: parses
    L"feed-dtd",      // entities its DOCTYPE declares: refused
};


// LAYOUT ROUND TRIP TEST
// Checks that each layout fixture read by LayoutFromJson and written by
// LayoutToJson comes back unchanged, or as its golden says, and that a
// second trip changes nothing more.
TEST(Golden_LayoutRoundTrip) {
    for (auto const& fixture : kLayoutFixtures) {
        std::wstring name = fixture.name;
        std::string text = ReadFixture(name + L".json");
        int cells = 0;
        std::optional<Layout> layout = LayoutFromJson(text, cells);
        CHECK(layout.has_value());
        if (!layout) continue;
        std::string out = LayoutToJson(*layout, cells);
        if (fixture.exact) {
            g_test.checks++;
            if (out != text) {
                Fail(__FILE__, __LINE__,
                     winrt::to_string(name) + ".json does not round-trip");
                PrintDiff(text, out);
            }
        } else {
            CheckGolden(name + L".golden.json", out);
        }
        int again = 0;
        std::optional<Layout> second = LayoutFromJson(out, again);
        CHECK(second && again == cells && LayoutToJson(*second, again) == out);
    }
}


// LAYOUT PARSE FAILURE TEST
// Checks which texts LayoutFromJson refuses and which it reads as an empty
// layout.
TEST(LayoutFromJson_BadText) {
    int cells = 0;
    CHECK(!LayoutFromJson("", cells));
    CHECK(!LayoutFromJson("{\"groups\":[", cells));
    CHECK(!LayoutFromJson("[]", cells));
    // A file of NUL bytes, as an interrupted save by an older build left,
    // fails like any bad text, which LoadLayout moves aside.
    CHECK(!LayoutFromJson(std::string(16, '\0'), cells));
    std::optional<Layout> empty = LayoutFromJson("{}", cells);
    CHECK(empty && empty->groups.empty() && empty->columns == 2 && cells == 6);
    // A value of the wrong type throws rather than taking its default, which
    // LoadLayout catches.
    bool threw = false;
    try {
        LayoutFromJson("{\"groups\":[{\"tiles\":[42]}]}", cells);
    } catch (winrt::hresult_error const&) {
        threw = true;
    }
    CHECK(threw);
}


// SEEDED LAYOUT TEST
// Checks that SeedLayout keeps every appearance choice, the column count and
// tiles per group made before the first layout existed, saving nothing until
// the welcome screen's template fills it, and that LayoutPath answers the
// same file in the run's own folder each time.
TEST(SeedLayout_KeepsAppearanceChoices) {
    std::wstring path = LayoutPath();
    CHECK(path.starts_with(g_test.temp) &&
          path.ends_with(L"\\MetrologyStartMenu\\layout.json"));
    CHECK_EQ(LayoutPath(), path);
    CHECK_EQ(LayoutPath(true), path);
    CHECK(GetFileAttributesW(path.substr(0, path.rfind(L'\\')).c_str()) &
          FILE_ATTRIBUTE_DIRECTORY);

    Layout kept = g_layout;
    bool loaded = g_layoutLoaded;
    auto names = g_names;
    TileGrid grid = g_grid;
    g_layout = Layout();
    g_names = {{L"MSEdge", L"Edge"}};
    // SaveLayout arranges the group, which the test exe's grid of 0 cells
    // cannot hold.
    g_grid.cells = 6;
    // Value 1 is each choice's second option, not the default.
    for (auto const& choice : kChoices) g_layout.*choice.field = 1;
    g_layout.height = 700;
    g_layout.columns = 3;
    g_layout.groupCells = 8;
    SeedLayout();
    for (auto const& choice : kChoices) {
        CHECK_EQ(g_layout.*choice.field, 1);
    }
    CHECK_EQ(g_layout.height, 700.0);
    CHECK_EQ(g_layout.columns, 3);
    CHECK_EQ(g_layout.groupCells, 8);
    CHECK(g_layout.groups.empty());
    CHECK(g_welcomeDue);
    CHECK(GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES);
    // What the welcome screen's Start with Life at a glance does.
    auto offer = TemplateOffer();
    ImportLayout(g_layout, offer->layout, offer->cells, kImportGroups,
                 TileInstalled);
    g_layoutLoaded = true;
    SaveLayout();
    CHECK_EQ(g_layout.groups.size(), 1u);
    CHECK(ReadBytes(path).value_or("").find("\"iconStyle\":\"glass\"") !=
          std::string::npos);
    DeleteFileW(path.c_str());
    g_welcomeDue = false;
    g_layout = std::move(kept);
    g_layoutLoaded = loaded;
    g_names = std::move(names);
    g_grid = grid;
}


// CALENDAR GOLDEN TEST
// Checks each calendar fixture's occurrences in its window, in UTC, against
// its .events.txt golden.
TEST(Golden_IcsEvents) {
    for (auto const& fixture : kIcsFixtures) {
        std::wstring name = fixture.name;
        // Decoded as FetchCalendar does, byte order mark dropped.
        std::wstring text(winrt::to_hstring(ReadFixture(name + L".ics")));
        if (!text.empty() && text[0] == 0xFEFF) text.erase(0, 1);
        std::wstring calendar;
        auto events = IcsEvents(text, fixture.from, fixture.to, &calendar);
        std::string out = "calendar: " + winrt::to_string(calendar) + "\n" +
                          "window: " + ShowTime(fixture.from) + "Z to " +
                          ShowTime(fixture.to) + "Z\n" +
                          "events: " + std::to_string(events.size()) + "\n";
        for (auto const& e : events) {
            out += ShowTime(e.start) + "Z  " + ShowTime(e.end) + "Z  " +
                   (e.allDay ? "all-day  " : "timed    ") +
                   winrt::to_string(e.title);
            if (!e.location.empty()) out += " @ " + winrt::to_string(e.location);
            out += "\n";
        }
        CheckGolden(name + L".events.txt", out);
    }
}


// FEED GOLDEN TEST
// Checks each feed fixture's parsed title, site and items against its
// .items.txt golden, a refused one's starting with its error.
TEST(Golden_ParseFeed) {
    for (auto name : kFeedFixtures) {
        Feed feed;
        std::string out;
        try {
            ParseFeed(ReadFixture(std::wstring(name) + L".xml"), feed);
        } catch (winrt::hresult_error const& e) {
            char code[32];
            snprintf(code, sizeof(code), "%08X", (unsigned)e.code().value);
            out += std::string("parse failed: ") + code + "\n";
        }
        out += "title: " + winrt::to_string(feed.title) + "\n" +
               "site: " + winrt::to_string(feed.site) + "\n" +
               "items: " + std::to_string(feed.items.size()) + "\n";
        for (auto const& item : feed.items) {
            out += "---\ntitle: " + winrt::to_string(item.title) +
                   "\nlink: " + winrt::to_string(item.link) +
                   "\nimage: " + winrt::to_string(item.image) +
                   "\npublished: " + std::to_string(item.published) +
                   (item.published ? " (" + ShowTime(item.published) + "Z)" : "") +
                   "\ndescription: " + winrt::to_string(item.description) + "\n";
        }
        CheckGolden(std::wstring(name) + L".items.txt", out);
    }
}


// FEED PARSE FAILURE TEST
// Checks that ParseFeed throws on text that is not XML and reads a document
// with no items as an empty feed.
TEST(ParseFeed_BadAndEmptyDocuments) {
    for (char const* body : {"", "not xml", "<rss><channel><title>x</title>"}) {
        Feed feed;
        bool threw = false;
        try {
            ParseFeed(body, feed);
        } catch (winrt::hresult_error const&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(feed.items.empty());
    }
    Feed feed;
    ParseFeed("<rss><channel><title>Only a title</title></channel></rss>", feed);
    CHECK_EQ(feed.title, L"Only a title");
    CHECK(feed.items.empty());
    // Any other root is read as a channel of its own.
    Feed html;
    ParseFeed("<html><title>A page</title><item><title>x</title></item></html>", html);
    CHECK_EQ(html.title, L"A page");
    CHECK_EQ(html.items.size(), 1u);
}


// FEED LINK AND IMAGE TEST
// Checks that ParseFeed keeps an item's link and image only when they are
// web URLs, trimmed, and takes the first image candidate that is one.
TEST(ParseFeed_KeepsWebLinksAndImagesOnly) {
    // Parses a feed of one item with `inner` inside it.
    auto item = [](std::string const& inner) {
        Feed feed;
        ParseFeed("<rss xmlns:media=\"http://search.yahoo.com/mrss/\"><channel>"
                  "<item><title>t</title>" + inner + "</item></channel></rss>",
                  feed);
        CHECK_EQ(feed.items.size(), 1u);
        return feed.items.empty() ? FeedItem() : feed.items[0];
    };
    CHECK_EQ(item("<link> HTTPS://a.com/p\n</link>").link, L"HTTPS://a.com/p");
    for (auto link : {"file:///C:/Windows/System32/calc.exe", "C:\\Windows\\notepad.exe",
                      "\\\\server\\share\\a.exe", "ms-settings:display",
                      "javascript:alert(1)", "search-ms:query=x", "/relative",
                      "https://", ""}) {
        CHECK_EQ(item(std::string("<link>") + link + "</link>").link, L"");
    }
    CHECK_EQ(item("<enclosure url=\" https://a.com/i.jpg \"/>").image,
             L"https://a.com/i.jpg");
    for (auto image : {"file://server/share/i.jpg", "file:///C:/i.jpg",
                       "\\\\server\\share\\i.jpg", "/i.jpg", "ms-appx:///i.jpg"}) {
        CHECK_EQ(item(std::string("<enclosure url=\"") + image + "\"/>").image, L"");
    }
    // A thumbnail that is no web URL gives way to an enclosure that is.
    CHECK_EQ(item("<media:thumbnail url=\"file://server/share/t.jpg\"/>"
                  "<enclosure url=\"https://a.com/e.jpg\"/>").image,
             L"https://a.com/e.jpg");
    CHECK_EQ(item("<media:thumbnail url=\"https://a.com/t.jpg\"/>"
                  "<enclosure url=\"https://a.com/e.jpg\"/>").image,
             L"https://a.com/t.jpg");
}


// DOCTYPE STRIPPER TEST
// Checks that StripDoctype cuts a DOCTYPE out of the prolog, subset and
// all, and leaves alone a body without one, one after the root and one
// that never ends.
TEST(StripDoctype_PrologOnly) {
    CHECK_EQ(StripDoctype("<!DOCTYPE rss><rss/>"), "<rss/>");
    CHECK_EQ(StripDoctype("<?xml version=\"1.0\"?><!DOCTYPE rss [<!ENTITY a \"b\">]>"
                          "<rss/>"),
             "<?xml version=\"1.0\"?><rss/>");
    CHECK_EQ(StripDoctype("\xEF\xBB\xBF<?xml version=\"1.0\"?>\r\n<!-- c -->\n"
                          "<!DOCTYPE rss SYSTEM \"a>b.dtd\">\n<rss/>"),
             "\xEF\xBB\xBF<?xml version=\"1.0\"?>\r\n<!-- c -->\n\n<rss/>");
    CHECK_EQ(StripDoctype("<!DOCTYPE rss PUBLIC '-//X//\"Y\">' \"x.dtd\" >\n<rss/>"),
             "\n<rss/>");
    // A "]", a ">" or a quote inside a literal, comment or instruction of the
    // subset ends nothing.
    CHECK_EQ(StripDoctype("<!DOCTYPE r [<!ENTITY a \"]>\"><!-- ]> ' --><?p ]> \"?>"
                          "<!ELEMENT r ANY>] ><r>&a;</r>"),
             "<r>&a;</r>");
    // Only the first, and only before the root.
    CHECK_EQ(StripDoctype("<!DOCTYPE a><!DOCTYPE b><a/>"), "<!DOCTYPE b><a/>");
    for (std::string same :
         {"", "<rss/>", "  <rss><!DOCTYPE rss></rss>", "<!-- <!DOCTYPE rss> --><rss/>",
          "<!doctype rss><rss/>", "text <!DOCTYPE rss><rss/>",
          "<!DOCTYPE rss", "<!DOCTYPE rss [<!ENTITY a \"b\">]", "<!DOCTYPE rss [ ><rss/>",
          "<!DOCTYPE rss SYSTEM \"x><rss/>", "<!DOCTYPE rss [<!-- ]><rss/>",
          "<!-- never closed <!DOCTYPE rss><rss/>", "<?xml <!DOCTYPE rss><rss/>"}) {
        CHECK_EQ(StripDoctype(same), same);
    }
}


// DOCTYPE STRIPPER BOUND TEST
// Checks that StripDoctype stays linear on 4 MB of quotes, brackets and
// comment openers after a DOCTYPE that never ends.
TEST(StripDoctype_LongUnclosedInput) {
    for (std::string unit : {"\"", "'\"", "[", "[]", "<!--", "<?", "[<!---->", " "}) {
        std::string body = "<?xml version=\"1.0\"?><!DOCTYPE rss ";
        while (body.size() < (4u << 20)) body += unit;
        ULONGLONG began = GetTickCount64();
        std::string out = StripDoctype(body);
        CHECK(GetTickCount64() - began < 2000);
        CHECK(out == body);
    }
}


// FEED DOCTYPE TEST
// Checks that ParseFeed reads a feed under a DOCTYPE and refuses one whose
// text uses an entity that DOCTYPE declared, expanding none of it.
TEST(ParseFeed_DoctypeCutOut) {
    Feed plain;
    ParseFeed("<!DOCTYPE rss SYSTEM \"rss.dtd\"><rss><channel><title>T &amp; t"
              "</title></channel></rss>", plain);
    CHECK_EQ(plain.title, L"T & t");
    // Ten levels of ten, a billion characters were its entities expanded.
    std::string bomb = "<!DOCTYPE rss [<!ENTITY e0 \"0123456789\">";
    for (int i = 1; i <= 9; i++) {
        std::string prev = "&e" + std::to_string(i - 1) + ";";
        bomb += "<!ENTITY e" + std::to_string(i) + " \"";
        for (int k = 0; k < 10; k++) bomb += prev;
        bomb += "\">";
    }
    bomb += "]><rss><channel><title>&e9;</title></channel></rss>";
    Feed feed;
    bool threw = false;
    ULONGLONG began = GetTickCount64();
    try {
        ParseFeed(bomb, feed);
    } catch (winrt::hresult_error const&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(feed.title.empty());
    CHECK(GetTickCount64() - began < 2000);
    // A declaration that never ends stays, and the parser refuses it.
    threw = false;
    try {
        ParseFeed("<!DOCTYPE rss [<!ENTITY a \"b\"><rss><channel/></rss>", feed);
    } catch (winrt::hresult_error const&) {
        threw = true;
    }
    CHECK(threw);
}
