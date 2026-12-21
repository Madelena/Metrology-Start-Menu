// =============================================================================
// STEAM TESTS
// =============================================================================
// Pins the VDF parser, the Steam tile id helpers, what the art cache pruner
// may delete and which targets Launch runs by their scheme, a Steam game's
// among them; included by run.cpp.


// VDF TEXT PARSER
// Parses KeyValues `text` into a root node, keeping what `path` allows.
static VdfNode ParseVdfText(std::string const& text,
                            std::vector<std::string> const& path = {}) {
    VdfNode root;
    char const* p = text.data();
    ParseVdf(p, p + text.size(), &root, path);
    return root;
}

// An app manifest in the shape Steam writes, with the oddities it allows.
static char const* const kManifest =
    "\"AppState\"\n"
    "{\n"
    "\t\"appid\"\t\t\"440\"\n"
    "\t\"name\"\t\t\"Team \\\"Fortress\\\" 2\"\n"
    "\t\"StateFlags\"\t\t\"4\"\n"
    "\t\"installdir\"\t\t\"C:\\\\Games\\\\tf2\"\n"
    "\t// a comment \"with\" { braces }\n"
    "\t\"UserConfig\"\n"
    "\t{\n"
    "\t\t\"language\"\t\t\"english\"\n"
    "\t}\n"
    "\tbare value\n"
    "\t\"mac\" \"only\" [$OSX]\n"
    "\t\"multi\" \"a\\nb\\tc\"\n"
    "}\n";


// VDF PARSE TEST
// Checks that ParseVdf reads keys lowercased, values as written, escapes,
// comments, bare tokens, platform conditions and subtrees.
TEST(ParseVdf_ReadsManifest) {
    VdfNode root = ParseVdfText(kManifest);
    CHECK_EQ(root.children.size(), 1u);
    CHECK(root.values.empty());
    VdfNode const* state = VdfChild(&root, "appstate");
    CHECK(state != nullptr);
    CHECK(VdfChild(&root, "AppState") == nullptr);
    CHECK_EQ(VdfValue(state, "appid"), "440");
    CHECK_EQ(VdfValue(state, "name"), "Team \"Fortress\" 2");
    CHECK_EQ(VdfValue(state, "stateflags"), "4");
    CHECK_EQ(VdfValue(state, "installdir"), "C:\\Games\\tf2");
    CHECK_EQ(VdfValue(state, "bare"), "value");
    CHECK_EQ(VdfValue(state, "mac"), "only");
    CHECK_EQ(VdfValue(state, "multi"), "a\nb\tc");
    CHECK_EQ(VdfValue(state, "missing"), "");
    CHECK_EQ(state ? state->values.size() : 0, 7u);
    CHECK_EQ(VdfValue(VdfChild(state, "userconfig"), "language"), "english");
    CHECK(VdfChild(nullptr, "x") == nullptr);
    CHECK_EQ(VdfValue(nullptr, "x"), "");
}


// VDF PATH TEST
// Checks that a `path` keeps only the subtree it names, without the values
// of the keys on the way down.
TEST(ParseVdf_PathKeepsOneSubtree) {
    VdfNode root = ParseVdfText(kManifest, {"appstate", "userconfig"});
    VdfNode const* state = VdfChild(&root, "appstate");
    CHECK(state != nullptr);
    CHECK_EQ(state ? state->values.size() : 99, 0u);
    CHECK_EQ(VdfValue(VdfChild(state, "userconfig"), "language"), "english");

    root = ParseVdfText(kManifest, {"nothere"});
    CHECK(root.children.empty());
    root = ParseVdfText("\"a\" { \"k\" \"1\" } \"b\" { \"k\" \"2\" }", {"b"});
    CHECK_EQ(root.children.size(), 1u);
    CHECK_EQ(VdfValue(VdfChild(&root, "b"), "k"), "2");
}


// VDF MALFORMED TEST
// Checks that ParseVdf keeps what it read of text that ends early, takes the
// last of a repeated value, and stops at 64 levels of nesting.
TEST(ParseVdf_MalformedText) {
    VdfNode root = ParseVdfText("\"a\" { \"b\" \"c\" \"d\"");
    CHECK_EQ(VdfValue(VdfChild(&root, "a"), "b"), "c");
    CHECK_EQ(VdfChild(&root, "a")->values.size(), 1u);

    root = ParseVdfText("\"k\" \"1\" \"K\" \"2\" \"open");
    CHECK_EQ(VdfValue(&root, "k"), "2");
    CHECK_EQ(root.values.size(), 1u);

    CHECK(ParseVdfText("").children.empty());
    CHECK(ParseVdfText("}").children.empty());

    std::string deep;
    for (int i = 0; i < 80; i++) deep += "\"n\" { ";
    deep += "\"leaf\" \"1\"";
    root = ParseVdfText(deep);
    int depth = 0;
    for (VdfNode const* n = &root; n; n = VdfChild(n, "n")) depth++;
    CHECK_EQ(depth, 66);

    // A null node parses and keeps nothing.
    char const* p = kManifest;
    ParseVdf(p, p + strlen(kManifest), nullptr, {});
    CHECK(p == kManifest + strlen(kManifest));
}


// STEAM ID TEST
// Checks that SteamAppId reads only a 32-bit decimal appid from a Steam tile
// id, and the ids and URLs made from one.
TEST(SteamAppId_TileIdsAndUrls) {
    CHECK_EQ(SteamAppId(L"steam://rungameid/440"), 440u);
    CHECK_EQ(SteamAppId(L"steam://rungameid/4294967295"), 4294967295u);
    CHECK_EQ(SteamAppId(L"steam://rungameid/4294967296"), 0u);
    CHECK_EQ(SteamAppId(L"steam://rungameid/12345678901234567890"), 0u);
    CHECK_EQ(SteamAppId(L"steam://rungameid/"), 0u);
    CHECK_EQ(SteamAppId(L"steam://rungameid/44x"), 0u);
    CHECK_EQ(SteamAppId(L"Steam://rungameid/440"), 0u);
    CHECK_EQ(SteamAppId(L"MSEdge"), 0u);
    CHECK_EQ(SteamTileId(440), L"steam://rungameid/440");
    CHECK_EQ(SteamNewsUrl(440),
             L"https://store.steampowered.com/feeds/news/app/440/?l=english");
}


// SCHEME TARGET TEST
// Checks that IsSchemeTarget takes settings pages, shell folders and URLs as
// schemes, and every AppsFolder id, a drive path among them, as an id.
TEST(IsSchemeTarget_SchemesNotDrivePaths) {
    for (auto scheme : {L"ms-settings:", L"ms-settings:yourinfo", L"shell:Personal",
                        L"shell:My Music", L"steam://rungameid/440",
                        L"steam://nav/games/details/440", L"https://a.com/page",
                        L"com.epicgames.launcher://apps/x", L"mailto:a@b.c"}) {
        CHECK(IsSchemeTarget(scheme));
    }
    for (auto id : {L"C:\\Program Files\\App\\app.exe", L"d:/tools/x.exe", L"C:",
                    L"Microsoft.Windows.Explorer", L"MSEdge",
                    L"Microsoft.WindowsCalculator_8wekyb3d8bbwe!App",
                    L"{6D809377-6AF0-444B-8957-A3773F02200E}\\App\\app.exe",
                    L"\\\\server\\share\\app.exe", L"https://a.com/#!/page",
                    L"{6D809377}\\odd:name.exe", L"1:x", L":x", L""}) {
        CHECK(!IsSchemeTarget(id));
    }
}


// STEAM ART PRUNER TEST
// Checks that PruneSteamArt removes an unpinned game's folder and leaves a
// pinned one's, a folder not named by an appid, a loose file, and a junction
// with the files behind it.
TEST(PruneSteamArt_OnlyUnpinnedGameFolders) {
    namespace fs = std::filesystem;
    fs::path cache = SteamArtFolder(0);
    fs::path outside = fs::path(g_test.temp) / L"outside";
    for (auto dir : {cache / L"440", cache / L"570", cache / L"notes", outside}) {
        fs::create_directories(dir);
        CHECK(WriteBytes((dir / L"art.jpg").wstring(), "x"));
    }
    CHECK(WriteBytes((cache / L"loose.jpg").wstring(), "x"));
    // A junction needs no privilege, unlike a symbolic link.
    std::wstring link = L"cmd /c mklink /J \"" + (cache / L"730").wstring() +
                        L"\" \"" + outside.wstring() + L"\" >nul";
    CHECK_EQ(_wsystem(link.c_str()), 0);

    PruneSteamArt({L"440"});
    CHECK(fs::exists(cache / L"440" / L"art.jpg"));
    CHECK(!fs::exists(cache / L"570"));
    CHECK(fs::exists(cache / L"notes" / L"art.jpg"));
    CHECK(fs::exists(cache / L"loose.jpg"));
    CHECK(fs::exists(cache / L"730"));
    CHECK(fs::exists(outside / L"art.jpg"));

    // The junction itself goes first, so nothing behind it is removed.
    RemoveDirectoryW((cache / L"730").c_str());
    std::error_code ignored;
    fs::remove_all(cache, ignored);
    fs::remove_all(outside, ignored);
}
