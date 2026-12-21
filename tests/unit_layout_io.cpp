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


// The mod's layout state, set up for LoadLayout and SaveLayout to run in the
// test exe and put back after: the grid settings read as 0 here, which no
// group can be arranged for.
struct LayoutSandbox {
    Layout layout = g_layout;
    bool loaded = g_layoutLoaded;
    TileGrid grid = g_grid;
    std::wstring path = LayoutPath();
    std::wstring bad = path + L".bad";

    LayoutSandbox() {
        g_layout = Layout();
        g_layoutLoaded = false;
        g_settings.columns = 2;
        g_settings.groupCells = 6;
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
        g_settings.columns = g_settings.groupCells = g_settings.tileSize = 0;
        g_settings.tileGap = g_settings.columnGap = g_settings.groupGap = 0;
        g_settings.fullScreenScale = 0;
        g_layout = std::move(layout);
        g_layoutLoaded = loaded;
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


// BAD LAYOUT TEST
// Checks that LoadLayout moves a layout.json that does not parse, is empty
// or holds a wrong-typed value aside to layout.json.bad, over an older one,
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
