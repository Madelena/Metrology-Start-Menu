// =============================================================================
// GOLDEN FILE TESTS
// =============================================================================
// Runs the synthetic layouts, calendars and feeds in tests/fixtures through
// LayoutFromJson and LayoutToJson, IcsEvents and ParseFeed, and compares what
// comes out with the golden file beside each; included by run.cpp after
// unit_ics.cpp, whose Wall and ShowTime it uses.

// A layout fixture: `exact` ones must come back byte for byte, and the others
// are compared with their .golden.json, what today's code makes of them.
struct LayoutFixture {
    wchar_t const* name;
    bool exact;
};
const LayoutFixture kLayoutFixtures[] = {
    {L"layout-minimal", true},  // what SeedLayout first saves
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
constexpr wchar_t const* kFeedFixtures[] = {L"feed-rss", L"feed-atom", L"feed-rdf",
                                            L"feed-dtd"};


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
    // TODO: #68 tells an unreadable layout from a missing one; today a file
    // of NUL bytes, as an interrupted save leaves, fails like any bad text.
    CHECK(!LayoutFromJson(std::string(16, '\0'), cells));
    std::optional<Layout> empty = LayoutFromJson("{}", cells);
    CHECK(empty && empty->groups.empty() && empty->columns == 2 && cells == 6);
    // A value of the wrong type throws rather than taking its default.
    bool threw = false;
    try {
        LayoutFromJson("{\"groups\":[{\"tiles\":[42]}]}", cells);
    } catch (winrt::hresult_error const&) {
        threw = true;
    }
    CHECK(threw);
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
// Checks each feed fixture's parsed title and items against its .items.txt
// golden.
//
// TODO: feed-dtd's golden holds today's defect, to be rewritten with -Update
// by #73, which refuses it.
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
