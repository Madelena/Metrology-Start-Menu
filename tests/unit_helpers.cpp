// =============================================================================
// HELPER TESTS
// =============================================================================
// Pins the directory walks, status describers and settings reads that #88
// moved onto shared helpers, and those helpers; included by run.cpp.


// TEST FILE MAKER
// Makes file `name` in `dir`, making `dir` too, holding "x".
static void MakeFile(std::wstring const& dir, std::wstring const& name) {
    std::filesystem::create_directories(dir);
    CHECK(WriteBytes(dir + L"\\" + name, "x"));
}


// FOUND NAME LISTER
// Lists the paths ListFolder found, below `root` and sorted, as "a\b.md".
static std::vector<std::wstring> FoundNames(std::vector<FoundFile> const& files,
                                            std::wstring const& root) {
    std::vector<std::wstring> names;
    for (auto const& f : files) names.push_back(f.path.substr(root.size() + 1));
    std::sort(names.begin(), names.end());
    return names;
}


// FOLDER LISTER TEST
// Checks that ListFolder lists only `exts` files, never hidden ones, dot
// folders or junctions, and subfolders only with `deep`, kListDepth deep.
TEST(ListFolder_SkipsHiddenDotFoldersAndLinks) {
    std::wstring root = g_test.temp + L"\\list-folder";
    std::wstring outside = g_test.temp + L"\\list-outside";
    MakeFile(root, L"a.md");
    MakeFile(root, L"b.MARKDOWN");
    MakeFile(root, L"c.txt");
    MakeFile(root, L"h.md");
    SetFileAttributesW((root + L"\\h.md").c_str(), FILE_ATTRIBUTE_HIDDEN);
    MakeFile(root + L"\\sub", L"d.md");
    MakeFile(root + L"\\.dot", L"e.md");
    MakeFile(outside, L"f.md");
    std::wstring link = L"cmd /c mklink /J \"" + root + L"\\link\" \"" +
                        outside + L"\" >nul";
    CHECK_EQ(_wsystem(link.c_str()), 0);
    std::wstring nest = root + L"\\sub";
    for (int i = 1; i <= kListDepth + 1; i++) {
        nest += L"\\n" + std::to_wstring(i);
        MakeFile(nest, L"n.md");
    }

    std::vector<FoundFile> files;
    CHECK(ListFolder(root, kNoteTypes, files));
    CHECK(FoundNames(files, root) ==
          (std::vector<std::wstring>{L"a.md", L"b.MARKDOWN"}));
    CHECK_EQ(files[0].name.size(), (size_t)4);

    // A trailing backslash lists the same, without doubling it in paths.
    files.clear();
    CHECK(ListFolder(root + L"\\", kNoteTypes, files, true));
    auto names = FoundNames(files, root);
    std::vector<std::wstring> deep{L"a.md", L"b.MARKDOWN", L"sub\\d.md"};
    // Depth 1 is sub, so its chain n1 to n7 fits within kListDepth.
    std::wstring chain = L"sub";
    for (int i = 1; i < kListDepth; i++) {
        chain += L"\\n" + std::to_wstring(i);
        deep.push_back(chain + L"\\n.md");
    }
    std::sort(deep.begin(), deep.end());
    CHECK(names == deep);
    CHECK_EQ(names.size(), deep.size());

    files.clear();
    CHECK(!ListFolder(root + L"\\missing", kNoteTypes, files));
    CHECK(files.empty());

    RemoveDirectoryW((root + L"\\link").c_str());
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    std::filesystem::remove_all(outside, ignored);
}


// QUALIFIED FILE SCANNER TEST
// Checks that ScanQualified takes the best qualified variant, from a
// qualifier subfolder only when asked, and never a folder named like a file.
TEST(ScanQualified_TakesTheBestVariant) {
    std::wstring dir = g_test.temp + L"\\scan-qualified";
    MakeFile(dir, L"logo.scale-100.png");
    MakeFile(dir, L"logo.scale-400.png");
    MakeFile(dir, L"other.scale-200.png");
    MakeFile(dir + L"\\scale-200", L"logo.png");
    MakeFile(dir + L"\\bogus", L"logo.png");
    std::filesystem::create_directories(dir + L"\\logo.scale-200.png");
    AssetContext ctx;
    ctx.scale = 200;

    std::wstring best;
    int score = -1;
    ScanQualified(dir, L"logo", L".png", L"", ctx, true, best, score);
    CHECK_EQ(best, dir + L"\\scale-200\\logo.png");
    CHECK_EQ(score, 1000);

    best.clear();
    score = -1;
    ScanQualified(dir, L"logo", L".png", L"", ctx, false, best, score);
    CHECK_EQ(best, dir + L"\\logo.scale-100.png");

    best.clear();
    score = -1;
    ScanQualified(dir + L"\\missing", L"logo", L".png", L"", ctx, true, best,
                  score);
    CHECK_EQ(best, L"");
    CHECK_EQ(score, -1);

    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}


// STEAM CACHE LISTER TEST
// Checks that ListSteamCache lists a game's folder, one level of its hashed
// subfolders and its flat "<appid>_" files, and nothing of other games.
TEST(ListSteamCache_ListsTheGamesFiles) {
    std::wstring steam = g_test.temp + L"\\steam-cache";
    std::wstring cache = steam + L"\\appcache\\librarycache";
    MakeFile(cache + L"\\440", L"Header.jpg");
    MakeFile(cache + L"\\440\\hash", L"abc.jpg");
    MakeFile(cache + L"\\440\\hash\\deeper", L"z.jpg");
    MakeFile(cache, L"440_icon.jpg");
    MakeFile(cache, L"570_icon.jpg");
    std::filesystem::create_directories(cache + L"\\440_folder");

    auto files = ListSteamCache(steam, 440);
    std::vector<std::wstring> names;
    for (auto const& [name, path] : files) names.push_back(name);
    CHECK(names ==
          (std::vector<std::wstring>{L"abc.jpg", L"header.jpg", L"icon.jpg"}));
    CHECK_EQ(files[L"header.jpg"], cache + L"\\440\\Header.jpg");
    CHECK_EQ(files[L"abc.jpg"], cache + L"\\440\\hash\\abc.jpg");
    CHECK_EQ(files[L"icon.jpg"], cache + L"\\440_icon.jpg");
    CHECK(ListSteamCache(g_test.temp + L"\\no-steam", 440).empty());

    std::error_code ignored;
    std::filesystem::remove_all(steam, ignored);
}


// ART PRUNER TEST
// Checks that PruneArt deletes the art folder's files `keep` lacks and
// leaves its folders and what they hold.
TEST(PruneArt_DeletesOnlyUnkeptFiles) {
    std::wstring dir = ArtFolder();
    CHECK(!dir.empty());
    MakeFile(dir, L"keep.jpg");
    MakeFile(dir, L"drop.jpg");
    MakeFile(dir + L"\\sub", L"inner.jpg");

    PruneArt({dir + L"\\keep.jpg"});
    CHECK(std::filesystem::exists(dir + L"\\keep.jpg"));
    CHECK(!std::filesystem::exists(dir + L"\\drop.jpg"));
    CHECK(std::filesystem::exists(dir + L"\\sub\\inner.jpg"));

    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}


// SOURCE STATUS COUNT TEST
// Checks that SourceStatus counts Recent files as "none", "1 file" or
// "2 files", from thumbnails, else from the Recent category.
TEST(SourceStatus_CountsRecentFiles) {
    Tile tile{L"helpers.test!App"};
    JumpData& data = g_jumpCache[tile.id];
    data.categories.push_back({L"Recent", kJumpRecent, {}});
    CHECK_EQ(SourceStatus(tile, kSourceRecent), L"none");
    data.thumbs.push_back(std::make_shared<JumpThumb>());
    CHECK_EQ(SourceStatus(tile, kSourceRecent), L"1 file");
    data.thumbs.clear();
    data.categories[0].entries.resize(2);
    CHECK_EQ(SourceStatus(tile, kSourceRecent), L"2 files");
    g_jumpCache.erase(tile.id);
}


// FEED STATUS COUNT TEST
// Checks that FeedStatus counts items and a calendar's upcoming events as
// "no", "1" or "2" of them, and says when only old items are left.
TEST(FeedStatus_CountsItemsAndEvents) {
    std::wstring url = L"https://helpers.test/feed";
    Feed& f = g_live.feeds[url];
    f.parsed = GetTickCount64();
    CHECK_EQ(FeedStatus(url), L"no items, just now");
    f.items.push_back({L"old"});
    f.items.back().published = 1;
    CHECK_EQ(FeedStatus(url, 60), L"no recent items, just now");
    CHECK_EQ(FeedStatus(url), L"1 item, just now");
    f.items.push_back({L"new"});
    CHECK_EQ(FeedStatus(url), L"2 items, just now");
    g_live.feeds.erase(url);

    std::wstring ics = L"ics:https://helpers.test/cal.ics";
    Feed& cal = g_live.feeds[ics];
    cal.parsed = GetTickCount64();
    CHECK_EQ(FeedStatus(ics), L"no upcoming events, just now");
    int64_t soon = UnixNow() + 3600;
    cal.events.push_back({L"a", L"", soon, soon + 3600});
    CHECK_EQ(FeedStatus(ics), L"1 upcoming event, just now");
    cal.events.push_back({L"b", L"", soon, soon + 3600});
    CHECK_EQ(FeedStatus(ics), L"2 upcoming events, just now");
    g_live.feeds.erase(ics);
}


// GALLERY AND NOTES STATUS TEST
// Checks that GalleryStatus and NotesStatus count pictures and notes, one
// and many, and a gallery's capped share of what its folder holds.
TEST(GalleryAndNotesStatus_CountPicturesAndNotes) {
    Gallery g;
    CHECK_EQ(GalleryStatus(&g), L"none");
    g.images.push_back(nullptr);
    g.found = 1;
    CHECK_EQ(GalleryStatus(&g), L"1 picture");
    g.images.push_back(nullptr);
    g.found = 2;
    CHECK_EQ(GalleryStatus(&g), L"2 pictures");
    g.found = 5;
    CHECK_EQ(GalleryStatus(&g), L"2 of 5 pictures");

    TileNote source{L"C:\\helpers-test-notes", true, false};
    NoteSet& set = g_files.notes[NotesKey(source.path, source.subfolders)];
    CHECK_EQ(NotesStatus(source), L"no notes");
    set.notes.resize(1);
    CHECK_EQ(NotesStatus(source), L"1 note");
    set.notes.resize(2);
    CHECK_EQ(NotesStatus(source), L"2 notes");
    g_files.notes.erase(NotesKey(source.path, source.subfolders));
}


// STRING SETTINGS LOAD TEST
// Checks that LoadSettings reads string settings into g_settings under their
// nested names, a missing or unknown value as its default, and frees every
// one it read.
TEST(LoadSettings_ReadsAndFreesStringSettings) {
    g_testStringSettings = {
        {L"position.verticalPosition", L"nonsense"},
        {L"position.horizontalPosition", L"right"},
        {L"horizontalPosition", L"center"},
    };
    g_testStringsRead = 0;
    LoadSettings();
    CHECK(g_testStringsRead > 0);
    CHECK_EQ(g_testStringsHeld, 0);
    CHECK_EQ(g_settings.upDown.load(), 0);
    CHECK_EQ(g_settings.across.load(), 2);
    CHECK_EQ(g_settings.position.load(), 0);

    g_testStringSettings.clear();
    LoadSettings();
    CHECK_EQ(g_testStringsHeld, 0);
    CHECK_EQ(g_settings.across.load(), 0);
}


// SETTING NAME PICK TEST
// Checks that PickSettingName takes the old flat name only while it is
// stored and no nested name is, and the nested name otherwise.
TEST(PickSettingName_PrefersNestedThenFlat) {
    std::set<std::wstring> names;
    auto stored = [&](std::wstring const& name) { return names.count(name) > 0; };
    CHECK_EQ(PickSettingName(L"liveTiles", L"flipSeconds", false, stored),
             L"liveTiles.flipSeconds");
    names = {L"flipSeconds"};
    CHECK_EQ(PickSettingName(L"liveTiles", L"flipSeconds", false, stored),
             L"flipSeconds");
    CHECK_EQ(PickSettingName(L"liveTiles", L"flipSeconds", true, stored),
             L"liveTiles.flipSeconds");
}


// FLAT SETTINGS FALLBACK TEST
// Checks that LoadSettings reads values stored under their old flat names
// until any nested name is stored, after which every value is read nested,
// at its default where the page stored none.
TEST(LoadSettings_FallsBackToFlatNames) {
    ClearTestSettings();
    StoreTestSetting(L"flipSeconds", DWORD(15));
    StoreTestSetting(L"startPosition", L"fixed");
    StoreTestSetting(L"horizontalPosition", L"center");
    StoreTestSetting(L"edgePadding", DWORD(500));
    LoadSettings();
    CHECK_EQ(g_settings.flipSec.load(), 15);
    CHECK_EQ(g_settings.position.load(), (int)kPosFixed);
    CHECK_EQ(g_settings.across.load(), (int)kAcrossCenter);
    CHECK_EQ(g_settings.upDown.load(), (int)kUpDownBottom);
    CHECK_EQ(g_settings.edgePadding.load(), 200);
    CHECK_EQ(g_settings.pollSec.load(), 10);

    // Saving the settings page stores the nested names, read through Windhawk.
    StoreTestSetting(L"liveTiles.flipSeconds", DWORD(7));
    StoreTestSetting(L"position.startPosition", L"windows");
    g_testIntSettings = {{L"liveTiles.flipSeconds", 7}};
    g_testStringSettings = {{L"position.startPosition", L"windows"}};
    LoadSettings();
    CHECK_EQ(g_settings.flipSec.load(), 7);
    CHECK_EQ(g_settings.position.load(), (int)kPosWindows);
    CHECK_EQ(g_settings.across.load(), (int)kAcrossLeft);
    CHECK_EQ(g_settings.edgePadding.load(), 0);
    CHECK_EQ(g_testStringsHeld, 0);

    // One nested name is enough: the flat values no longer count.
    ClearTestSettings();
    StoreTestSetting(L"flipSeconds", DWORD(15));
    StoreTestSetting(L"dimensions.tileSize", DWORD(60));
    g_testIntSettings = {{L"dimensions.tileSize", 60}};
    g_testStringSettings.clear();
    LoadSettings();
    CHECK_EQ(g_settings.flipSec.load(), 6);
    CHECK_EQ(g_settings.tileSize.load(), 60);

    ClearTestSettings();
    g_testIntSettings.clear();
    g_testStringSettings.clear();
    LoadSettings();
    CHECK_EQ(g_settings.flipSec.load(), 6);
    CHECK_EQ(g_settings.position.load(), (int)kPosStartButton);
    CHECK_EQ(g_settings.edgePadding.load(), 0);
}


// FONT SIZE SETTINGS TEST
// Checks that the font size settings read today's sizes when missing, clamp
// to 8 to 32, and leave text sizes and row heights as before at defaults.
TEST(LoadSettings_FontSizes) {
    ClearTestSettings();
    g_testIntSettings = {{L"dimensions.tileSize", 48}};
    g_testStringSettings.clear();
    LoadSettings();
    CHECK_EQ(g_settings.tileNameFont.load(), 12);
    CHECK_EQ(g_settings.liveHeadingFont.load(), 15);
    CHECK_EQ(g_settings.liveTextFont.load(), 12);
    CHECK_EQ(g_settings.groupNameFont.load(), 14);
    CHECK_EQ(g_settings.appNameFont.load(), 14);
    CHECK_EQ(ScaleLiveText(12), 12.0);
    CHECK_EQ(ScaleLiveText(15), 15.0);
    CHECK_EQ(ScaleLiveHeading(18), 18.0);
    CHECK_EQ(ScaleAppListText(16), 16.0);
    CHECK_EQ(BrandRow(), 24.0);
    CHECK_EQ(GridFromSettings().header, 32.0);
    CHECK_EQ(FitTextRow(14, 16, 40), 40.0);
    CHECK_EQ(FitTextRow(ScaleAppListText(16), 16, 40), 40.0);

    g_testIntSettings = {{L"dimensions.tileNameFontSize", 40},
                         {L"dimensions.liveHeadingFontSize", 30},
                         {L"dimensions.liveTextFontSize", 18},
                         {L"dimensions.groupNameFontSize", 3},
                         {L"dimensions.allAppsFontSize", 28}};
    LoadSettings();
    CHECK_EQ(g_settings.tileNameFont.load(), 32);
    CHECK_EQ(g_settings.liveHeadingFont.load(), 30);
    CHECK_EQ(g_settings.liveTextFont.load(), 18);
    CHECK_EQ(ScaleLiveHeading(18), 36.0);
    CHECK_EQ(g_settings.groupNameFont.load(), 8);
    CHECK_EQ(g_settings.appNameFont.load(), 28);
    CHECK_EQ(ScaleLiveText(12), 18.0);
    CHECK_EQ(ScaleAppListText(16), 32.0);
    CHECK_EQ(BrandRow(), 51.0);
    CHECK_EQ(FitTextRow(32, 16, 40), 59.0);

    g_testIntSettings.clear();
    LoadSettings();
}


// FONT WEIGHT SETTINGS TEST
// Checks that the font weight settings read today's weights when missing or
// unknown, parse every option, and weigh live face text by their rule.
TEST(LoadSettings_FontWeights) {
    ClearTestSettings();
    g_testStringSettings.clear();
    LoadSettings();
    CHECK_EQ(g_settings.tileNameWeight.load(), 400);
    CHECK_EQ(g_settings.liveHeadingWeight.load(), 600);
    CHECK_EQ(g_settings.liveTextWeight.load(), 400);
    CHECK_EQ(g_settings.groupNameWeight.load(), 400);
    CHECK_EQ(g_settings.appNameWeight.load(), 400);
    // At the default, headlines stay Semibold and the rest Regular, as before.
    CHECK_EQ(LiveTextWeight(kHeadlineText, 600), 600);
    CHECK_EQ(LiveTextWeight(kLargeHeadingText, 600), 400);
    CHECK_EQ(LiveTextWeight(400, 600), 400);

    CHECK_EQ(ParseFontWeight(L"light", 1), 300);
    CHECK_EQ(ParseFontWeight(L"semilight", 1), 350);
    CHECK_EQ(ParseFontWeight(L"normal", 1), 400);
    CHECK_EQ(ParseFontWeight(L"semibold", 1), 600);
    CHECK_EQ(ParseFontWeight(L"bold", 1), 700);
    CHECK_EQ(ParseFontWeight(L"", 1), 1);
    CHECK_EQ(ParseFontWeight(L"Bold", 1), 1);
    CHECK_EQ(ParseFontWeight(L"heavy", 1), 1);

    CHECK_EQ(LiveTextWeight(kHeadlineText, 700), 700);
    CHECK_EQ(LiveTextWeight(kLargeHeadingText, 700), 600);
    CHECK_EQ(LiveTextWeight(kLargeHeadingText, 400), 350);
    CHECK_EQ(LiveTextWeight(kLargeHeadingText, 300), 300);
    CHECK_EQ(LiveTextWeight(400, 700), 400);
    CHECK_EQ(LiveTextWeight(400, 350), 350);

    g_testStringSettings = {{L"dimensions.tileNameFontWeight", L"bold"},
                            {L"dimensions.liveHeadingFontWeight", L"light"},
                            {L"dimensions.liveTextFontWeight", L"semibold"},
                            {L"dimensions.groupNameFontWeight", L"semibold"},
                            {L"dimensions.allAppsFontWeight", L"nonsense"}};
    LoadSettings();
    CHECK_EQ(g_settings.tileNameWeight.load(), 700);
    CHECK_EQ(g_settings.liveHeadingWeight.load(), 300);
    CHECK_EQ(g_settings.liveTextWeight.load(), 600);
    CHECK_EQ(g_settings.groupNameWeight.load(), 600);
    CHECK_EQ(g_settings.appNameWeight.load(), 400);

    g_testStringSettings.clear();
    LoadSettings();
}


// SHELL STRING READERS TEST
// Checks that ItemName, ItemString and KnownFolderPath read what the shell
// has, and "" for a name, property or folder it has none of.
TEST(ShellStrings_ReadOrGiveEmpty) {
    std::wstring dir = g_test.temp + L"\\shell-strings";
    MakeFile(dir, L"plain.txt");
    std::wstring path = dir + L"\\plain.txt";
    winrt::com_ptr<IShellItem2> item;
    CHECK(SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr,
                                                IID_PPV_ARGS(item.put()))));
    CHECK_EQ(ItemName(item.get(), SIGDN_FILESYSPATH), path);
    CHECK_EQ(ItemName(item.get(), SIGDN_PARENTRELATIVEPARSING), L"plain.txt");
    CHECK_EQ(ItemString(item.get(), kPkeyLinkTarget), L"");
    CHECK_EQ(ItemString(nullptr, kPkeyLinkTarget), L"");

    wchar_t windows[MAX_PATH];
    GetWindowsDirectoryW(windows, MAX_PATH);
    CHECK_EQ(Lower(KnownFolderPath(FOLDERID_Windows)), Lower(windows));
    CHECK_EQ(KnownFolderPath(GUID{}), L"");

    item = nullptr;
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}


// DIRECTORY ENTRY WALKER TEST
// Checks that ForEachEntry sees every entry, dots included, stops when told
// and reports a folder it cannot list.
TEST(ForEachEntry_SeesAllAndStopsWhenTold) {
    std::wstring dir = g_test.temp + L"\\walk";
    MakeFile(dir, L"a.txt");
    MakeFile(dir + L"\\sub", L"b.txt");
    for (bool fast : {false, true}) {
        std::vector<std::wstring> seen;
        CHECK(ForEachEntry(dir + L"\\*", {.fast = fast},
                           [&](WIN32_FIND_DATAW const& fd) {
                               seen.push_back(fd.cFileName);
                               return true;
                           }));
        std::sort(seen.begin(), seen.end());
        CHECK(seen ==
              (std::vector<std::wstring>{L".", L"..", L"a.txt", L"sub"}));
    }
    int calls = 0;
    CHECK(ForEachEntry(dir + L"\\*", {}, [&](WIN32_FIND_DATAW const&) {
        calls++;
        return false;
    }));
    CHECK_EQ(calls, 1);
    CHECK(!ForEachEntry(dir + L"\\missing\\*", {},
                        [](WIN32_FIND_DATAW const&) { return true; }));

    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}


// WINDOW DPI READER TEST
// Checks that WindowDpi reads a window's DPI, and without one the fallback
// given, else the system's.
TEST(WindowDpi_FallsBackAsAsked) {
    CHECK_EQ(WindowDpi(nullptr), GetDpiForSystem());
    CHECK_EQ(WindowDpi(nullptr, 96), 96u);
    CHECK_EQ(WindowDpi(nullptr, 144), 144u);
    HWND wnd = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0,
                               nullptr, nullptr, nullptr, nullptr);
    CHECK(wnd != nullptr);
    CHECK(GetDpiForWindow(wnd) != 0);
    CHECK_EQ(WindowDpi(wnd), GetDpiForWindow(wnd));
    CHECK_EQ(WindowDpi(wnd, 96), GetDpiForWindow(wnd));
    DestroyWindow(wnd);
}


// COUNT FORMATTER TEST
// Checks that CountText says none, one and many of a noun.
TEST(CountText_SaysNoneOneAndMany) {
    CHECK_EQ(CountText(0, L"note"), L"no notes");
    CHECK_EQ(CountText(1, L"note"), L"1 note");
    CHECK_EQ(CountText(2, L"upcoming event"), L"2 upcoming events");
    CHECK_EQ(CountText(50000, L"file"), L"50000 files");
}
