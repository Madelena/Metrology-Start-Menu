// =============================================================================
// LAYOUT IMPORT TESTS
// =============================================================================
// Tests exporting and importing layout files and reading Windows 11's pins;
// included by run.cpp after unit_layout_io.cpp, whose LayoutSandbox it uses.

// A layout as another PC might export it: Fluent, 8 cells across, two groups.
static char const kExported[] =
    R"({"version":1,"columns":3,"allApps":false,"height":700,)"
    R"("theme":"dark","tileStyle":"fluent","background":"flat",)"
    R"("fullScreen":"off","iconStyle":"glass","liveTileAnimation":"flip",)"
    R"("backgroundPicture":"","cells":8,"groups":[)"
    R"({"name":"Work","column":0,"tiles":[)"
    R"({"id":"App.A","size":2,"live":true,"row":0,"col":0},)"
    R"({"id":"App.B","size":1,"live":true,"row":0,"col":4},)"
    R"({"id":"Not.Here","size":1,"live":true,"row":0,"col":6}]},)"
    R"({"name":"Play","column":1,"tiles":[)"
    R"({"id":"rss:https://example.com/feed","size":1,"live":true,"row":0,"col":0},)"
    R"({"id":"Gone.Too","size":1,"live":true,"row":0,"col":2}]}]})";


// TEST LAYOUT READER
// Reads `json` as a layout, into `cells` its cells across a group.
static Layout TestLayout(std::string const& json, int& cells) {
    auto layout = LayoutFromJson(json, cells);
    CHECK(layout.has_value());
    return layout.value_or(Layout());
}


// TEST INSTALL CHECKER
// Checks a tile id against the apps the import tests treat as installed.
static bool TestInstalled(std::wstring const& id) {
    return IsAppless(id) || id.starts_with(L"App.");
}


// GROUP ID LISTER
// Lists a group's tile ids in order, for comparing.
static std::vector<std::wstring> GroupIds(Group const& g) {
    std::vector<std::wstring> ids;
    for (auto const& t : g.tiles) ids.push_back(t.id);
    return ids;
}


// REPLACE ROUND TRIP TEST
// Checks that exporting a layout, starting over, then importing the file by
// Replace gives back the same layout.json.
TEST(ImportLayout_ReplaceRoundTrips) {
    LayoutSandbox box;
    int cells = 0;
    Layout original = TestLayout(kExported, cells);
    g_layout = original;
    g_grid.cells = cells;
    std::string exported = LayoutToJson(g_layout, g_grid.cells);

    // Start over: one seeded group, in 6 cells, appearance its own.
    Layout fresh;
    fresh.unset = 0;
    fresh.groups.push_back(Group{L"Seed", 0, {Tile{L"App.Z", 1, true, 0, 0}}});
    g_layout = fresh;
    g_grid.cells = 6;

    int read = 0;
    Layout file = TestLayout(exported, read);
    auto result = ImportLayout(g_layout, file, read, kImportReplace,
                               [](std::wstring const&) { return true; });
    CHECK_EQ(result.groups, 2);
    CHECK_EQ(result.tiles, 5);
    CHECK_EQ(g_layout.groupCells, 8);
    // The All apps choice follows this PC's Windows, so it stays.
    CHECK(g_layout.allApps);
    g_layout.allApps = original.allApps;
    CHECK_EQ(LayoutToJson(g_layout, g_layout.groupCells), exported);
}


// REPLACE TEST
// Checks that Replace leaves out apps not installed, lists them once, drops a
// group left empty of apps, and keeps the choices the file lacks.
TEST(ImportLayout_ReplaceLeavesOutMissingApps) {
    LayoutSandbox box;
    g_grid.cells = 6;
    Layout into;
    into.unset = 0;
    into.theme = 2;
    into.columns = 4;
    int cells = 0;
    Layout file = TestLayout(
        R"({"cells":6,"tileStyle":"fluent","groups":[)"
        R"({"name":"Gone","column":0,"tiles":[{"id":"Not.Here","size":1,"row":0,"col":0}]},)"
        R"({"name":"Kept","column":0,"tiles":[)"
        R"({"id":"Not.Here","size":1,"row":0,"col":0},)"
        R"({"id":"App.A","size":1,"row":0,"col":2}]}]})",
        cells);
    auto result = ImportLayout(into, file, cells, kImportReplace, TestInstalled);
    CHECK(result.absent == std::vector<std::wstring>{L"Not.Here"});
    CHECK_EQ(into.groups.size(), 1u);
    CHECK_EQ(into.groups.empty() ? L"" : into.groups[0].name, L"Kept");
    // Repacked, as a tile before it was left out.
    CHECK_EQ(into.groups.empty() ? -1 : into.groups[0].tiles[0].col, 0);
    CHECK_EQ(into.tileStyle, 1);
    // Not in the file, so the layout's own.
    CHECK_EQ(into.theme, 2);
    CHECK_EQ(into.columns, 4);
    CHECK_EQ(into.unset, 0);
}


// ADD TEST
// Checks that Add appends the file's groups without apps already pinned,
// repacked for the layout's cells, and that adding it twice adds nothing.
TEST(ImportLayout_AddTwiceAddsOnce) {
    LayoutSandbox box;
    g_grid.cells = 6;
    Layout into;
    into.unset = 0;
    into.columns = 1;
    into.groups.push_back(Group{L"Mine", 0, {Tile{L"App.B", 1, true, 0, 0}}});
    int cells = 0;
    Layout file = TestLayout(kExported, cells);
    auto first = ImportLayout(into, file, cells, kImportAdd, TestInstalled);
    CHECK_EQ(first.groups, 2);
    CHECK_EQ(first.tiles, 2);
    CHECK_EQ(first.pinned, 1);
    CHECK_EQ(first.absent.size(), 2u);
    CHECK_EQ(into.groups.size(), 3u);
    if (into.groups.size() == 3) {
        CHECK(GroupIds(into.groups[1]) == std::vector<std::wstring>{L"App.A"});
        // Clamped into the layout's one group column.
        CHECK_EQ(into.groups[2].column, 0);
        CHECK_EQ(into.groups[0].tiles.size(), 1u);
    }
    // The appearance is the layout's own with Add.
    CHECK_EQ(into.tileStyle, 0);
    CHECK_EQ(into.groupCells, 6);

    auto second = ImportLayout(into, file, cells, kImportAdd, TestInstalled);
    CHECK_EQ(second.groups, 0);
    CHECK_EQ(second.tiles, 0);
    CHECK_EQ(second.pinned, 3);
    CHECK_EQ(into.groups.size(), 3u);
}


// GROUPS ONLY TEST
// Checks that importing groups in place of the layout's keeps every other
// choice, arranging the tiles for the layout's own cells.
TEST(ImportLayout_GroupsOnlyKeepsAppearance) {
    LayoutSandbox box;
    g_grid.cells = 6;
    Layout into;
    into.unset = 0;
    into.theme = 1;
    into.groups.push_back(Group{L"Old", 0, {Tile{L"App.Old", 1, true, 0, 0}}});
    Layout pins;
    pins.groups.push_back(Group{L"New", 0, {Tile{L"App.A", 1, true, 0, 0},
                                             Tile{L"App.B", 1, true, 0, 6}}});
    auto result = ImportLayout(into, pins, 8, kImportGroups, TestInstalled);
    CHECK_EQ(result.tiles, 2);
    CHECK_EQ(into.theme, 1);
    CHECK_EQ(into.groups.size(), 1u);
    if (!into.groups.empty()) {
        CHECK_EQ(into.groups[0].name, L"New");
        // Reflowed from 8 cells across into 6: the second tile fits beside.
        CHECK_EQ(into.groups[0].tiles[1].col, 2);
        CHECK_EQ(into.groups[0].tiles[1].row, 0);
    }
}


// LAYOUT FILE TEST
// Checks that ExportLayout writes what ReadLayoutFile reads back, a byte
// order mark allowed, and that a file that is not a layout is refused.
TEST(ExportLayout_ReadsBack) {
    LayoutSandbox box;
    int cells = 0;
    g_layout = TestLayout(kExported, cells);
    g_layout.groups.push_back(Group{L"Empty", 0, {}});
    g_grid.cells = cells;
    std::wstring path = g_test.temp + L"\\exported.json";
    CHECK_EQ(ExportLayout(path), L"");
    Layout back;
    int backCells = 0;
    CHECK_EQ(ReadLayoutFile(path, back, backCells), L"");
    CHECK_EQ(backCells, 8);
    // The empty group is left out, as SaveLayout leaves it.
    CHECK_EQ(back.groups.size(), 2u);
    std::string bytes = ReadBytes(path).value_or("");
    CHECK(WriteBytes(path, "\xEF\xBB\xBF" + bytes));
    CHECK_EQ(ReadLayoutFile(path, back, backCells), L"");
    CHECK(WriteBytes(path, "{\"groups\": 5}"));
    CHECK(!ReadLayoutFile(path, back, backCells).empty());
    CHECK(!ReadLayoutFile(g_test.temp + L"\\none.json", back, backCells).empty());
    DeleteFileW(path.c_str());
}


// START PIN PARSER TEST
// Checks that ParseStartPins reads packaged ids, desktop ids and shortcuts
// in order, counts entries naming no app, and refuses what is not JSON.
TEST(ParseStartPins_ReadsEveryKind) {
    int skipped = -1;
    auto pins = ParseStartPins(
        R"({"pinnedList":[)"
        R"({"desktopAppLink":"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs\\Word.lnk"},)"
        R"({"packagedAppId":"Microsoft.WindowsStore_8wekyb3d8bbwe!App"},)"
        R"({"secondaryTile":{"tileId":"x"}},)"
        R"({"desktopAppId":"MSEdge"}]})",
        skipped);
    CHECK(pins.has_value());
    CHECK_EQ(skipped, 1);
    if (pins && pins->size() == 3) {
        CHECK_EQ((*pins)[0].link,
                 L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs\\Word.lnk");
        CHECK_EQ((*pins)[0].id, L"");
        CHECK_EQ((*pins)[1].id, L"Microsoft.WindowsStore_8wekyb3d8bbwe!App");
        CHECK_EQ((*pins)[2].id, L"MSEdge");
    } else {
        CHECK_EQ(pins ? pins->size() : 0u, 3u);
    }
    CHECK(!ParseStartPins("not json", skipped).has_value());
    CHECK(!ParseStartPins(R"({"pinnedList":[5]})", skipped).has_value());
    CHECK(ParseStartPins("{}", skipped).value_or(std::vector<StartPin>{{L"x"}})
              .empty());
}


// START PIN MATCHER TEST
// Checks that MatchStartPin matches by id, by a shortcut's AppUserModelID,
// target or file name, case ignored, and gives "" for an app not installed.
TEST(MatchStartPin_TriesEachWay) {
    std::map<std::wstring, std::wstring> names{
        {L"MSEdge", L"Microsoft Edge"},
        {L"Microsoft.Office.WINWORD.EXE.15", L"Word"},
        {L"{6D809377-6AF0-444B-8957-A3773F02200E}\\Tool\\tool.exe", L"Tool"},
        {L"Contoso.App_abc!App", L"Contoso"},
    };
    std::map<std::wstring, std::wstring> targets{
        {L"c:\\program files\\tool\\tool.exe",
         L"{6D809377-6AF0-444B-8957-A3773F02200E}\\Tool\\tool.exe"}};
    CHECK_EQ(MatchStartPin({L"msedge"}, L"", L"", names, targets), L"MSEdge");
    CHECK_EQ(MatchStartPin({L"Contoso.App_abc!App"}, L"", L"", names, targets),
             L"Contoso.App_abc!App");
    StartPin word{L"", L"%ALLUSERSPROFILE%\\Programs\\Word.lnk"};
    CHECK_EQ(MatchStartPin(word, L"Microsoft.Office.WINWORD.EXE.15", L"",
                           names, targets),
             L"Microsoft.Office.WINWORD.EXE.15");
    StartPin tool{L"", L"%APPDATA%\\Programs\\Renamed.lnk"};
    CHECK_EQ(MatchStartPin(tool, L"", L"C:\\Program Files\\Tool\\tool.exe",
                           names, targets),
             L"{6D809377-6AF0-444B-8957-A3773F02200E}\\Tool\\tool.exe");
    // Its file name alone matches an app's name.
    StartPin edge{L"", L"%ALLUSERSPROFILE%\\Programs\\microsoft edge.lnk"};
    CHECK_EQ(MatchStartPin(edge, L"", L"", names, targets), L"MSEdge");
    StartPin gone{L"", L"%APPDATA%\\Programs\\Gone.lnk"};
    CHECK_EQ(MatchStartPin(gone, L"", L"", names, targets), L"");
    CHECK_EQ(MatchStartPin({L"Not.Installed!App"}, L"", L"", names, targets), L"");
}
