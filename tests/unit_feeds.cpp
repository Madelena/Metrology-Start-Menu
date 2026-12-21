// =============================================================================
// FEED TESTS
// =============================================================================
// Pins which link and items ParseFeed takes, what LiveFingerprint covers of a
// feed, FetchGuarded's answer to a throw, and two readers beside them,
// ReadNoteText and TileExe; included by run.cpp after golden.cpp, which
// checks whole feed documents.


// ATOM LINK TEST
// Checks that an Atom entry's link is its alternate or rel-less one wherever
// it comes, and its first of any kind only when it has neither.
TEST(ParseFeed_AtomPrefersAlternateLink) {
    // Parses an Atom feed of one entry with `links` inside it.
    auto link = [](std::string const& links) {
        Feed feed;
        ParseFeed("<feed xmlns=\"http://www.w3.org/2005/Atom\"><entry>"
                  "<title>t</title>" + links + "</entry></feed>", feed);
        CHECK_EQ(feed.items.size(), 1u);
        return feed.items.empty() ? std::wstring() : feed.items[0].link;
    };
    CHECK_EQ(link("<link rel=\"replies\" href=\"https://a.com/comments\"/>"
                  "<link rel=\"alternate\" href=\"https://a.com/post\"/>"),
             L"https://a.com/post");
    CHECK_EQ(link("<link rel=\"self\" href=\"https://a.com/self\"/>"
                  "<link href=\" https://a.com/plain \"/>"
                  "<link rel=\"alternate\" href=\"https://a.com/post\"/>"),
             L"https://a.com/plain");
    CHECK_EQ(link("<link rel=\"enclosure\" href=\"https://a.com/a.mp3\"/>"
                  "<link rel=\" Alternate \" href=\"https://a.com/post\"/>"),
             L"https://a.com/post");
    CHECK_EQ(link("<link rel=\"alternate\"/>"
                  "<link rel=\"related\" href=\"https://a.com/related\"/>"
                  "<link rel=\"via\" href=\"https://a.com/via\"/>"),
             L"https://a.com/related");
    // The one taken is still dropped when it is not a web URL.
    CHECK_EQ(link("<link rel=\"replies\" href=\"https://a.com/comments\"/>"
                  "<link href=\"/relative\"/>"),
             L"");
    CHECK_EQ(link(""), L"");
}


// RSS 1.0 TEST
// Checks that ParseFeed reads items beside the channel, after any inside
// it, and still stops at 5.
TEST(ParseFeed_ReadsItemsBesideTheChannel) {
    // Makes `n` items titled from `first` up.
    auto items = [](int first, int n) {
        std::string text;
        for (int i = first; i < first + n; i++) {
            text += "<item><title>" + std::to_string(i) + "</title></item>";
        }
        return text;
    };
    Feed rdf;
    ParseFeed("<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\""
              " xmlns=\"http://purl.org/rss/1.0/\"><channel><title>T</title>"
              "<items/></channel>" + items(1, 7) + "</rdf:RDF>", rdf);
    CHECK_EQ(rdf.title, L"T");
    CHECK_EQ(rdf.items.size(), 5u);
    if (rdf.items.size() == 5) CHECK_EQ(rdf.items[4].title, L"5");

    Feed mixed;
    ParseFeed("<rss><channel><title>T</title>" + items(1, 2) + "</channel>" +
              items(3, 1) + "</rss>", mixed);
    CHECK_EQ(mixed.items.size(), 3u);
    if (mixed.items.size() == 3) CHECK_EQ(mixed.items[2].title, L"3");
}


// FEED FINGERPRINT TEST
// Checks that LiveFingerprint changes with any shown item's title, link,
// image or description, and not with a feed's fetch and parse times.
TEST(LiveFingerprint_CoversEveryFeedItem) {
    LiveSnapshot snap;
    Feed& feed = snap.feeds[L"https://a.com/feed"];
    feed.items = {{L"one", L"https://a.com/1", L"https://a.com/1.jpg", L"first"},
                  {L"two", L"https://a.com/2", L"https://a.com/2.jpg", L"second"}};
    std::wstring before = LiveFingerprint(snap, true);
    CHECK_EQ(LiveFingerprint(snap, true), before);
    feed.fetched = feed.parsed = 12345;
    CHECK_EQ(LiveFingerprint(snap, true), before);
    for (auto field : {&FeedItem::title, &FeedItem::link, &FeedItem::image,
                       &FeedItem::description}) {
        for (size_t i = 0; i < feed.items.size(); i++) {
            std::wstring kept = feed.items[i].*field;
            feed.items[i].*field += L"x";
            CHECK(LiveFingerprint(snap, true) != before);
            feed.items[i].*field = kept;
        }
    }
    CHECK_EQ(LiveFingerprint(snap, true), before);
    // A title's end is not mistaken for the next field's start.
    feed.items[0].title = L"one|https://a.com/1";
    feed.items[0].link = L"";
    CHECK(LiveFingerprint(snap, true) != before);
}


// GUARDED FETCH TEST
// Checks that FetchGuarded passes a fetched feed through and turns a throw
// of any kind into a feed fetched now with nothing parsed.
TEST(FetchGuarded_CountsAThrowAsFetched) {
    Feed ok = FetchGuarded(L"https://a.com/feed", [](std::wstring const&) {
        Feed feed;
        feed.title = L"T";
        feed.fetched = feed.parsed = 7;
        return feed;
    });
    CHECK_EQ(ok.title, L"T");
    CHECK_EQ(ok.parsed, 7u);
    for (int kind = 0; kind < 3; kind++) {
        ULONGLONG before = GetTickCount64();
        Feed failed = FetchGuarded(L"ics:https://a.com/secret.ics",
                                   [&](std::wstring const&) -> Feed {
            if (kind == 0) throw std::bad_alloc();
            if (kind == 1) throw winrt::hresult_error(E_FAIL);
            throw 42;
        });
        CHECK(failed.fetched >= before && failed.fetched != 0);
        CHECK_EQ(failed.parsed, 0u);
        CHECK(failed.items.empty() && failed.events.empty());
    }
}


// NOTE TEXT TEST
// Checks that ReadNoteText reads a file on disk, BOM dropped, and leaves one
// whose attributes say it is in the cloud unopened.
TEST(ReadNoteText_SkipsCloudOnlyFiles) {
    std::wstring path = g_test.temp + L"\\note.md";
    CHECK(WriteBytes(path, "\xEF\xBB\xBF# Title\nbody"));
    auto text = ReadNoteText(path, FILE_ATTRIBUTE_ARCHIVE);
    CHECK(text && *text == L"# Title\nbody");
    CHECK(!ReadNoteText(path, FILE_ATTRIBUTE_ARCHIVE | kRecallOnAccess));
    CHECK(!ReadNoteText(path, FILE_ATTRIBUTE_OFFLINE));
    CHECK(!ReadNoteText(path + L".missing", FILE_ATTRIBUTE_ARCHIVE));
    DeleteFileW(path.c_str());
}


// TILE EXE TEST
// Checks that TileExe reads an exe from a path id and none from a packaged
// one, caching both, and caches no answer for an id with no shell item.
TEST(TileExe_DoesNotCacheAMissingItem) {
    MediaWatch w;
    CHECK_EQ(TileExe(L"C:\\Apps\\Spotify\\Spotify.EXE", w), L"spotify.exe");
    CHECK_EQ(TileExe(L"Family_abc!App", w), L"");
    CHECK_EQ(w.exes.size(), 2u);
    std::wstring missing = L"Metrology.Tests.NoSuchApp";
    CHECK_EQ(TileExe(missing, w), L"");
    CHECK(!w.exes.contains(missing));
    CHECK(w.exeFailed.contains(missing));
    // Within kExeRetryMs the shell is not asked again.
    ULONGLONG asked = w.exeFailed[missing];
    Sleep(20);
    CHECK_EQ(TileExe(missing, w), L"");
    CHECK_EQ(w.exeFailed[missing], asked);
}
