// =============================================================================
// UI STATE TESTS
// =============================================================================
// Pins what Customize tile, the Tile shade it sets and website tiles do
// without XAML; included by run.cpp.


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


// SHADE RESOLVER TEST
// Checks that Auto keeps each source's own shade, an empty one coming back
// as ShadeLook{}, and that Custom looks the same from any source, each
// checked effect at its strength and an unchecked one at none.
TEST(ResolveShade_AutoKeepsTheSourcesOwnAndCustomCombines) {
    ShadeLook feed{.darken = kShadeAlpha};
    ShadeLook stats{.darken = 60 * 255 / 100};
    ShadeLook band{.gradient = kGradientAlpha, .band = 40};
    ShadeLook recent{.accent = kShadeAlpha};
    TileShade autoShade;
    CHECK(ResolveShade(autoShade, feed) == feed);
    CHECK(ResolveShade(autoShade, stats) == stats);
    CHECK(ResolveShade(autoShade, band) == band);
    CHECK(ResolveShade(autoShade, recent) == recent);
    CHECK(ResolveShade(autoShade, ShadeLook{.darken = 0}) == ShadeLook{});
    CHECK(ResolveShade(autoShade, ShadeLook{.band = 40}) == ShadeLook{});
    CHECK(ResolveShade(autoShade, ShadeLook{}) == ShadeLook{});
    // Makes a Custom shade with the effects in `on` checked.
    auto custom = [](int on) {
        TileShade shade;
        shade.custom = true;
        shade.on = on;
        return shade;
    };
    int all = (1 << kShadeEffects) - 1;
    for (auto const& own : {feed, stats, band, recent, ShadeLook{}}) {
        CHECK(ResolveShade(custom(0), own) == ShadeLook{});
        CHECK(ResolveShade(custom(1 << kShadeDarken), own) ==
              (ShadeLook{.darken = kShadeAlpha}));
        CHECK(ResolveShade(custom(1 << kShadeAccent), own) ==
              (ShadeLook{.accent = kShadeAlpha}));
        CHECK(ResolveShade(custom(1 << kShadeGradient), own) ==
              (ShadeLook{.gradient = kGradientAlpha}));
        CHECK(ResolveShade(custom(1 << kShadeBlur), own) ==
              (ShadeLook{.blur = 1}));
        CHECK(ResolveShade(custom(all), own) ==
              (ShadeLook{.blur = 1, .accent = kShadeAlpha,
                         .darken = kShadeAlpha, .gradient = kGradientAlpha}));
    }
    // Strengths map to alphas and Blur's multiple; 0 is no layer at all.
    TileShade shade = custom(all);
    shade.strength = {100, 100, 20, 100};
    CHECK(ResolveShade(shade, {}) ==
          (ShadeLook{.blur = 2, .accent = 51, .darken = 255, .gradient = 255}));
    shade.strength = {0, 25, 0, 0};
    CHECK(ResolveShade(shade, {}) == (ShadeLook{.gradient = 64}));
    shade.strength = {0, 0, 0, 0};
    CHECK(ResolveShade(shade, feed) == ShadeLook{});
    // An unchecked effect keeps its strength but draws nothing.
    shade = custom(1 << kShadeDarken);
    shade.strength = {30, 90, 90, 90};
    CHECK(ResolveShade(shade, {}) == (ShadeLook{.darken = 30 * 255 / 100}));
    // Today's sources at their own strengths: 45% and the gallery's 0x80.
    CHECK_EQ((int)kShadeAlpha, 114);
    CHECK_EQ((int)kGradientAlpha, 128);
}


// SHADE BLUR SIGMA TEST
// Checks that Blur's standard deviation follows the face's shorter side and
// stays within what Direct2D's blur takes.
TEST(ShadeBlurSigma_ScalesWithTheFace) {
    CHECK_EQ(ShadeBlurSigma(100, 100), 5.0f);
    CHECK_EQ(ShadeBlurSigma(310, 150), 7.5f);
    CHECK_EQ(ShadeBlurSigma(150, 310), 7.5f);
    CHECK_EQ(ShadeBlurSigma(2, 2), 0.5f);
    CHECK_EQ(ShadeBlurSigma(1e6, 1e6), 250.0f);
    // Custom Blur's strength scales it, 50 being the multiple 1.
    CHECK_EQ(ShadeBlurSigma(100, 100, 2), 10.0f);
    CHECK_EQ(ShadeBlurSigma(100, 100, 0.5), 2.5f);
}


// COLOR LAYERER TEST
// Checks that LayerColors draws as the two colors stacked, as Tile backplate
// folds itself into the Fluent fill (TileFill).
TEST(LayerColors_DrawsAsTheTwoStacked) {
    auto argb = [](wui::Color c) {
        return (uint32_t)c.A << 24 | (uint32_t)c.R << 16 | (uint32_t)c.G << 8 |
               c.B;
    };
    auto color = wui::ColorHelper::FromArgb;
    auto red = color(0x80, 0xFF, 0, 0);
    auto blue = color(0xFF, 0, 0, 0xFF);
    auto clear = color(0, 0, 0, 0);
    // Half red over opaque blue: opaque, half of each.
    CHECK_EQ(argb(LayerColors(red, blue)), 0xFF80007Fu);
    // Opaque on top hides the bottom; clear on top shows it as it is.
    CHECK_EQ(argb(LayerColors(blue, red)), argb(blue));
    CHECK_EQ(argb(LayerColors(clear, red)), argb(red));
    CHECK_EQ(argb(LayerColors(clear, clear)), 0u);
    // The Fluent fills over each theme's backplate.
    CHECK_EQ(argb(LayerColors(color(0x1F, 0xFF, 0xFF, 0xFF), BackplateColor(true))),
             0xBC444444u);
    CHECK_EQ(argb(LayerColors(color(0xB3, 0xFF, 0xFF, 0xFF), BackplateColor(false))),
             0xE8F9F9F9u);
}


// EASE SAMPLE TEST
// Checks that SampleEase pins its ends, follows a straight curve exactly and
// plays the page slide's ease-out well ahead of time midway.
TEST(SampleEase_FollowsTheCurve) {
    CHECK_EQ(SampleEase(0.1, 0.9, 0.2, 1, -1), 0.0);
    CHECK_EQ(SampleEase(0.1, 0.9, 0.2, 1, 2), 1.0);
    CHECK(std::abs(SampleEase(0, 0, 1, 1, 0.3) - 0.3) < 1e-6);
    CHECK(std::abs(SampleEase(0.1, 0.9, 0.2, 1, 0.5) - 0.96624) < 1e-4);
    CHECK(std::abs(SampleEase(0.1, 0.9, 0.2, 1, 0.1) - 0.58527) < 1e-4);
}


// PAGE PROGRESS TEST
// Checks that EstimatePageProgress runs from `from` to `to` either way, and
// that a zero-length slide reads as done.
TEST(EstimatePageProgress_FollowsTheSlide) {
    CHECK_EQ(EstimatePageProgress(0, 1, 0, 250), 0.0);
    CHECK_EQ(EstimatePageProgress(0, 1, 300, 250), 1.0);
    CHECK(std::abs(EstimatePageProgress(0, 1, 125, 250) - 0.96624) < 1e-4);
    // Example: a reversal from 0.6 back to the tiles, halfway through.
    CHECK(std::abs(EstimatePageProgress(0.6, 0, 50, 100) - 0.6 * 0.03376) < 1e-4);
    CHECK_EQ(EstimatePageProgress(0.4, 1, 0, 0), 1.0);
}
