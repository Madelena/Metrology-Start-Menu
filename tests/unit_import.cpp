// =============================================================================
// LAYOUT IMPORT TESTS
// =============================================================================
// Tests exporting and importing layout files, reading Windows 11's pins and
// Windows 10's layouts, and the first run's wait for the welcome screen;
// included by run.cpp after unit_layout_io.cpp, whose LayoutSandbox it
// uses.

// A layout as another PC might export it: Fluent, 8 cells across, two groups,
// one tile hidden as its app is missing.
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
    R"({"id":"Gone.Too","size":1,"live":true,"row":0,"col":2},)"
    R"({"id":"Gone.Later","size":1,"live":true,"row":1,"col":0,)"
    R"("missingSince":1700000000}]}]})";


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
// Replace gives back the same layout.json, its missing tile still hidden.
TEST(ImportLayout_ReplaceRoundTrips) {
    LayoutSandbox box;
    int cells = 0;
    Layout original = TestLayout(kExported, cells);
    g_layout = original;
    g_grid.cells = cells;
    std::string exported = LayoutToJson(g_layout, g_grid.cells);

    // Reset: one seeded group, in 6 cells, appearance its own.
    Layout fresh;
    fresh.unset = 0;
    fresh.groups.push_back(Group{L"Seed", 0, {Tile{L"App.Z", 1, true, 0, 0}}});
    g_layout = fresh;
    g_grid.cells = 6;

    int read = 0;
    Layout file = TestLayout(exported, read);
    auto result = ImportLayout(
        g_layout, file, read, kImportReplace,
        [](std::wstring const& id) { return id != L"Gone.Later"; });
    CHECK_EQ(result.groups, 2);
    CHECK_EQ(result.tiles, 5);
    CHECK(result.absent.empty());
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
    // Add leaves out the hidden tile too, as its app is not installed.
    CHECK_EQ(first.absent.size(), 3u);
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


// JUMP TASK IMPORT TEST
// Checks that an imported Jump List task tile arrives without the command it
// would run, and a Jump List file tile keeps its file.
TEST(ImportLayout_DropsJumpTasks) {
    LayoutSandbox box;
    g_grid.cells = 6;
    Layout into;
    into.unset = 0;
    int cells = 0;
    Layout file = TestLayout(
        R"({"cells":6,"groups":[{"name":"Jump","column":0,"tiles":[)"
        R"({"id":"jump:task","size":1,"row":0,"col":0,"jump":{)"
        R"("app":"cmd","target":"C:\\Windows\\System32\\cmd.exe",)"
        R"("args":"/c calc","dir":"C:\\","linkAppId":"cmd","context":"x"}},)"
        R"({"id":"jump:file","size":1,"row":0,"col":2,"jump":{)"
        R"("app":"notepad","file":true,"path":"C:\\notes.txt"}}]}]})",
        cells);
    ImportLayout(into, file, cells, kImportReplace, TestInstalled);
    CHECK_EQ(into.groups.size(), 1u);
    if (!into.groups.empty() && into.groups[0].tiles.size() == 2) {
        JumpPin const& task = into.groups[0].tiles[0].jump;
        CHECK_EQ(task.app, L"cmd");
        CHECK_EQ(task.target, L"");
        CHECK_EQ(task.args, L"");
        CHECK_EQ(task.dir, L"");
        CHECK_EQ(task.linkAppId, L"");
        CHECK_EQ(task.context, L"");
        CHECK_EQ(into.groups[0].tiles[1].jump.path, L"C:\\notes.txt");
    } else {
        CHECK(false);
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
    // Any JSON object would read as a layout with no groups.
    CHECK(WriteBytes(path, "{}"));
    CHECK(!ReadLayoutFile(path, back, backCells).empty());
    CHECK(WriteBytes(path, "{\"name\": \"package\", \"version\": \"1.0\"}"));
    CHECK(!ReadLayoutFile(path, back, backCells).empty());
    CHECK(WriteBytes(path, "{\"groups\": []}"));
    CHECK_EQ(ReadLayoutFile(path, back, backCells), L"");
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



// A LayoutModification.xml as Windows 10's Export-StartLayout writes one,
// with a folder, a secondary tile and a size Start has none of.
static char const kStartXml[] =
    R"(<?xml version="1.0" encoding="utf-8"?>)"
    "\n"
    R"(<LayoutModificationTemplate Version="1" )"
    R"(xmlns="http://schemas.microsoft.com/Start/2014/LayoutModification" )"
    R"(xmlns:defaultlayout="http://schemas.microsoft.com/Start/2014/FullDefaultLayout" )"
    R"(xmlns:start="http://schemas.microsoft.com/Start/2014/StartLayout">)"
    R"(<LayoutOptions StartTileGroupCellWidth="8" />)"
    R"(<DefaultLayoutOverride><StartLayoutCollection>)"
    R"(<defaultlayout:StartLayout GroupCellWidth="8">)"
    R"(<start:Group Name="Work">)"
    R"(<start:Tile Size="4x2" Column="0" Row="0" AppUserModelID="App.Wide!App" />)"
    R"(<start:DesktopApplicationTile Size="2x2" Column="4" Row="0" )"
    R"(DesktopApplicationLinkPath="%APPDATA%\Microsoft\Windows\Start Menu\Programs\Tool.lnk" />)"
    R"(<start:SecondaryTile AppUserModelID="Edge!MicrosoftEdge" TileID="x" )"
    R"(Size="2x2" Row="2" Column="0" />)"
    R"(<start:Folder Size="2x2" Row="2" Column="2">)"
    R"(<start:Tile Size="2x2" Column="0" Row="0" AppUserModelID="App.Folded!App" />)"
    R"(</start:Folder></start:Group>)"
    R"(<start:Group Name="Play">)"
    R"(<start:DesktopApplicationTile Size="1x1" Column="0" Row="0" )"
    R"(DesktopApplicationID="MSEdge" />)"
    R"(<start:Tile Size="2x4" Column="1" Row="0" AppUserModelID="App.Odd!App" />)"
    R"(</start:Group></defaultlayout:StartLayout>)"
    R"(</StartLayoutCollection></DefaultLayoutOverride>)"
    R"(</LayoutModificationTemplate>)";


// XML LAYOUT CHECKER
// Checks that `layout` is what kStartXml holds.
static void CheckStartXml(std::optional<Win10Layout> const& layout) {
    CHECK(layout.has_value());
    if (!layout) return;
    CHECK_EQ(layout->cells, 8);
    CHECK_EQ(layout->groups.size(), 2u);
    CHECK_EQ(layout->skipped.size(), 1u);
    CHECK_EQ(layout->skipped.count(L"SecondaryTile") ? layout->skipped.at(L"SecondaryTile") : 0, 1);
    if (layout->groups.size() != 2) return;
    auto const& work = layout->groups[0];
    CHECK_EQ(work.name, L"Work");
    CHECK_EQ(work.column, -1);
    CHECK_EQ(work.tiles.size(), 3u);
    if (work.tiles.size() == 3) {
        CHECK_EQ(work.tiles[0].pin.id, L"App.Wide!App");
        CHECK_EQ(work.tiles[0].size, 2);
        CHECK_EQ(work.tiles[0].row, 0);
        CHECK_EQ(work.tiles[0].col, 0);
        CHECK_EQ(work.tiles[1].pin.id, L"");
        CHECK_EQ(work.tiles[1].pin.link,
                 L"%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs\\Tool.lnk");
        CHECK_EQ(work.tiles[1].col, 4);
        // A folder's tile joins its group without a cell.
        CHECK_EQ(work.tiles[2].pin.id, L"App.Folded!App");
        CHECK_EQ(work.tiles[2].row, -1);
        CHECK_EQ(work.tiles[2].col, -1);
    }
    auto const& play = layout->groups[1];
    CHECK_EQ(play.name, L"Play");
    CHECK_EQ(play.tiles.size(), 2u);
    if (play.tiles.size() == 2) {
        CHECK_EQ(play.tiles[0].pin.id, L"MSEdge");
        CHECK_EQ(play.tiles[0].size, 0);
        CHECK_EQ(play.tiles[1].size, 1);
        CHECK_EQ(play.tiles[1].col, 1);
    }
}


// START LAYOUT XML PARSER TEST
// Checks that ParseStartLayoutXml reads groups, tile kinds, sizes, cells and
// the cells across a group, in UTF-8 with or without a byte order mark and
// in UTF-16, and refuses what is not XML or holds no group.
TEST(ParseStartLayoutXml_ReadsGroupsAndTiles) {
    std::string text = kStartXml;
    CheckStartXml(ParseStartLayoutXml(text));
    CheckStartXml(ParseStartLayoutXml("\xEF\xBB\xBF" + text));
    std::wstring wide(winrt::to_hstring(text));
    std::string utf16 = "\xFF\xFE";
    utf16.append((char const*)wide.data(), wide.size() * 2);
    CheckStartXml(ParseStartLayoutXml(utf16));
    CHECK(!ParseStartLayoutXml("not xml").has_value());
    CHECK(!ParseStartLayoutXml("<LayoutModificationTemplate/>").has_value());
    CHECK(!ParseStartLayoutXml("").has_value());

    // A hostile Row or Column is clamped as TileFromJson clamps it.
    auto huge = ParseStartLayoutXml(
        R"(<LayoutModificationTemplate><start:Group Name="Big" )"
        R"(xmlns:start="http://schemas.microsoft.com/Start/2014/StartLayout">)"
        R"(<start:Tile Size="2x2" Column="2147483647" Row="2000000000" )"
        R"(AppUserModelID="App.Big!App" /></start:Group>)"
        R"(</LayoutModificationTemplate>)");
    CHECK(huge.has_value() && huge->groups.size() == 1 &&
          huge->groups[0].tiles.size() == 1);
    if (huge && huge->groups.size() == 1 && huge->groups[0].tiles.size() == 1) {
        CHECK_EQ(huge->groups[0].tiles[0].row, kMaxTileRow);
        CHECK_EQ(huge->groups[0].tiles[0].col, kMaxTileCol);
    }
}


// A Bond Compact Binary v1 writer, for synthetic tile grid blobs.
struct BondWriter {
    std::string out;

    // BYTE WRITER
    // Writes one byte.
    void Byte(int b) {
        out += (char)(uint8_t)b;
    }

    // VARINT WRITER
    // Writes an unsigned LEB128 varint.
    void Varint(uint64_t v) {
        do {
            uint8_t b = v & 0x7F;
            v >>= 7;
            Byte(b | (v ? 0x80 : 0));
        } while (v);
    }

    // FIELD HEADER WRITER
    // Writes a field's header, its id in the header byte up to 5.
    void Field(int id, int type) {
        if (id <= 5) {
            Byte(id << 5 | type);
        } else {
            Byte(0xC0 | type);
            Byte(id);
        }
    }

    // WIDE STRING WRITER
    // Writes a UTF-16 string's count and code units.
    void WString(std::wstring const& s) {
        Varint(s.size());
        for (wchar_t c : s) {
            Byte(c & 0xFF);
            Byte(c >> 8);
        }
    }

    // INT32 FIELD WRITER
    // Writes field `id` as a zigzag int32.
    void Int32(int id, int v) {
        Field(id, kBondInt32);
        Varint((uint32_t)((v << 1) ^ (v >> 31)));
    }

    // PAIR FIELD WRITER
    // Writes field `id` as a struct of two ints, left out when 0, as Bond
    // leaves out defaults.
    void Pair(int id, int a, int b) {
        Field(id, kBondStruct);
        if (a) Int32(0, a);
        if (b) Int32(1, b);
        Byte(kBondStop);
    }

    // STRING LIST FIELD WRITER
    // Writes field `id` as a list of wide strings.
    void Strings(int id, std::vector<std::wstring> const& list) {
        Field(id, kBondList);
        Byte(kBondWString);
        Varint(list.size());
        for (auto const& s : list) WString(s);
    }
};


// TEST TILE GRID BUILDER
// Builds a tile grid blob as the CloudStore holds one: groups Work in group
// column 1 and Play in column 0, 8 cells across, with a Wide, a Medium, a
// Small and a secondary tile.
static std::string TestTileGrid() {
    BondWriter w;
    w.out = std::string("\x02\0\0\0", 4) + std::string(12, '\0') +
            std::string("CB\x01\0", 4);
    w.Field(0, kBondStruct);
    w.Int32(20, 8);
    w.Strings(141, {L"{G1}", L"{G2}"});
    w.Byte(kBondStop);
    // The tiles, by their keys.
    w.Field(10, kBondMap);
    w.Byte(kBondWString);
    w.Byte(kBondStruct);
    w.Varint(4);
    w.WString(L"{T1}");
    w.Field(0, kBondStruct);
    w.Byte(kBondStop);
    w.Field(10, kBondWString);
    w.WString(L"P~App.Wide!App");
    w.Pair(20, 0, 0);
    w.Pair(30, 4, 2);
    w.Field(50, kBondBool);
    w.Byte(1);
    w.Byte(kBondStop);
    w.WString(L"{T2}");
    w.Field(10, kBondWString);
    w.WString(L"W~MSEdge");
    w.Pair(20, 4, 0);
    w.Pair(30, 2, 2);
    w.Field(99, kBondUInt32);
    w.Varint(7);
    w.Byte(kBondStop);
    w.WString(L"{T3}");
    w.Field(10, kBondWString);
    w.WString(L"S~Edge.Site");
    w.Pair(30, 2, 2);
    w.Byte(kBondStop);
    w.WString(L"{T4}");
    w.Field(10, kBondWString);
    w.WString(L"P~App.Small!App");
    w.Pair(20, 0, 2);
    w.Pair(30, 1, 1);
    w.Byte(kBondStop);
    // The groups, by their keys.
    w.Field(20, kBondMap);
    w.Byte(kBondWString);
    w.Byte(kBondStruct);
    w.Varint(2);
    w.WString(L"{G1}");
    w.Field(10, kBondWString);
    w.WString(L"Work");
    w.Pair(30, 1, 0);
    w.Strings(61, {L"{T1}", L"{T2}", L"{T3}"});
    w.Field(80, kBondStruct);
    w.Byte(kBondStop);
    w.Byte(kBondStop);
    w.WString(L"{G2}");
    w.Field(10, kBondWString);
    w.WString(L"Play");
    w.Pair(30, 0, 0);
    w.Strings(61, {L"{T4}"});
    w.Byte(kBondStop);
    w.Byte(kBondStop);
    return w.out;
}


// TILE GRID PARSER TEST
// Checks that ParseTileGrid reads groups in group column order with their
// tiles' apps, sizes and cells, leaves out a tile that names no app, and
// refuses a blob cut short or without its marker.
TEST(ParseTileGrid_ReadsGroupsAndTiles) {
    std::string blob = TestTileGrid();
    std::wstring diag;
    auto layout = ParseTileGrid(blob, diag);
    CHECK(layout.has_value());
    CHECK(diag.find(L"other tile fields: 99") != std::wstring::npos);
    if (layout) {
        CHECK_EQ(layout->cells, 8);
        CHECK_EQ(layout->skipped.count(L"tile of kind S"), 1u);
        CHECK_EQ(layout->groups.size(), 2u);
    }
    if (layout && layout->groups.size() == 2) {
        auto const& play = layout->groups[0];
        CHECK_EQ(play.name, L"Play");
        CHECK_EQ(play.column, 0);
        CHECK_EQ(play.tiles.size(), 1u);
        if (play.tiles.size() == 1) {
            CHECK_EQ(play.tiles[0].pin.id, L"App.Small!App");
            CHECK_EQ(play.tiles[0].size, 0);
            CHECK_EQ(play.tiles[0].row, 2);
            CHECK_EQ(play.tiles[0].col, 0);
        }
        auto const& work = layout->groups[1];
        CHECK_EQ(work.name, L"Work");
        CHECK_EQ(work.column, 1);
        CHECK_EQ(work.tiles.size(), 2u);
        if (work.tiles.size() == 2) {
            CHECK_EQ(work.tiles[0].pin.id, L"App.Wide!App");
            CHECK_EQ(work.tiles[0].size, 2);
            CHECK_EQ(work.tiles[1].pin.id, L"MSEdge");
            CHECK_EQ(work.tiles[1].size, 1);
            CHECK_EQ(work.tiles[1].col, 4);
            CHECK_EQ(work.tiles[1].row, 0);
        }
    }
    for (size_t cut : {blob.size() - 1, blob.size() / 2, (size_t)24}) {
        CHECK(!ParseTileGrid(std::string_view(blob).substr(0, cut), diag)
                   .has_value());
    }
    std::string unmarked = blob;
    unmarked[16] = 'X';
    CHECK(!ParseTileGrid(unmarked, diag).has_value());
    // A count far past the blob's end is refused, not looped over.
    std::string huge = blob.substr(0, 20) + std::string("\xCD\x0A\x12\x0A\xFF\xFF\xFF\x0F", 8);
    CHECK(!ParseTileGrid(huge, diag).has_value());
}


// WINDOWS 10 GROUP BUILDER TEST
// Checks that BuildWin10Groups gives each tile its matched app, size and
// cell, leaves out unmatched tiles, keeps a group's own column and spreads
// groups without one across the columns.
TEST(BuildWin10Groups_MatchesAndSpreads) {
    auto xml = ParseStartLayoutXml(kStartXml);
    CHECK(xml.has_value());
    if (!xml) return;
    auto pins = Win10Pins(*xml);
    CHECK_EQ(pins.size(), 5u);
    std::vector<std::wstring> ids{L"App.Wide!App", L"", L"App.Folded!App",
                                  L"MSEdge", L"App.Odd!App"};
    auto groups = BuildWin10Groups(*xml, ids, 2);
    CHECK_EQ(groups.size(), 2u);
    if (groups.size() == 2) {
        CHECK_EQ(groups[0].column, 0);
        CHECK_EQ(groups[1].column, 1);
        CHECK(GroupIds(groups[0]) ==
              (std::vector<std::wstring>{L"App.Wide!App", L"App.Folded!App"}));
        CHECK(GroupIds(groups[1]) ==
              (std::vector<std::wstring>{L"MSEdge", L"App.Odd!App"}));
        CHECK_EQ(groups[0].tiles.empty() ? -9 : groups[0].tiles[0].size, 2);
        CHECK_EQ(groups[1].tiles.empty() ? -9 : groups[1].tiles[0].size, 0);
    }
    // One column holds every group.
    for (auto const& g : BuildWin10Groups(*xml, ids, 1)) CHECK_EQ(g.column, 0);

    std::wstring diag;
    auto grid = ParseTileGrid(TestTileGrid(), diag);
    CHECK(grid.has_value());
    if (grid) {
        auto placed = BuildWin10Groups(*grid, {L"App.Small!App", L"", L"MSEdge"}, 1);
        CHECK_EQ(placed.size(), 2u);
        if (placed.size() == 2) {
            CHECK_EQ(placed[1].column, 1);
            CHECK(GroupIds(placed[1]) == std::vector<std::wstring>{L"MSEdge"});
        }
    }
}


// WINDOWS 10 TILE SIZER TEST
// Checks that Win10Size maps each Windows 10 size, and others to Medium.
TEST(Win10Size_MapsEachSize) {
    CHECK_EQ(Win10Size(1, 1), 0);
    CHECK_EQ(Win10Size(2, 2), 1);
    CHECK_EQ(Win10Size(4, 2), 2);
    CHECK_EQ(Win10Size(4, 4), 3);
    CHECK_EQ(Win10Size(2, 4), 1);
    CHECK_EQ(Win10Size(0, 0), 1);
}


// INSTALLED TILE COUNT TEST
// Checks that CountInstalledTiles counts hidden tiles and appless ones, and
// none of a layout whose apps are all missing here.
TEST(CountInstalledTiles_CountsInstalledOnly) {
    auto names = g_names;
    g_names = {{L"App.A", L"A"}};
    int cells = 0;
    Layout file = TestLayout(kExported, cells);
    // App.A and the RSS tile.
    CHECK_EQ(CountInstalledTiles(file), 2u);
    Layout gone;
    gone.groups.push_back(Group{L"Gone", 0, {Tile{L"Not.Here", 1, true, 0, 0}}});
    CHECK_EQ(CountInstalledTiles(gone), 0u);
    g_names = {{L"Gone.Later", L"Later"}};
    CHECK_EQ(CountInstalledTiles(file), 2u);
    g_names = std::move(names);
}


// FIRST RUN TEST
// Checks that with no layout.json EnsureLayout leaves the layout empty and
// unsaved for the welcome screen, and asks nothing more of LoadLayout until
// a choice is made; and that a bad layout is kept as layout.bad.json.
TEST(EnsureLayout_WaitsForWelcome) {
    LayoutSandbox box;
    auto names = g_names;
    g_names = {{L"MSEdge", L"Edge"}};
    CHECK(EnsureLayout());
    CHECK(g_welcomeDue);
    CHECK(!g_layoutLoaded);
    CHECK(g_layout.groups.empty());
    CHECK(!FileExists(box.path));
    CHECK(WriteBytes(box.path, ReadFixture(L"layout-minimal.json")));
    CHECK(!EnsureLayout());
    CHECK(g_layout.groups.empty());
    g_names = std::move(names);
    CHECK_EQ(BadLayoutPath(L"C:\\x\\layout.json"), L"C:\\x\\layout.bad.json");
}


// PLAY GROUP TEST
// Checks that PlayGroup holds the installed ones of its apps, in order.
TEST(PlayGroup_HoldsInstalledApps) {
    auto names = g_names;
    g_names = {{L"Microsoft.Windows.Photos_8wekyb3d8bbwe!App", L"Photos"},
               {L"Microsoft.WindowsStore_8wekyb3d8bbwe!App", L"Store"}};
    Group g = PlayGroup(1);
    CHECK_EQ(g.name, L"Play and explore");
    CHECK_EQ(g.column, 1);
    CHECK(GroupIds(g) ==
          (std::vector<std::wstring>{L"Microsoft.WindowsStore_8wekyb3d8bbwe!App",
                                     L"Microsoft.Windows.Photos_8wekyb3d8bbwe!App"}));
    g_names.clear();
    CHECK(PlayGroup(0).tiles.empty());
    g_names = std::move(names);
}
