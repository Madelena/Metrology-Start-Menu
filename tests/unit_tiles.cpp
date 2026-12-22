// =============================================================================
// TILE PLACEMENT TESTS
// =============================================================================
// Pins ArrangeTiles and ReflowTiles as they behave today; included by run.cpp.


// TILE MAKER
// Makes a tile of `size` at `row`, `col`, -1 for unplaced.
static Tile TileAt(int size, int row, int col) {
    Tile t;
    t.size = size;
    t.row = row;
    t.col = col;
    return t;
}


// TILE CELL SHOWER
// Shows each tile as "size@row,col", for comparing a whole group at once.
static std::string ShowCells(std::vector<Tile> const& tiles) {
    std::string s;
    for (auto const& t : tiles) {
        s += std::to_string(t.size) + "@" + std::to_string(t.row) + "," +
             std::to_string(t.col) + " ";
    }
    return s;
}


// ARRANGEMENT CHECKER
// Checks that every tile has a cell inside a group g_grid.cells across, on
// its size's block, and that no two overlap; "" when so, else what is wrong.
static std::string ArrangementFault(std::vector<Tile> const& tiles) {
    for (size_t i = 0; i < tiles.size(); i++) {
        Tile const& t = tiles[i];
        if (t.row < 0 || t.col < 0) return "unplaced: " + ShowCells(tiles);
        if (t.col + kSpanCols[t.size] > g_grid.cells) {
            return "outside the group: " + ShowCells(tiles);
        }
        if (t.row % CellStep(t.size) || t.col % CellStep(t.size)) {
            return "off its block: " + ShowCells(tiles);
        }
        for (size_t j = 0; j < i; j++) {
            if (TilesCollide(t, tiles[j])) return "overlap: " + ShowCells(tiles);
        }
    }
    return "";
}


// RANDOM GROUP MAKER
// Makes up to 14 tiles of random sizes, about a fifth of them unplaced and
// the rest on cells that may overlap or lie right of the group.
static std::vector<Tile> RandomGroup(std::mt19937& rng) {
    std::vector<Tile> tiles(rng() % 15);
    for (auto& t : tiles) {
        t.size = rng() % 4;
        bool placed = rng() % 5 != 0;
        t.row = placed ? (int)(rng() % 13) : -1;
        // One coordinate alone at -1 also counts as unplaced.
        t.col = placed || rng() % 2 ? (int)(rng() % (g_grid.cells + 3)) : -1;
    }
    return tiles;
}


// ARRANGE INVARIANT TEST
// Checks over 4000 seeded random groups that ArrangeTiles ends with every
// tile on its block inside the group and none overlapping, that the anchor
// keeps its snapped cell, and that arranging again changes nothing.
TEST(ArrangeTiles_RandomGroupsKeepInvariants) {
    std::mt19937 rng(20261220);
    for (int cells : {6, 8}) {
        g_grid.cells = cells;
        for (int round = 0; round < 2000; round++) {
            std::vector<Tile> tiles = RandomGroup(rng);
            int anchor = tiles.empty() || rng() % 3 == 0
                             ? -1
                             : (int)(rng() % tiles.size());
            bool collapse = rng() % 2;
            Tile before = anchor >= 0 ? tiles[anchor] : Tile{};
            ArrangeTiles(tiles, anchor, collapse);
            std::string fault = ArrangementFault(tiles);
            CHECK_EQ(fault, "");
            if (anchor >= 0 && before.row >= 0 && before.col >= 0) {
                int step = CellStep(before.size);
                int col = std::clamp(before.col, 0, cells - kSpanCols[before.size]);
                CHECK_EQ(tiles[anchor].col, col - col % step);
                // Collapsing may lift it by whole empty bands, never push it.
                int row = before.row - before.row % step;
                CHECK(collapse ? tiles[anchor].row <= row
                               : tiles[anchor].row == row);
            }
            ArrangeTiles(tiles, -1);
            std::string settled = ShowCells(tiles);
            ArrangeTiles(tiles, -1);
            CHECK_EQ(ShowCells(tiles), settled);
            if (!fault.empty()) return;
        }
    }
    g_grid.cells = 6;
}


// ARRANGE PUSH TEST
// Checks that an overlapping tile moves straight down, the later one by
// default and the other one when the later is the anchor.
TEST(ArrangeTiles_PushesOverlapDown) {
    g_grid.cells = 6;
    std::vector<Tile> tiles = {TileAt(1, 0, 0), TileAt(1, 0, 0), TileAt(0, 1, 1)};
    ArrangeTiles(tiles, -1);
    CHECK_EQ(ShowCells(tiles), "1@0,0 1@2,0 0@4,1 ");
    tiles = {TileAt(1, 0, 0), TileAt(1, 0, 0), TileAt(0, 1, 1)};
    ArrangeTiles(tiles, 1);
    CHECK_EQ(ShowCells(tiles), "1@2,0 1@0,0 0@4,1 ");
    // A Wide tile dropped on two Mediums pushes both, and what is below them.
    tiles = {TileAt(1, 0, 0), TileAt(1, 0, 2), TileAt(1, 2, 0), TileAt(2, 0, 0)};
    ArrangeTiles(tiles, 3);
    CHECK_EQ(ShowCells(tiles), "1@2,0 1@2,2 1@4,0 2@0,0 ");
}


// ARRANGE SNAP TEST
// Checks that a placed tile is clamped into the group and snapped to its
// size's block, a Small one staying on any cell.
TEST(ArrangeTiles_ClampsAndSnaps) {
    g_grid.cells = 6;
    std::vector<Tile> tiles = {TileAt(1, 1, 5), TileAt(2, 3, 3), TileAt(0, 7, 9),
                               TileAt(3, 5, 1)};
    ArrangeTiles(tiles, -1, false);
    CHECK_EQ(ShowCells(tiles), "1@0,4 2@2,2 0@7,5 3@4,0 ");
}


// ARRANGE COLLAPSE TEST
// Checks that only whole empty two-row bands are removed, and none when
// `collapse` is false.
TEST(ArrangeTiles_CollapsesEmptyBands) {
    g_grid.cells = 6;
    std::vector<Tile> tiles = {TileAt(1, 4, 2), TileAt(0, 9, 0)};
    ArrangeTiles(tiles, -1, false);
    CHECK_EQ(ShowCells(tiles), "1@4,2 0@9,0 ");
    ArrangeTiles(tiles, -1);
    // Rows 0 to 3 and 6 to 7 go; the Small tile keeps its odd row in its band.
    CHECK_EQ(ShowCells(tiles), "1@0,2 0@3,0 ");
    // A gap beside a tile is never closed.
    tiles = {TileAt(1, 0, 4)};
    ArrangeTiles(tiles, -1);
    CHECK_EQ(ShowCells(tiles), "1@0,4 ");
}


// ARRANGE FLOW TEST
// Checks that unplaced tiles take the first free cells in order, after the
// placed ones are settled.
TEST(ArrangeTiles_FlowsUnplacedTiles) {
    g_grid.cells = 6;
    std::vector<Tile> tiles = {TileAt(1, -1, -1), TileAt(1, -1, -1), TileAt(1, -1, -1),
                               TileAt(1, -1, -1), TileAt(0, -1, -1), TileAt(2, -1, -1)};
    ArrangeTiles(tiles, -1);
    CHECK_EQ(ShowCells(tiles), "1@0,0 1@0,2 1@0,4 1@2,0 0@2,2 2@4,0 ");
    tiles = {TileAt(0, -1, -1), TileAt(1, 0, 0), TileAt(3, -1, 2)};
    ArrangeTiles(tiles, -1);
    CHECK_EQ(ShowCells(tiles), "0@0,2 1@0,0 3@2,0 ");
    std::vector<Tile> none;
    ArrangeTiles(none, -1);
    CHECK(none.empty());
}


// REFLOW EXAMPLE TEST
// Checks the example in ReflowTiles' header: six Medium tiles go from three
// across in 6 cells to four and two in 8, and back.
TEST(ReflowTiles_HeaderExample) {
    std::vector<Tile> tiles;
    for (int i = 0; i < 6; i++) tiles.push_back(TileAt(1, i / 3 * 2, i % 3 * 2));
    g_grid.cells = 8;
    ReflowTiles(tiles);
    CHECK_EQ(ShowCells(tiles), "1@0,0 1@0,2 1@0,4 1@0,6 1@2,0 1@2,2 ");
    g_grid.cells = 6;
    ReflowTiles(tiles);
    CHECK_EQ(ShowCells(tiles), "1@0,0 1@0,2 1@0,4 1@2,0 1@2,2 1@2,4 ");
}


// REFLOW BLOCK TEST
// Checks that Small tiles sharing a 2x2 block move together, keeping their
// places in it, and that an unplaced tile is left alone.
TEST(ReflowTiles_KeepsSmallBlocksTogether) {
    std::vector<Tile> tiles = {TileAt(2, 0, 0), TileAt(0, 0, 4), TileAt(0, 1, 5),
                               TileAt(1, 2, 0), TileAt(0, -1, -1)};
    g_grid.cells = 8;
    ReflowTiles(tiles);
    CHECK_EQ(ShowCells(tiles), "2@0,0 0@0,4 0@1,5 1@0,6 0@-1,-1 ");
}


// REFLOW INVARIANT TEST
// Checks over 2000 seeded random arranged groups that ReflowTiles between 6
// and 8 cells leaves a valid arrangement that ArrangeTiles does not move.
TEST(ReflowTiles_RandomGroupsKeepInvariants) {
    std::mt19937 rng(660066);
    for (int round = 0; round < 2000; round++) {
        int from = round % 2 ? 6 : 8, to = round % 2 ? 8 : 6;
        g_grid.cells = from;
        std::vector<Tile> tiles = RandomGroup(rng);
        ArrangeTiles(tiles, -1);
        g_grid.cells = to;
        ReflowTiles(tiles);
        std::string fault = ArrangementFault(tiles);
        CHECK_EQ(fault, "");
        std::string reflowed = ShowCells(tiles);
        ArrangeTiles(tiles, -1);
        CHECK_EQ(ShowCells(tiles), reflowed);
        if (!fault.empty()) break;
    }
    g_grid.cells = 6;
}


// TILE CELL RESTORE TEST
// Checks that RestoreTileCells puts recorded tiles back on their cells after
// a reflow, places a tile pinned since in its group's first free cell, and
// reflows a group made since, leaving an unpin made since in place.
TEST(RestoreTileCells_KeepsChangesMadeSince) {
    // Makes a tile of size `size` at `row`, `col` with id `id`.
    auto tile = [](wchar_t const* id, int size, int row, int col) {
        Tile t = TileAt(size, row, col);
        t.id = id;
        return t;
    };
    g_grid.cells = 6;
    std::vector<Group> groups(1);
    groups[0].tiles = {tile(L"a", 1, 0, 0), tile(L"b", 1, 0, 2),
                       tile(L"c", 1, 0, 4), tile(L"d", 1, 2, 0)};
    TileCells cells = RecordTileCells(groups);
    g_grid.cells = 8;
    ReflowTiles(groups[0].tiles);
    CHECK_EQ(ShowCells(groups[0].tiles), "1@0,0 1@0,2 1@0,4 1@0,6 ");
    groups[0].tiles.erase(groups[0].tiles.begin() + 1);
    groups[0].tiles.push_back(tile(L"e", 1, 2, 0));
    groups.emplace_back();
    groups[1].tiles = {tile(L"f", 1, 0, 6)};
    g_grid.cells = 6;
    RestoreTileCells(groups, cells);
    CHECK_EQ(ShowCells(groups[0].tiles), "1@0,0 1@0,4 1@2,0 1@0,2 ");
    CHECK_EQ(ShowCells(groups[1].tiles), "1@0,0 ");
}


// GROUP ROW TEST
// Checks GroupRows, EndRow and AppendTile: a new pin lands at the left of a
// fresh even row below every tile.
TEST(GroupRows_EndRowAndAppend) {
    std::vector<Tile> tiles = {TileAt(1, 0, 0), TileAt(0, 2, 0)};
    CHECK_EQ(GroupRows(tiles), 3);
    CHECK_EQ(GroupRows(tiles, 1), 2);
    CHECK_EQ(EndRow(tiles), 4);
    AppendTile(tiles, TileAt(2, -1, -1));
    CHECK_EQ(ShowCells(tiles), "1@0,0 0@2,0 2@4,0 ");
    CHECK_EQ(EndRow({}), 0);
}
