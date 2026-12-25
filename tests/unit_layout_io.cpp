// =============================================================================
// LAYOUT FILE TESTS
// =============================================================================
// Tests how layout.json is written and read on disk, in the run's own
// %LOCALAPPDATA% (MakeTestTemp), never the real one; included by run.cpp.


// TEST FILE NAMER
// Names file `name` in the run's own folder, deleting any left there.
static std::wstring TestFile(wchar_t const* name) {
    std::wstring path = g_test.temp + L"\\" + name;
    DeleteFileW(path.c_str());
    return path;
}


// FILE PRESENCE CHECKER
// Checks whether a file exists at `path`.
static bool FileExists(std::wstring const& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}


// ATOMIC WRITE TEST
// Checks that WriteFileAtomic writes a new file, replaces an existing one,
// writes an empty one, and leaves no part file behind.
TEST(WriteFileAtomic_WritesAndReplaces) {
    std::wstring path = TestFile(L"atomic.txt");
    CHECK(WriteFileAtomic(path, "first"));
    CHECK_EQ(ReadBytes(path).value_or("?"), "first");
    CHECK(!FileExists(path + L".part"));
    CHECK(WriteFileAtomic(path, std::string("a longer\0second", 15)));
    CHECK_EQ(ReadBytes(path).value_or("?"), std::string("a longer\0second", 15));
    CHECK(!FileExists(path + L".part"));
    CHECK(WriteFileAtomic(path, ""));
    CHECK_EQ(ReadBytes(path).value_or("?"), "");
    // A part file left by an interrupted save is written over, then renamed.
    CHECK(WriteBytes(path + L".part", "stale"));
    CHECK(WriteFileAtomic(path, "third"));
    CHECK_EQ(ReadBytes(path).value_or("?"), "third");
    CHECK(!FileExists(path + L".part"));
}


// FAILED WRITE TEST
// Checks that a WriteFileAtomic that cannot write or cannot rename returns
// false with the reason, the old file intact and no part file left.
TEST(WriteFileAtomic_FailureKeepsOldFile) {
    std::wstring path = TestFile(L"atomic-kept.txt");
    CHECK(WriteBytes(path, "old"));
    // Open with no sharing, so the rename over it is refused.
    HANDLE held = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr,
                              OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    SetLastError(ERROR_SUCCESS);
    CHECK(!WriteFileAtomic(path, "new"));
    CHECK(GetLastError() != ERROR_SUCCESS);
    CloseHandle(held);
    CHECK_EQ(ReadBytes(path).value_or("?"), "old");
    CHECK(!FileExists(path + L".part"));

    // A folder in the part file's place, so the part file cannot be made.
    std::wstring blocked = TestFile(L"atomic-blocked.txt");
    CHECK(WriteBytes(blocked, "old"));
    CreateDirectoryW((blocked + L".part").c_str(), nullptr);
    CHECK(!WriteFileAtomic(blocked, "new"));
    CHECK_EQ(ReadBytes(blocked).value_or("?"), "old");
    RemoveDirectoryW((blocked + L".part").c_str());

    CHECK(!WriteFileAtomic(g_test.temp + L"\\no-such-folder\\file.txt", "new"));
}


// WHOLE FILE READ TEST
// Checks that ReadWholeFile reads a file's bytes, an empty file included,
// and tells a missing file or folder from a file another handle holds.
TEST(ReadWholeFile_ReadAbsentUnreadable) {
    std::wstring path = TestFile(L"whole.bin");
    std::string out = "stale";
    CHECK(ReadWholeFile(path, out) == FileRead::Absent);
    CHECK_EQ(out, "");
    CHECK(ReadWholeFile(g_test.temp + L"\\no-such-folder\\file.txt", out) ==
          FileRead::Absent);

    std::string bytes("one\0two\r\nthree", 14);
    CHECK(WriteBytes(path, bytes));
    CHECK(ReadWholeFile(path, out) == FileRead::Read);
    CHECK_EQ(out, bytes);
    CHECK(WriteBytes(path, ""));
    out = "stale";
    CHECK(ReadWholeFile(path, out) == FileRead::Read);
    CHECK_EQ(out, "");

    // Open with no sharing, as a program writing the file would hold it.
    CHECK(WriteBytes(path, bytes));
    HANDLE held = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr,
                              OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    out = "stale";
    CHECK(ReadWholeFile(path, out) == FileRead::Unreadable);
    CHECK_EQ(GetLastError(), (DWORD)ERROR_SHARING_VIOLATION);
    CHECK_EQ(out, "");
    CloseHandle(held);
    CHECK(ReadWholeFile(path, out) == FileRead::Read);

    // A folder is there, but is no file to read.
    CHECK(ReadWholeFile(g_test.temp, out) == FileRead::Unreadable);
}


// WRONG TYPE TEST
// Checks that LayoutFromJson throws winrt::hresult_error, and nothing else,
// on a value of the wrong type wherever the layout holds one.
TEST(LayoutFromJson_WrongTypesThrow) {
    for (char const* text : {
             "{\"columns\":\"two\"}",
             "{\"allApps\":1}",
             "{\"theme\":3}",
             "{\"tileBlur\":1}",
             "{\"tileBackplate\":1}",
             "{\"groups\":{}}",
             "{\"groups\":[7]}",
             "{\"groups\":[{\"name\":5}]}",
             "{\"groups\":[{\"tiles\":\"none\"}]}",
             "{\"groups\":[{\"tiles\":[null]}]}",
             "{\"groups\":[{\"tiles\":[{\"id\":9}]}]}",
             "{\"groups\":[{\"tiles\":[{\"row\":\"1\"}]}]}",
             "{\"groups\":[{\"tiles\":[{\"feeds\":[\"url\"]}]}]}",
         }) {
        int cells = 0;
        bool threw = false;
        try {
            LayoutFromJson(text, cells);
        } catch (winrt::hresult_error const&) {
            threw = true;
        }
        g_test.checks++;
        if (!threw) Fail(__FILE__, __LINE__, std::string("no throw on ") + text);
    }
}


// CELL CLAMP TEST
// Checks that LayoutFromJson clamps a saved tile's row and column, reads any
// negative one as unplaced, and that ArrangeTiles then ends.
TEST(LayoutFromJson_ClampsCells) {
    int cells = 0;
    std::optional<Layout> layout = LayoutFromJson(
        "{\"groups\":[{\"tiles\":["
        "{\"id\":\"a\",\"row\":3,\"col\":5},"
        "{\"id\":\"b\",\"row\":2000000000,\"col\":2000000000},"
        "{\"id\":\"c\",\"row\":1e300,\"col\":1e300},"
        "{\"id\":\"d\",\"row\":-1e300,\"col\":-7},"
        "{\"id\":\"e\",\"row\":10000,\"col\":7},"
        "{\"id\":\"f\",\"row\":2.9,\"col\":-0.5}"
        "]}]}",
        cells);
    CHECK(layout && layout->groups.size() == 1 &&
          layout->groups[0].tiles.size() == 6);
    if (!layout || layout->groups.empty() || layout->groups[0].tiles.size() != 6) {
        return;
    }
    auto& tiles = layout->groups[0].tiles;
    int const want[][2] = {{3, 5},  {kMaxTileRow, kMaxTileCol},
                           {kMaxTileRow, kMaxTileCol}, {-1, -1},
                           {kMaxTileRow, kMaxTileCol}, {2, 0}};
    for (int i = 0; i < 6; i++) {
        CHECK_EQ(tiles[i].row, want[i][0]);
        CHECK_EQ(tiles[i].col, want[i][1]);
    }
    g_grid.cells = 6;
    ArrangeTiles(tiles, -1);
    for (auto const& t : tiles) {
        CHECK(t.row >= 0 && t.row <= kMaxTileRow + 8);
        CHECK(t.col >= 0 && t.col + kSpanCols[t.size] <= 6);
    }
}


// TILE KEY TYPE TEST
// Checks that a wrong-typed value under any tile key, or a source's, throws,
// and that a feed or note with no path is dropped before its other keys are
// read, while a gallery is read whole first.
TEST(LayoutFromJson_EveryTileKeyTypeChecked) {
    // Parses a layout of one tile whose keys after its id are `keys`.
    auto parse = [](std::string const& keys) {
        int cells = 0;
        LayoutFromJson(
            "{\"groups\":[{\"tiles\":[{\"id\":\"a\"," + keys + "}]}]}", cells);
    };
    for (char const* keys : {
             "\"size\":\"1\"", "\"live\":1", "\"col\":\"1\"", "\"label\":1",
             "\"image\":1", "\"siteName\":1", "\"siteIcon\":1",
             "\"sources\":\"8\"", "\"nowPlaying\":0", "\"showName\":0",
             "\"steamArt\":0", "\"steamLogo\":0", "\"iconSize\":1",
             "\"iconFace\":1", "\"shade\":1", "\"shade\":[]",
             "\"shade\":{\"on\":\"darken\"}", "\"shade\":{\"on\":[1]}",
             "\"shade\":{\"blur\":\"50\"}", "\"recentFiles\":\"5\"",
             "\"recentShade\":0",
             "\"recentNames\":0", "\"feedLook\":1",
             "\"feedLook\":{\"showPicture\":0}",
             "\"feedLook\":{\"showDescription\":0}",
             "\"feedLook\":{\"headlineLines\":\"2\"}", "\"feeds\":{}",
             "\"feeds\":[1]", "\"feeds\":[{\"url\":1}]",
             "\"feeds\":[{\"url\":\"u\",\"on\":1}]",
             "\"feeds\":[{\"url\":\"u\",\"showPicture\":1}]", "\"notes\":{}",
             "\"notes\":[1]", "\"notes\":[{\"path\":1}]",
             "\"notes\":[{\"path\":\"p\",\"on\":1}]",
             "\"notes\":[{\"path\":\"p\",\"subfolders\":1}]",
             "\"galleries\":{}", "\"galleries\":[1]",
             "\"galleries\":[{\"path\":1}]", "\"galleries\":[{\"on\":1}]",
             "\"galleries\":[{\"subfolders\":1}]",
             "\"galleries\":[{\"order\":1}]", "\"gallerySubfolders\":1",
             "\"galleryOrder\":1", "\"missingSince\":\"1\"",
             "\"jump\":1", "\"jump\":{\"app\":1}", "\"jump\":{\"file\":1}",
             "\"jump\":{\"iconIndex\":\"2\"}", "\"jump\":{\"context\":false}",
         }) {
        bool threw = false;
        try {
            parse(keys);
        } catch (winrt::hresult_error const&) {
            threw = true;
        }
        g_test.checks++;
        if (!threw) {
            Fail(__FILE__, __LINE__, std::string("no throw on ") + keys);
        }
    }
    for (char const* keys : {
             "\"feeds\":[{\"url\":\"\",\"on\":1,\"showPicture\":1}]",
             "\"feeds\":[{\"on\":1}]",
             "\"notes\":[{\"path\":\"\",\"on\":1,\"subfolders\":1}]",
         }) {
        bool threw = false;
        try {
            parse(keys);
        } catch (winrt::hresult_error const&) {
            threw = true;
        }
        g_test.checks++;
        if (threw) Fail(__FILE__, __LINE__, std::string("throws on ") + keys);
    }
}


// ONE GROUP JSON MAKER
// Makes the text LayoutToJson writes for a default layout whose one group,
// G in column 1, holds tiles written as `tiles`.
static std::string OneGroupJson(std::string const& tiles) {
    return "{\"version\":1,\"columns\":2,\"allApps\":true,"
           "\"theme\":\"automatic\",\"tileStyle\":\"metro\","
           "\"background\":\"acrylic\",\"fullScreen\":\"off\","
           "\"iconStyle\":\"color\",\"liveTileAnimation\":\"slide\","
           "\"backgroundPicture\":\"\",\"cells\":6,"
           "\"groups\":[{\"name\":\"G\",\"column\":1,\"tiles\":[" + tiles +
           "]}]}";
}


// TILE KEY ABSENCE TEST
// Checks that a tile saved with no keys reads as a default tile, which
// LayoutToJson writes with only the keys it always writes.
TEST(LayoutJson_EveryTileKeyAbsent) {
    int cells = 0;
    std::optional<Layout> layout =
        LayoutFromJson("{\"groups\":[{\"name\":\"G\",\"column\":1,"
                       "\"tiles\":[{}]}]}", cells);
    CHECK(layout && layout->groups.size() == 1 &&
          layout->groups[0].tiles.size() == 1);
    if (!layout || layout->groups.empty() || layout->groups[0].tiles.empty()) {
        return;
    }
    Tile const& t = layout->groups[0].tiles[0];
    CHECK_EQ(t.id, L"");
    CHECK_EQ(t.size, 1);
    CHECK_EQ(t.live, true);
    CHECK_EQ(t.row, -1);
    CHECK_EQ(t.col, -1);
    CHECK_EQ(t.label, L"");
    CHECK_EQ(t.image, L"");
    CHECK_EQ(t.siteName, L"");
    CHECK_EQ(t.siteIcon, L"");
    CHECK_EQ(t.sources, -1);
    CHECK(t.feeds.empty() && t.notes.empty() && t.galleries.empty());
    CHECK_EQ(t.galleryOrder, (int)kOrderName);
    CHECK_EQ(t.gallerySubfolders, false);
    CHECK_EQ(t.showName, true);
    CHECK_EQ(t.iconSize, (int)kIconDefault);
    CHECK_EQ(t.iconFace, (int)kIconFaceAuto);
    CHECK_EQ(t.steamArt, true);
    CHECK_EQ(t.steamLogo, true);
    CHECK_EQ(t.recentCount, kRecentDefault);
    CHECK(t.shade == TileShade{});
    CHECK_EQ(t.recentNames, false);
    CHECK(t.feedLook == FeedLook{});
    CHECK_EQ(t.missingSince, (int64_t)0);
    CHECK_EQ(LayoutToJson(*layout, cells),
             OneGroupJson("{\"id\":\"\",\"size\":1,\"live\":true,\"row\":-1,"
                          "\"col\":-1}"));
}


// TILE KEY PRESENCE TEST
// Checks how every tile key reads when present, defaults, unknown names,
// out-of-range numbers and blank sources included, and the text LayoutToJson
// writes back, missing tiles moved last.
TEST(LayoutJson_EveryTileKeyPresent) {
    std::string text = R"({"groups":[{"name":"G","column":1,"tiles":[
        {"id":"App.One!App","size":2,"live":false,"row":0,"col":0,
         "label":"L","image":"file:///C:/i.png","siteName":"S",
         "siteIcon":"file:///C:/s.png","sources":127,"nowPlaying":false,
         "showName":false,"steamArt":false,"steamLogo":false,
         "iconSize":"fit","iconFace":"never","recentFiles":10,
         "recentShade":false,"recentNames":true,
         "feedLook":{"showPicture":false,"showDescription":true,
                     "headlineLines":4},
         "feeds":[{"url":"https://a/f.xml","on":false,"showPicture":false,
                   "showDescription":true,"headlineLines":1},
                  {"url":"ics:"},{"url":"ics:https://a/c.ics"}],
         "notes":[{"path":"C:\\N","on":false,"subfolders":true},
                  {"path":"ics:"}],
         "galleries":[{"path":"C:\\G","on":false,"subfolders":true,
                       "order":"created"},
                      {"path":"C:\\H","order":"name"},
                      {"path":"ics:","order":"shuffle"},
                      {"path":"C:\\J","order":"bogus"}],
         "gallerySubfolders":true,"galleryOrder":"shuffle",
         "missingSince":0},
        {"id":"App.Two!App","sources":16,"iconSize":"default",
         "iconFace":"auto","galleryOrder":"name","recentFiles":5,
         "recentShade":true,"recentNames":false,"steamArt":true,
         "steamLogo":true,"showName":true,"gallerySubfolders":false,
         "feedLook":{},"feeds":[],"notes":[],"galleries":[]},
        {"id":"App.Unknown!App","iconSize":"huge","iconFace":"sometimes",
         "shade":"murky",
         "galleryOrder":"random","recentFiles":99,
         "feedLook":{"headlineLines":99},
         "feeds":[{"url":"https://a/g.xml","headlineLines":-3}]},
        {"id":"App.Three!App","recentFiles":0,"feeds":[{"url":"ics:"}],
         "notes":[{"path":"ics:"}],"galleries":[{"path":"ics:"}]},
        {"id":"rss:https://a/r.xml","sources":8,"nowPlaying":false},
        {"id":"steam://rungameid/10","showName":true},
        {"id":"steam://rungameid/20","steamLogo":false},
        {"id":"steam://rungameid/30"},
        {"id":"Gone.One!App","missingSince":100.9},
        {"id":"App.Seven!App"},
        {"id":"App.Neg!App","missingSince":-5}
    ]}]})";
    int cells = 0;
    std::optional<Layout> layout = LayoutFromJson(text, cells);
    CHECK(layout && layout->groups.size() == 1);
    if (!layout || layout->groups.empty()) return;
    Group const& g = layout->groups[0];
    CHECK_EQ(g.tiles.size(), 10u);
    CHECK_EQ(g.missing.size(), 1u);
    if (g.tiles.size() != 10 || g.missing.size() != 1) return;

    Tile const& t = g.tiles[0];
    CHECK_EQ(t.size, 2);
    CHECK_EQ(t.live, false);
    CHECK_EQ(t.row, 0);
    CHECK_EQ(t.col, 0);
    CHECK_EQ(t.label, L"L");
    CHECK_EQ(t.image, L"file:///C:/i.png");
    CHECK_EQ(t.siteName, L"S");
    CHECK_EQ(t.siteIcon, L"file:///C:/s.png");
    CHECK_EQ(t.sources, 15 | kSourceRecent | kSourceStats);
    CHECK_EQ(t.showName, false);
    CHECK_EQ(t.steamArt, false);
    CHECK_EQ(t.steamLogo, false);
    CHECK_EQ(t.iconSize, (int)kIconFit);
    CHECK_EQ(t.iconFace, (int)kIconFaceNever);
    CHECK_EQ(t.recentCount, 10);
    // Show overlay saved off reads as Custom with nothing checked.
    CHECK(t.shade == (TileShade{.custom = true}));
    CHECK_EQ(t.recentNames, true);
    CHECK(t.feedLook == (FeedLook{false, true, 4}));
    CHECK_EQ(t.feeds.size(), 3u);
    if (t.feeds.size() == 3) {
        CHECK_EQ(t.feeds[0].url, L"https://a/f.xml");
        CHECK_EQ(t.feeds[0].on, false);
        CHECK(t.feeds[0].look == (FeedLook{false, true, 1}));
        CHECK_EQ(t.feeds[1].url, L"ics:");
        CHECK_EQ(t.feeds[1].on, true);
    }
    CHECK_EQ(t.notes.size(), 2u);
    if (t.notes.size() == 2) {
        CHECK_EQ(t.notes[0].path, L"C:\\N");
        CHECK_EQ(t.notes[0].on, false);
        CHECK_EQ(t.notes[0].subfolders, true);
        CHECK_EQ(t.notes[1].on, true);
        CHECK_EQ(t.notes[1].subfolders, false);
    }
    CHECK_EQ(t.galleries.size(), 4u);
    if (t.galleries.size() == 4) {
        CHECK_EQ(t.galleries[0].path, L"C:\\G");
        CHECK_EQ(t.galleries[0].on, false);
        CHECK_EQ(t.galleries[0].subfolders, true);
        CHECK_EQ(t.galleries[0].order, (int)kOrderCreated);
        CHECK_EQ(t.galleries[1].on, true);
        CHECK_EQ(t.galleries[1].subfolders, false);
        CHECK_EQ(t.galleries[1].order, (int)kOrderName);
        CHECK_EQ(t.galleries[2].order, (int)kOrderShuffle);
        CHECK_EQ(t.galleries[3].order, (int)kOrderName);
    }
    CHECK_EQ(t.gallerySubfolders, true);
    CHECK_EQ(t.galleryOrder, (int)kOrderShuffle);
    CHECK_EQ(t.missingSince, (int64_t)0);

    // Now playing is a source bit, set unless saved off.
    CHECK_EQ(g.tiles[1].sources, kSourceMedia);
    CHECK_EQ(g.tiles[2].iconSize, (int)kIconDefault);
    CHECK_EQ(g.tiles[2].iconFace, (int)kIconFaceAuto);
    CHECK(g.tiles[2].shade == TileShade{});
    CHECK(g.tiles[1].shade == TileShade{});
    CHECK_EQ(g.tiles[2].galleryOrder, (int)kOrderName);
    CHECK_EQ(g.tiles[2].recentCount, kRecentMax);
    CHECK_EQ(g.tiles[2].feedLook.headlineLines, kHeadlineLinesMax);
    CHECK_EQ(g.tiles[3].recentCount, 1);
    CHECK_EQ(g.tiles[4].sources, kSourceFeed);
    // Show name defaults off on a Steam tile showing its logo.
    CHECK_EQ(g.tiles[5].showName, true);
    CHECK_EQ(g.tiles[6].showName, true);
    CHECK_EQ(g.tiles[7].showName, false);
    CHECK_EQ(g.tiles[9].missingSince, (int64_t)-5);
    CHECK_EQ(g.missing[0].missingSince, (int64_t)100);

    std::string out = LayoutToJson(*layout, cells);
    std::string want = OneGroupJson(
        R"({"id":"App.One!App","size":2,"live":false,"row":0,"col":0,)"
        R"("label":"L","image":"file:///C:/i.png","siteName":"S",)"
        R"("siteIcon":"file:///C:/s.png","sources":111,"nowPlaying":false,)"
        R"("showName":false,"steamArt":false,"steamLogo":false,)"
        R"("iconSize":"fit","iconFace":"never",)"
        R"("shade":{"on":[],"darken":45,"gradient":50,"accent":45,"blur":50},)"
        R"("recentFiles":10,"recentNames":true,)"
        R"("feedLook":{"showPicture":false,"showDescription":true,)"
        R"("headlineLines":4},)"
        R"("feeds":[{"url":"https://a/f.xml","on":false,"showPicture":false,)"
        R"("showDescription":true,"headlineLines":1},)"
        R"({"url":"ics:https://a/c.ics","on":true}],)"
        R"("notes":[{"path":"C:\\N","on":false,"subfolders":true}],)"
        R"("galleries":[{"path":"C:\\G","on":false,"subfolders":true,)"
        R"("order":"created"},{"path":"C:\\H","on":true},)"
        R"({"path":"C:\\J","on":true}],)"
        R"("gallerySubfolders":true,"galleryOrder":"shuffle"},)"
        R"({"id":"App.Two!App","size":1,"live":true,"row":-1,"col":-1,)"
        R"("sources":0},)"
        R"({"id":"App.Unknown!App","size":1,"live":true,"row":-1,"col":-1,)"
        R"("recentFiles":10,"feedLook":{"headlineLines":6},)"
        R"("feeds":[{"url":"https://a/g.xml","on":true}]},)"
        R"({"id":"App.Three!App","size":1,"live":true,"row":-1,"col":-1,)"
        R"("recentFiles":1,"feeds":[],"notes":[],"galleries":[]},)"
        R"({"id":"rss:https://a/r.xml","size":1,"live":true,"row":-1,)"
        R"("col":-1,"sources":8},)"
        R"({"id":"steam://rungameid/10","size":1,"live":true,"row":-1,)"
        R"("col":-1,"showName":true},)"
        R"({"id":"steam://rungameid/20","size":1,"live":true,"row":-1,)"
        R"("col":-1,"steamLogo":false},)"
        R"({"id":"steam://rungameid/30","size":1,"live":true,"row":-1,)"
        R"("col":-1},)"
        R"({"id":"App.Seven!App","size":1,"live":true,"row":-1,"col":-1},)"
        R"({"id":"App.Neg!App","size":1,"live":true,"row":-1,"col":-1,)"
        R"("missingSince":-5},)"
        R"({"id":"Gone.One!App","size":1,"live":true,"row":-1,"col":-1,)"
        R"("missingSince":100})");
    g_test.checks++;
    if (out != want) {
        Fail(__FILE__, __LINE__, "every tile key does not write as before");
        PrintDiff(want, out);
    }
}


// JUMP LIST TILE TEST
// Checks that a Jump List tile's file or task saves under "jump" and reads
// back whole, empty keys left out, and that no other tile writes one.
TEST(LayoutJson_JumpListTileRoundTrip) {
    Layout layout;
    Group g{L"G", 1, {}};
    Tile file = NewTile(JumpTileId(L"Co.Editor!App", L"c:\\docs\\a.txt"));
    file.siteName = L"a.txt";
    file.siteIcon = L"file:///C:/sites/96-0123456789abcdef.png";
    file.jump.app = L"Co.Editor!App";
    file.jump.appId = L"Co.Editor!App";
    file.jump.file = true;
    file.jump.path = L"C:\\Docs\\a.txt";
    Tile task = NewTile(JumpTileId(L"Mozilla.Firefox", L"New private window"));
    task.siteName = L"New private window";
    task.jump.app = L"{6D809377-6AF0-444B-8957-A3773F02200E}\\Firefox\\firefox.exe";
    task.jump.appId = L"308046B0AF4A39CB";
    task.jump.target = L"C:\\Program Files\\Firefox\\firefox.exe";
    task.jump.args = L"-private-window";
    task.jump.dir = L"C:\\Program Files\\Firefox";
    task.jump.icon = L"C:\\Program Files\\Firefox\\firefox.exe";
    task.jump.iconIndex = -4;
    task.jump.linkAppId = L"308046B0AF4A39CB";
    task.jump.context = L"private";
    Tile app = NewTile(L"Co.Editor!App");
    app.jump.path = L"ignored";
    g.tiles = {file, task, app};
    layout.groups.push_back(g);
    std::string json = LayoutToJson(layout, 6);
    CHECK(json.find("\"jump\":{\"app\":\"Co.Editor!App\",\"appId\":\"Co.Editor!App\","
                    "\"path\":\"C:\\\\Docs\\\\a.txt\",\"file\":true}") !=
          std::string::npos);
    CHECK(json.find("\"iconIndex\":-4") != std::string::npos);
    CHECK(json.find("ignored") == std::string::npos);
    int cells = 0;
    std::optional<Layout> back = LayoutFromJson(json, cells);
    CHECK(back && back->groups.size() == 1 && back->groups[0].tiles.size() == 3);
    if (!back || back->groups.empty() || back->groups[0].tiles.size() != 3) {
        return;
    }
    auto const& tiles = back->groups[0].tiles;
    CHECK(tiles[0].id == file.id && tiles[0].jump == file.jump);
    CHECK_EQ(tiles[0].siteName, file.siteName);
    CHECK_EQ(tiles[0].siteIcon, file.siteIcon);
    CHECK(tiles[1].id == task.id && tiles[1].jump == task.jump);
    CHECK(tiles[2].jump == JumpPin{});
    CHECK_EQ(LayoutToJson(*back, cells), json);
}


// TILE SHADE KEY TEST
// Checks that a Custom Tile shade round-trips whole, every strength saved
// checked or not, Auto left out; that each name saved before effects
// combined reads as that effect alone at its default, "none" as nothing
// checked and any other as Auto; and that Show overlay saved off reads as
// nothing checked only when no shade key is saved.
TEST(LayoutJson_TileShadeKeyAndMigrations) {
    // Reads a layout of one tile whose keys after its id are `keys`.
    auto read = [](std::string const& keys) {
        int cells = 0;
        auto layout = LayoutFromJson(
            "{\"groups\":[{\"tiles\":[{\"id\":\"a\"" + keys + "}]}]}", cells);
        CHECK(layout && layout->groups.size() == 1 &&
              layout->groups[0].tiles.size() == 1);
        return layout ? layout->groups[0].tiles[0] : Tile();
    };
    // Writes a tile with `shade` and reads it back.
    auto trip = [](TileShade const& shade, std::string* json = nullptr) {
        Tile t;
        t.id = L"a";
        t.shade = shade;
        std::string text = winrt::to_string(TileToJson(t).Stringify());
        if (json) *json = text;
        return TileFromJson(wj::JsonObject::Parse(winrt::to_hstring(text)))
            .shade;
    };
    // Makes a Custom shade with `on` checked at the default strengths.
    auto custom = [](int on) {
        return TileShade{.custom = true, .on = on};
    };

    std::string json;
    CHECK(trip(TileShade{}, &json) == TileShade{});
    CHECK(json.find("\"shade\"") == std::string::npos);
    // Auto drops strengths, which are never saved while it holds.
    TileShade tuned{.strength = {1, 2, 3, 4}};
    CHECK(trip(tuned, &json) == TileShade{});
    for (int on = 0; on < 1 << kShadeEffects; on++) {
        TileShade shade = custom(on);
        shade.strength = {on, 100 - on, 7, 99};
        CHECK(trip(shade) == shade);
    }
    TileShade two = custom(1 << kShadeDarken | 1 << kShadeBlur);
    two.strength = {30, 0, 100, 75};
    CHECK(trip(two, &json) == two);
    CHECK(json.find(R"("shade":{"on":["darken","blur"],"darken":30,)"
                    R"("gradient":0,"accent":100,"blur":75})") !=
          std::string::npos);

    // Names saved before effects combined.
    CHECK(read(",\"shade\":\"darken\"").shade == custom(1 << kShadeDarken));
    CHECK(read(",\"shade\":\"accent\"").shade == custom(1 << kShadeAccent));
    CHECK(read(",\"shade\":\"gradient\"").shade ==
          custom(1 << kShadeGradient));
    CHECK(read(",\"shade\":\"blur\"").shade == custom(1 << kShadeBlur));
    CHECK(read(",\"shade\":\"none\"").shade == custom(0));
    CHECK(read(",\"shade\":\"auto\"").shade == TileShade{});
    CHECK(read(",\"shade\":\"Blur\"").shade == TileShade{});
    CHECK(read("").shade == TileShade{});
    // A migrated name saves in the new shape.
    trip(read(",\"shade\":\"gradient\"").shade, &json);
    CHECK(json.find(R"("shade":{"on":["gradient"],"darken":45,)"
                    R"("gradient":50,"accent":45,"blur":50})") !=
          std::string::npos);

    // An object's missing strengths take their defaults, others are clamped,
    // and unknown effects are ignored.
    TileShade partial = custom(1 << kShadeAccent);
    partial.strength = {0, 50, 100, 50};
    CHECK(read(R"(,"shade":{"on":["accent","sparkle"],"darken":-5,)"
               R"("accent":250})").shade == partial);
    CHECK(read(",\"shade\":{}").shade == custom(0));

    // Recent files' old Show overlay.
    CHECK(read(",\"recentShade\":true").shade == TileShade{});
    CHECK(read(",\"recentShade\":false").shade == custom(0));
    // A shade saved since wins over the old checkbox, Auto included.
    CHECK(read(",\"recentShade\":false,\"shade\":\"darken\"").shade ==
          custom(1 << kShadeDarken));
    CHECK(read(",\"recentShade\":false,\"shade\":\"auto\"").shade ==
          TileShade{});
    // The migrated nothing is saved as a shade, and the old key is not.
    trip(read(",\"recentShade\":false").shade, &json);
    CHECK(json.find("\"shade\":{\"on\":[]") != std::string::npos);
    CHECK(json.find("recentShade") == std::string::npos);
}


// ALL APPS KEY TEST
// Checks that the hamburger's choice round-trips, and that the old
// allAppsWindows key, from when Start followed Windows' option, is dropped.
TEST(LayoutFromJson_AllAppsKeys) {
    int cells = 0;
    std::optional<Layout> hidden = LayoutFromJson(
        "{\"allApps\":false,\"allAppsWindows\":true}", cells);
    CHECK(hidden && !hidden->allApps);
    if (hidden) {
        std::string json = LayoutToJson(*hidden, cells);
        CHECK(json.find("\"allApps\":false") != std::string::npos);
        CHECK(json.find("allAppsWindows") == std::string::npos);
    }
    std::optional<Layout> none = LayoutFromJson("{}", cells);
    CHECK(none && none->allApps);
}


// WALLPAPER BACKGROUND TEST
// Checks that the Wallpaper background reads and writes back as
// "wallpaper", the fifth Background choice.
TEST(LayoutJson_WallpaperBackground) {
    int cells = 0;
    std::optional<Layout> layout =
        LayoutFromJson("{\"background\":\"wallpaper\"}", cells);
    CHECK(layout && layout->background == kWallpaper);
    if (layout) {
        CHECK(LayoutToJson(*layout, cells).find(
                  "\"background\":\"wallpaper\",") != std::string::npos);
    }
}


// SHADE KEY TEST
// Checks that Shade reads as on when absent and writes nothing then, and
// that off writes and reads back.
TEST(LayoutJson_ShadeKey) {
    int cells = 0;
    std::optional<Layout> on = LayoutFromJson("{}", cells);
    CHECK(on && on->shade);
    if (on) {
        CHECK(LayoutToJson(*on, cells).find("backgroundShade") ==
              std::string::npos);
    }
    std::optional<Layout> off =
        LayoutFromJson("{\"backgroundShade\":false}", cells);
    CHECK(off && !off->shade);
    if (off) {
        std::string json = LayoutToJson(*off, cells);
        CHECK(json.find("\"backgroundShade\":false") != std::string::npos);
        std::optional<Layout> again = LayoutFromJson(json, cells);
        CHECK(again && !again->shade);
    }
}


// TILE BLUR KEY TEST
// Checks that Tile blur reads off when absent and round-trips when on, and
// that LayoutToJson writes it only when on.
TEST(LayoutJson_TileBlurKey) {
    int cells = 0;
    std::optional<Layout> off = LayoutFromJson(OneGroupJson(""), cells);
    CHECK(off && !off->tileBlur);
    if (off) {
        CHECK(LayoutToJson(*off, cells).find("tileBlur") == std::string::npos);
        off->tileBlur = true;
        std::string out = LayoutToJson(*off, cells);
        CHECK(out.find("\"tileBlur\":true") != std::string::npos);
        std::optional<Layout> on = LayoutFromJson(out, cells);
        CHECK(on && on->tileBlur && LayoutToJson(*on, cells) == out);
    }
    std::optional<Layout> explicitOff =
        LayoutFromJson("{\"tileBlur\":false}", cells);
    CHECK(explicitOff && !explicitOff->tileBlur);
}


// TILE BACKPLATE KEY TEST
// Checks that Tile backplate reads off when absent and round-trips when on,
// and that LayoutToJson writes it only when on.
TEST(LayoutJson_TileBackplateKey) {
    int cells = 0;
    std::optional<Layout> off = LayoutFromJson(OneGroupJson(""), cells);
    CHECK(off && !off->tileBackplate);
    if (off) {
        CHECK(LayoutToJson(*off, cells).find("tileBackplate") ==
              std::string::npos);
        off->tileBackplate = true;
        std::string out = LayoutToJson(*off, cells);
        CHECK(out.find("\"tileBackplate\":true") != std::string::npos);
        std::optional<Layout> on = LayoutFromJson(out, cells);
        CHECK(on && on->tileBackplate && !on->tileBlur &&
              LayoutToJson(*on, cells) == out);
    }
}


// OLD SETTINGS MIGRATION TEST
// Checks that LayoutFromJson marks each choice layout.json lacks, older
// layouts' last-seen *Setting keys ignored, and that CopyOldSettings copies
// old Windhawk values into those alone, once.
TEST(CopyOldSettings_FillsOnlyMissingChoices) {
    OldSettings old;
    old.columns = 4;
    old.cells = 8;
    old.choices = {kDark, kFluent, kMica, kFullScreen, kGlassIcons, kAnimFlip};
    old.picture = L"C:\\Old\\bg.jpg";

    int cells = 0;
    std::optional<Layout> sparse = LayoutFromJson(
        "{\"theme\":\"light\",\"themeSetting\":\"dark\","
        "\"columnsSetting\":3,\"backgroundPictureSetting\":\"\"}", cells);
    CHECK(sparse.has_value());
    if (!sparse) return;
    CHECK_EQ(sparse->unset, kUnsetAll & ~1 & ~kUnsetPicture);
    CHECK(CopyOldSettings(*sparse, old));
    CHECK_EQ(sparse->columns, 4);
    CHECK_EQ(sparse->theme, (int)kLight);
    CHECK_EQ(sparse->tileStyle, (int)kFluent);
    CHECK_EQ(sparse->background, (int)kMica);
    CHECK_EQ(sparse->fullScreen, (int)kFullScreen);
    CHECK_EQ(sparse->iconStyle, (int)kGlassIcons);
    CHECK_EQ(sparse->tileAnimation, (int)kAnimFlip);
    CHECK_EQ(sparse->groupCells, 8);
    CHECK_EQ(sparse->picture, L"");
    CHECK_EQ(sparse->unset, 0);
    // Once copied, nothing is marked, so a second copy changes nothing.
    sparse->columns = 1;
    CHECK(!CopyOldSettings(*sparse, old));
    CHECK_EQ(sparse->columns, 1);

    // A layout with every choice, as the mod saves it, keeps them all.
    std::optional<Layout> full =
        LayoutFromJson(OneGroupJson(""), cells);
    CHECK(full && full->unset == 0);
    if (full) {
        CHECK(!CopyOldSettings(*full, old));
        CHECK_EQ(full->columns, 2);
        CHECK_EQ(full->theme, (int)kAutomatic);
        CHECK_EQ(full->tileAnimation, (int)kAnimSlide);
        CHECK_EQ(full->groupCells, 6);
    }

    // A layout saved before Live tile animation moved into it, as the mod
    // saved it then: cells already held the old Tiles per group.
    std::string older = OneGroupJson("");
    older.replace(older.find("\"liveTileAnimation\":\"slide\","), 28, "");
    older.replace(older.find("\"cells\":6"), 9, "\"cells\":8");
    std::optional<Layout> before = LayoutFromJson(older, cells);
    CHECK(before && before->unset == 1 << kAnimationChoice);
    CHECK_EQ(cells, 8);
    if (before) {
        CHECK_EQ(before->groupCells, 8);
        CHECK(CopyOldSettings(*before, old));
        CHECK_EQ(before->tileAnimation, (int)kAnimFlip);
        CHECK_EQ(before->groupCells, 8);
    }

    // No layout keys and no old values: defaults stay, and nothing to save.
    std::optional<Layout> empty = LayoutFromJson("{}", cells);
    CHECK(empty && empty->unset == kUnsetAll);
    if (empty) {
        CHECK(!CopyOldSettings(*empty, OldSettings()));
        CHECK_EQ(empty->columns, 2);
        CHECK_EQ(empty->unset, 0);
        empty->unset = kUnsetAll;
        CHECK(CopyOldSettings(*empty, old));
        CHECK_EQ(empty->picture, L"C:\\Old\\bg.jpg");
        CHECK_EQ(empty->theme, (int)kDark);
        CHECK_EQ(empty->groupCells, 8);
    }
}


// TEST SETTING STORER
// Stores `value` as setting `name` in the tests' own Windhawk settings key
// (kTestSettingsKey), a number as a DWORD and text as a string.
static void StoreTestSetting(wchar_t const* name, std::variant<DWORD, std::wstring> value) {
    if (auto const* n = std::get_if<DWORD>(&value)) {
        RegSetKeyValueW(g_settingsRoot, g_settingsKey.c_str(), name, REG_DWORD,
                        n, sizeof(*n));
    } else {
        auto const& text = std::get<std::wstring>(value);
        RegSetKeyValueW(g_settingsRoot, g_settingsKey.c_str(), name, REG_SZ,
                        text.c_str(), (DWORD)((text.size() + 1) * sizeof(wchar_t)));
    }
}


// TEST SETTINGS CLEARER
// Clears every setting StoreTestSetting stored, with the key.
static void ClearTestSettings() {
    RegDeleteTreeW(HKEY_CURRENT_USER, kTestSettingsKey);
}


// STORED SETTING READ TEST
// Checks that StoredSetting reads text and numbers as stored and tells a
// missing value from an empty or 0 one, and that ReadOldSettings reads the
// two settings Live tile animation and Tiles per group replaced.
TEST(StoredSetting_ReadsOnlyWhatIsStored) {
    ClearTestSettings();
    CHECK(!StoredSetting(L"flipSeconds"));
    OldSettings none = ReadOldSettings();
    CHECK_EQ(none.cells, 0);
    CHECK_EQ(none.choices[kAnimationChoice], -1);

    StoreTestSetting(L"flipSeconds", DWORD(15));
    StoreTestSetting(L"edgePadding", DWORD(0));
    StoreTestSetting(L"startPosition", L"fixed");
    StoreTestSetting(L"blank", L"");
    StoreTestSetting(L"liveTileAnimation", L"flip");
    StoreTestSetting(L"mediumTilesAcross", L"4");
    CHECK_EQ(StoredSetting(L"flipSeconds").value_or(L"?"), L"15");
    CHECK_EQ(StoredSetting(L"edgePadding").value_or(L"?"), L"0");
    CHECK_EQ(StoredSetting(L"startPosition").value_or(L"?"), L"fixed");
    CHECK_EQ(StoredSetting(L"blank").value_or(L"?"), L"");
    CHECK(!StoredSetting(L"liveTiles.flipSeconds"));
    OldSettings old = ReadOldSettings();
    CHECK_EQ(old.cells, 8);
    CHECK_EQ(old.choices[kAnimationChoice], (int)kAnimFlip);
    StoreTestSetting(L"mediumTilesAcross", L"3");
    CHECK_EQ(ReadOldSettings().cells, 6);
    ClearTestSettings();
}


// The mod's layout state, set up for LoadLayout and SaveLayout to run in the
// test exe and put back after: the grid settings read as 0 here, which no
// group can be arranged for.
struct LayoutSandbox {
    Layout layout = g_layout;
    bool loaded = g_layoutLoaded;
    TileGrid grid = g_grid;
    std::wstring path = LayoutPath();
    std::wstring bad = BadLayoutPath(path);

    LayoutSandbox() {
        g_layout = Layout();
        g_layoutLoaded = false;
        g_welcomeDue = false;
        g_settings.tileSize = 48;
        g_settings.tileGap = 4;
        g_settings.columnGap = 32;
        g_settings.groupGap = 24;
        g_settings.fullScreenScale = 100;
        DeleteFileW(path.c_str());
        DeleteFileW(bad.c_str());
    }

    ~LayoutSandbox() {
        DeleteFileW(path.c_str());
        DeleteFileW(bad.c_str());
        g_settings.tileSize = 0;
        g_settings.tileGap = g_settings.columnGap = g_settings.groupGap = 0;
        g_settings.fullScreenScale = 0;
        g_layout = std::move(layout);
        g_layoutLoaded = loaded;
        g_welcomeDue = false;
        g_grid = grid;
    }
};


// LAYOUT LOAD TEST
// Checks that LoadLayout answers Absent with no file and Loaded with a good
// one, a byte order mark included, and that only then SaveLayout writes.
TEST(LoadLayout_AbsentAndLoaded) {
    LayoutSandbox box;
    CHECK(LoadLayout() == LayoutLoad::Absent);
    CHECK(!g_layoutLoaded);
    // With no apps known there is nothing to seed from, and nothing is saved.
    CHECK(!EnsureLayout());
    g_layout.groups.push_back(Group{L"Pinned early", 0, {Tile{L"MSEdge"}}});
    SaveLayout();
    CHECK(!FileExists(box.path));
    g_layout = Layout();

    std::string text = ReadFixture(L"layout-minimal.json");
    CHECK(WriteBytes(box.path, "\xEF\xBB\xBF" + text));
    CHECK(LoadLayout() == LayoutLoad::Loaded);
    CHECK(g_layoutLoaded);
    CHECK_EQ(g_layout.groups.size(), 1u);
    CHECK_EQ(g_layout.groups.empty() ? 0u : g_layout.groups[0].tiles.size(), 3u);
    CHECK(!FileExists(box.bad));
    g_layout.groups[0].name = L"Renamed";
    SaveLayout();
    CHECK(ReadBytes(box.path).value_or("").find("Renamed") != std::string::npos);
    CHECK(!FileExists(box.path + L".part"));
}


// MOVED SETTINGS LOAD TEST
// Checks that LoadLayout copies the old Live tile animation and Tiles per
// group into a layout saved without them and saves them, reflowing its tiles
// into a copied width, while a layout's own cells are kept.
TEST(LoadLayout_MigratesMovedSettings) {
    LayoutSandbox box;
    ClearTestSettings();
    StoreTestSetting(L"liveTileAnimation", L"flip");
    StoreTestSetting(L"mediumTilesAcross", L"4");
    // As saved before Live tile animation moved into layout.json.
    std::string text = ReadFixture(L"layout-minimal.json");
    text.replace(text.find("\"liveTileAnimation\":\"slide\","), 28, "");
    CHECK(WriteBytes(box.path, text));
    CHECK(LoadLayout() == LayoutLoad::Loaded);
    CHECK_EQ(g_layout.tileAnimation, (int)kAnimFlip);
    CHECK_EQ(g_layout.groupCells, 6);
    CHECK_EQ(g_grid.cells, 6);
    std::string saved = ReadBytes(box.path).value_or("");
    CHECK(saved.find("\"liveTileAnimation\":\"flip\"") != std::string::npos);
    CHECK(saved.find("\"cells\":6") != std::string::npos);

    // Saved before cells were: 6 across, then reflowed into the old 8.
    g_layout = Layout();
    g_layoutLoaded = false;
    std::string older = text;
    older.replace(older.find("\"cells\":6,"), 10, "");
    CHECK(WriteBytes(box.path, older));
    CHECK(LoadLayout() == LayoutLoad::Loaded);
    CHECK_EQ(g_layout.groupCells, 8);
    CHECK_EQ(g_grid.cells, 8);
    // The Small tile below the Medium one moves up beside it.
    CHECK(g_layout.groups.size() == 1 && g_layout.groups[0].tiles.size() == 3);
    if (g_layout.groups.size() == 1 && g_layout.groups[0].tiles.size() == 3) {
        CHECK_EQ(g_layout.groups[0].tiles[2].row, 0);
    }
    CHECK(ReadBytes(box.path).value_or("").find("\"cells\":8") !=
          std::string::npos);
    ClearTestSettings();
}


// TILES PER GROUP PREVIEW TEST
// Checks that previewing 4 Medium tiles reflows the tiles without saving,
// and that going back puts back their placement on opening exactly, which a
// reflow back would not.
TEST(PreviewGroupCells_RestoresOpeningPlacement) {
    LayoutSandbox box;
    g_layoutLoaded = true;
    g_layout.groups.push_back(Group{L"G", 0, {Tile{L"a", 1, true, 0, 2}}});
    g_grid = GridFromSettings();
    TileCells opening = RecordTileCells(g_layout.groups);
    PreviewGroupCells(8, 6, opening);
    CHECK_EQ(g_layout.groupCells, 8);
    CHECK_EQ(g_grid.cells, 8);
    CHECK_EQ(g_layout.groups[0].tiles[0].col, 0);
    PreviewGroupCells(6, 6, opening);
    CHECK_EQ(g_layout.groupCells, 6);
    CHECK_EQ(g_grid.cells, 6);
    CHECK_EQ(g_layout.groups[0].tiles[0].row, 0);
    CHECK_EQ(g_layout.groups[0].tiles[0].col, 2);
    CHECK(!FileExists(box.path));
}


// BAD LAYOUT TEST
// Checks that LoadLayout moves a layout.json that does not parse, is empty
// or holds a wrong-typed value aside to layout.bad.json, over an older one,
// and answers Absent.
TEST(LoadLayout_MovesBadFileAside) {
    LayoutSandbox box;
    for (std::string const& text :
         {std::string("{\"groups\":[{\"name\":\"cut sho"), std::string(),
          std::string(16, '\0'), std::string("{\"groups\":[{\"tiles\":[42]}]}")}) {
        CHECK(WriteBytes(box.path, text));
        CHECK(LoadLayout() == LayoutLoad::Absent);
        CHECK(!g_layoutLoaded);
        CHECK(g_layout.groups.empty());
        CHECK(!FileExists(box.path));
        CHECK_EQ(ReadBytes(box.bad).value_or("?"), text);
    }
}


// LOCKED LAYOUT TEST
// Checks that a layout.json another handle holds is neither loaded, moved
// aside nor saved over, and loads once it is let go.
TEST(LoadLayout_LeavesLockedFileAlone) {
    LayoutSandbox box;
    std::string text = ReadFixture(L"layout-minimal.json");
    CHECK(WriteBytes(box.path, text));
    HANDLE held = CreateFileW(box.path.c_str(), GENERIC_READ, 0, nullptr,
                              OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    CHECK(LoadLayout() == LayoutLoad::Unreadable);
    CHECK(LoadLayout() == LayoutLoad::Unreadable);
    CHECK(!g_layoutLoaded);
    CHECK(!EnsureLayout());
    // What a pin made while the file was locked would save.
    g_layout.groups.push_back(Group{L"Pinned meanwhile", 0, {Tile{L"MSEdge"}}});
    SaveLayout();
    CloseHandle(held);
    CHECK_EQ(ReadBytes(box.path).value_or("?"), text);
    CHECK(!FileExists(box.bad));
    CHECK(!FileExists(box.path + L".part"));

    CHECK(EnsureLayout());
    CHECK(g_layoutLoaded);
    CHECK_EQ(g_layout.groups.empty() ? L"" : g_layout.groups[0].name,
             L"Life at a glance");

    // Bad text that cannot be moved aside, held by a reader, also stays.
    g_layout = Layout();
    g_layoutLoaded = false;
    CHECK(WriteBytes(box.path, "not json"));
    held = CreateFileW(box.path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                       OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    CHECK(LoadLayout() == LayoutLoad::Unreadable);
    CHECK(!g_layoutLoaded);
    CloseHandle(held);
    CHECK_EQ(ReadBytes(box.path).value_or("?"), "not json");
    CHECK(!FileExists(box.bad));
}


// RETIRED OPEN ANIMATION KEY TEST
// Checks that a layout saved with the retired openAnimation key, of any
// type, still loads as it would without it, and is saved without it.
TEST(LayoutJson_RetiredOpenAnimationKey) {
    int cells = 0;
    std::string plain = OneGroupJson("");
    std::optional<Layout> base = LayoutFromJson(plain, cells);
    CHECK(base.has_value());
    if (!base) return;
    std::string want = LayoutToJson(*base, cells);
    for (std::string old : {"\"openAnimation\":\"fadeZoom\",",
                            "\"openAnimation\":1,"}) {
        std::string json = plain;
        json.insert(1, old);
        std::optional<Layout> read = LayoutFromJson(json, cells);
        CHECK(read.has_value());
        if (!read) continue;
        std::string out = LayoutToJson(*read, cells);
        CHECK_EQ(out, want);
        CHECK(out.find("openAnimation") == std::string::npos);
    }
}


// OLD DATA MOVE TEST
// Checks that MoveOldData moves layout.json and a website icon from the old
// %LOCALAPPDATA% folder, pointing the icon's saved URI at its new place, and
// removes the old caches and the folder once empty.
TEST(MoveOldData_MovesLayoutAndIcons) {
    std::wstring old = g_test.temp + L"\\MetrologyStartMenu";
    std::wstring dir = g_test.temp + L"\\moved-data";
    CreateDirectoryW(old.c_str(), nullptr);
    CreateDirectoryW((old + L"\\sites").c_str(), nullptr);
    CreateDirectoryW((old + L"\\art").c_str(), nullptr);
    CreateDirectoryW(dir.c_str(), nullptr);
    CHECK(WriteBytes(old + L"\\sites\\icon.png", "png"));
    CHECK(WriteBytes(old + L"\\art\\cover.jpg", "jpg"));
    std::string oldUri = winrt::to_string(FileUri(old + L"\\sites\\icon.png"));
    CHECK(WriteBytes(old + L"\\layout.json",
                     "{\"siteIcon\":\"" + oldUri + "\"}"));

    MoveOldData(dir);
    std::string newUri = winrt::to_string(FileUri(dir + L"\\sites\\icon.png"));
    CHECK_EQ(ReadBytes(dir + L"\\layout.json").value_or(""),
             "{\"siteIcon\":\"" + newUri + "\"}");
    CHECK_EQ(ReadBytes(dir + L"\\sites\\icon.png").value_or(""), "png");
    CHECK(GetFileAttributesW(old.c_str()) == INVALID_FILE_ATTRIBUTES);

    // A second run, with nothing left to move, changes nothing.
    MoveOldData(dir);
    CHECK_EQ(ReadBytes(dir + L"\\layout.json").value_or(""),
             "{\"siteIcon\":\"" + newUri + "\"}");
    RemoveTree(dir);
}
