// =============================================================================
// UI STATE TESTS
// =============================================================================
// Pins what Customize tile and website tiles do without XAML; included by
// run.cpp.


// The mod's layout, emptied for a test to fill and put back after.
struct UiLayoutSandbox {
    Layout layout = g_layout;

    UiLayoutSandbox() { g_layout = Layout(); }

    ~UiLayoutSandbox() { g_layout = std::move(layout); }
};


// EDIT MAKER
// Makes the edit Customize tile holds for the tile with `id` at `gi`, `ti`.
static TileEdit EditOf(int gi, int ti, std::wstring const& id) {
    TileEdit e;
    e.gi = gi;
    e.ti = ti;
    e.id = id;
    return e;
}


// EDITED TILE AT ITS PLACE TEST
// Checks that FindEditedTile takes the tile at the edit's place, even with
// another of its id before it.
TEST(FindEditedTile_TakesTheTileAtItsPlace) {
    UiLayoutSandbox sandbox;
    g_layout.groups.push_back(Group{L"A", 0, {Tile{L"X"}, Tile{L"Y"}}});
    g_layout.groups.push_back(Group{L"B", 0, {Tile{L"Y"}, Tile{L"X"}}});
    TileEdit e = EditOf(1, 1, L"X");
    CHECK(FindEditedTile(e) == &g_layout.groups[1].tiles[1]);
    CHECK_EQ(e.gi, 1);
    CHECK_EQ(e.ti, 1);
    CHECK(!e.hidden);
}


// SHIFTED EDITED TILE TEST
// Checks that FindEditedTile follows a tile the layout shifted when it alone
// has the id, and finds none when another has it too, leaving the edit's
// place alone.
TEST(FindEditedTile_FollowsOnlyAnUnambiguousId) {
    UiLayoutSandbox sandbox;
    g_layout.groups.push_back(Group{L"A", 0, {Tile{L"W"}, Tile{L"Y"}}});
    g_layout.groups.push_back(Group{L"B", 0, {Tile{L"X"}, Tile{L"Z"}}});
    // The tile was at 1, 1 before the one ahead of it went.
    TileEdit e = EditOf(1, 1, L"X");
    CHECK(FindEditedTile(e) == &g_layout.groups[1].tiles[0]);
    CHECK_EQ(e.gi, 1);
    CHECK_EQ(e.ti, 0);

    g_layout.groups[0].tiles[0].id = L"X";
    e = EditOf(1, 1, L"X");
    CHECK(FindEditedTile(e) == nullptr);
    CHECK_EQ(e.gi, 1);
    CHECK_EQ(e.ti, 1);
}


// HIDDEN EDITED TILE TEST
// Checks that FindEditedTile looks among missing tiles only when asked, and
// only when no shown tile has the id.
TEST(FindEditedTile_LooksAmongMissingTilesWhenAsked) {
    UiLayoutSandbox sandbox;
    g_layout.groups.push_back(Group{L"A", 0, {Tile{L"Y"}}});
    g_layout.groups[0].missing.push_back(Tile{L"X"});
    TileEdit e = EditOf(0, 0, L"X");
    CHECK(FindEditedTile(e) == nullptr);
    CHECK(FindEditedTile(e, true) == &g_layout.groups[0].missing[0]);
    CHECK(e.hidden);
    CHECK_EQ(e.ti, 0);

    // Two missing tiles of the id cannot be told apart.
    g_layout.groups[0].missing.push_back(Tile{L"X"});
    e = EditOf(0, 5, L"X");
    CHECK(FindEditedTile(e, true) == nullptr);

    // A shown tile of the id wins over the missing ones.
    g_layout.groups[0].tiles.push_back(Tile{L"X"});
    e = EditOf(0, 5, L"X");
    CHECK(FindEditedTile(e, true) == &g_layout.groups[0].tiles[1]);
    CHECK(!e.hidden);
}


// PAGE DECODER TEST
// Checks that DecodePage drops a UTF-8 character cut at the end, with or
// without a byte order mark, and keeps a Windows-1252 page's last letter.
TEST(DecodePage_DropsOnlyACutUtf8Character) {
    CHECK_EQ(DecodePage("a\xC3\xA9"), std::wstring(L"a\u00E9"));
    CHECK_EQ(DecodePage("\xEF\xBB\xBF" "a\xC3\xA9\xE2\x82"),
             std::wstring(L"a\u00E9"));
    CHECK_EQ(DecodePage("\xE9t\xE9"), std::wstring(L"\u00E9t\u00E9"));
    CHECK_EQ(DecodePage("\xE9"), std::wstring(L"\u00E9"));
    CHECK_EQ(DecodePage(""), std::wstring());
}
