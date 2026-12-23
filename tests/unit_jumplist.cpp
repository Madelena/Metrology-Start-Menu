// =============================================================================
// JUMP LIST TESTS
// =============================================================================
// Pins how Jump List names are loaded and judged, the recent items trace's
// registry diff, the icon pixels and files, Jump List tile ids, the picker's
// choices and which saved tasks may run; included by run.cpp.


// Package full name the resource tests load from; no such package exists.
static std::wstring const kTestPackage = L"Co.App_1.0.0.0_x64__8w";


// RESOURCE FORM TEST
// Checks the indirect strings IndirectForms lists for each form of resource
// reference, in order and without repeats.
TEST(IndirectForms_ListsEachResourceForm) {
    using List = std::vector<std::wstring>;
    std::wstring at = L"@{" + kTestPackage + L"?";
    CHECK(IndirectForms(L"ms-resource:Pin", kTestPackage) ==
          (List{at + L"ms-resource:Pin}", at + L"ms-resource://Co.App/Resources/Pin}"}));
    CHECK(IndirectForms(L"ms-resource:Strings/Title", kTestPackage) ==
          (List{at + L"ms-resource:Strings/Title}",
                at + L"ms-resource://Co.App/Strings/Title}",
                at + L"ms-resource://Co.App/Resources/Strings/Title}",
                at + L"ms-resource://Co.App/Resources/Title}"}));
    CHECK(IndirectForms(L"ms-resource:///Resources/Pin", kTestPackage) ==
          (List{at + L"ms-resource:///Resources/Pin}",
                at + L"ms-resource://Co.App/Resources/Pin}"}));
    // A resource of another package is also tried at the same path in ours.
    CHECK(IndirectForms(L"ms-resource://Other.App/Resources/Pin", kTestPackage) ==
          (List{at + L"ms-resource://Other.App/Resources/Pin}",
                at + L"ms-resource://Co.App/Resources/Pin}"}));
    // A full "@{...}" string from an older version of the package.
    CHECK(IndirectForms(L"@{Co.App_0.9.0.0_x64__8w?ms-resource:Pin}", kTestPackage) ==
          (List{L"@{Co.App_0.9.0.0_x64__8w?ms-resource:Pin}", at + L"ms-resource:Pin}",
                at + L"ms-resource://Co.App/Resources/Pin}"}));
    CHECK(IndirectForms(L"@shell32.dll,-21", kTestPackage) == (List{L"@shell32.dll,-21"}));
    CHECK(IndirectForms(L"ms-resource:Pin", L"").empty());
    CHECK(IndirectForms(L"Plain text", kTestPackage).empty());
}


// INDIRECT LOADER TEST
// Checks that LoadIndirect passes plain text through and never returns a
// resource string that does not load.
TEST(LoadIndirect_NeverReturnsRawResource) {
    CHECK_EQ(LoadIndirect(L"New window", kTestPackage), std::wstring(L"New window"));
    CHECK_EQ(LoadIndirect(L"", kTestPackage), std::wstring());
    CHECK_EQ(LoadIndirect(L"ms-resource:Missing", kTestPackage), std::wstring());
    CHECK_EQ(LoadIndirect(L"ms-resource:Missing", L""), std::wstring());
    CHECK_EQ(LoadIndirect(L"@nonexistent-metrology.dll,-1", L""), std::wstring());
}


// NAME KIND TEST
// Checks which names count as ids or resources, and so are never shown.
TEST(NameKind_SpotsIdsAndResources) {
    CHECK_EQ(std::wstring(NameKind(L"")), std::wstring(L"empty"));
    CHECK_EQ(std::wstring(NameKind(L"Report.docx")), std::wstring(L"name"));
    CHECK_EQ(std::wstring(NameKind(L"ms-resource:Pin")), std::wstring(L"resource"));
    CHECK_EQ(std::wstring(NameKind(L"MS-RESOURCE:Pin")), std::wstring(L"resource"));
    CHECK_EQ(std::wstring(NameKind(L"@shell32.dll,-21")), std::wstring(L"resource"));
    CHECK(LooksLikeId(L"3F2504E0-4F89-11D3-9A0C-0305E82C3301"));
    CHECK(LooksLikeId(L"{3f2504e0-4f89-11d3-9a0c-0305e82c3301}"));
    CHECK(LooksLikeId(L"::{3F2504E0-4F89-11D3-9A0C-0305E82C3301}"));
    CHECK(LooksLikeId(L"0123456789abcdef0123456789ABCDEF"));
    CHECK(!LooksLikeId(L"deadbeef"));
    CHECK(!LooksLikeId(L"3F2504E0-4F89-11D3-9A0C-0305E82C3301.docx"));
    CHECK(!LooksLikeId(L"3F2504E0x4F89-11D3-9A0C-0305E82C3301"));
    CHECK_EQ(std::wstring(NameKind(L"{3F2504E0-4F89-11D3-9A0C-0305E82C3301}")),
             std::wstring(L"id"));
}


// REGISTRY CHANGE TEST
// Checks the [trackdocs] trace's diff of two registry snapshots and its
// filter of the values it lists first.
TEST(RegistryChanges_ListsAddedRemovedAndChanged) {
    std::map<std::wstring, std::wstring> before{{L"A", L"1"}, {L"B", L"0"}, {L"D", L"5"}};
    std::map<std::wstring, std::wstring> after{{L"A", L"0"}, {L"C", L"1"}, {L"D", L"5"}};
    CHECK(RegistryChanges(before, after) ==
          (std::vector<std::wstring>{L"A: 1 -> 0", L"B: 0 -> missing", L"C: missing -> 1"}));
    CHECK(RegistryChanges(after, after).empty());
    CHECK(IsRecentItemsValue(L"Advanced\\Start_TrackDocs"));
    CHECK(IsRecentItemsValue(L"Start\\ShowRecentList"));
    CHECK(IsRecentItemsValue(L"Advanced\\JumpListItems_Maximum"));
    CHECK(!IsRecentItemsValue(L"Advanced\\HideFileExt"));
}


// ICON HANDLE TEST
// Checks that an icon reads as premultiplied pixels of the size asked for,
// with some opaque and none brighter than its alpha.
TEST(ReadIconHandle_ReadsPremultipliedPixels) {
    HICON icon = LoadIconW(nullptr, IDI_APPLICATION);
    CHECK(icon != nullptr);
    HDC dc = GetDC(nullptr);
    AppEntry out;
    CHECK(ReadIconHandle(icon, 24, dc, out));
    ReleaseDC(nullptr, dc);
    CHECK_EQ(out.w, 24);
    CHECK_EQ(out.bgra.size(), (size_t)24 * 24 * 4);
    bool opaque = false, premultiplied = true;
    for (size_t i = 0; i < out.bgra.size(); i += 4) {
        opaque |= out.bgra[i + 3] == 255;
        for (int c = 0; c < 3; c++) premultiplied &= out.bgra[i + c] <= out.bgra[i + 3];
    }
    CHECK(opaque);
    CHECK(premultiplied);
}


// ICON FILE TEST
// Checks that SaveJumpIcon writes a PNG once per distinct icon, beside
// layout.json, and names the same pixels the same file.
TEST(SaveJumpIcon_WritesOnePngPerIcon) {
    AppEntry icon;
    icon.w = icon.h = 2;
    icon.bgra = {0, 0, 128, 128, 0, 0, 0, 0, 255, 255, 255, 255, 0, 64, 0, 64};
    std::wstring uri = SaveJumpIcon(icon);
    CHECK(uri.starts_with(L"file:///"));
    CHECK_EQ(SaveJumpIcon(icon), uri);
    WIN32_FIND_DATAW fd;
    HANDLE find = FindFirstFileW((JumpIconDir() + L"\\*.png").c_str(), &fd);
    CHECK(find != INVALID_HANDLE_VALUE);
    std::string bytes;
    if (find != INVALID_HANDLE_VALUE) {
        CHECK(!FindNextFileW(find, &fd));
        FindClose(find);
        ReadWholeFile(JumpIconDir() + L"\\" + fd.cFileName, bytes);
    }
    CHECK(bytes.starts_with("\x89PNG"));
    icon.bgra[3] = 255;
    CHECK(SaveJumpIcon(icon) != uri);
}


// JUMP TILE ID TEST
// Checks that a Jump List tile's id is "jump:" and 16 hex digits, the same
// for the same entry of the same app, different otherwise, and appless.
TEST(JumpTileId_StableAndPrivate) {
    std::wstring id = JumpTileId(L"Co.App!App", L"c:\\users\\me\\report.docx");
    CHECK(id.starts_with(L"jump:"));
    CHECK_EQ(id.size(), (size_t)21);
    CHECK(id.find(L"report") == std::wstring::npos);
    CHECK_EQ(JumpTileId(L"Co.App!App", L"c:\\users\\me\\report.docx"), id);
    CHECK(JumpTileId(L"Other!App", L"c:\\users\\me\\report.docx") != id);
    CHECK(JumpTileId(L"ab", L"c") != JumpTileId(L"a", L"bc"));
    // FNV-1a of known text, so an update never changes a saved tile's id.
    CHECK_EQ(JumpTileId(L"", L""), std::wstring(L"jump:7fc2c909cde25163"));
    CHECK_EQ(JumpTileId(L"Co.App!App", L"New window"),
             std::wstring(L"jump:1fb31ed874444bf8"));
    CHECK(IsAppless(id));
    JumpEntry named{L"New window", false, L"", L""};
    CHECK_EQ(JumpEntryTileId(L"App", named), JumpTileId(L"App", L"New window"));
    JumpEntry keyed{L"Report.docx", true, L"", L"c:\\report.docx"};
    CHECK_EQ(JumpEntryTileId(L"App", keyed), JumpTileId(L"App", L"c:\\report.docx"));
}


// JUMP PICK TEST
// Checks Pin a recent file's and Pin a task's choices, split by the Tasks
// category in menu order without those already pinned, and that ids parse back.
TEST(JumpPickChoices_ListsUnpinnedAndParsesBack) {
    JumpData data;
    data.categories = {
        {L"Recent", kJumpRecent,
         {{L"A.txt", true, L"", L"c:\\a.txt"}, {L"B.txt", true, L"", L"c:\\b.txt"}}},
        {L"Tasks", kJumpTasks, {{L"New window", false, L"", L"New window|x||"}}},
        // A recent file kept as a link, as Office keeps them.
        {L"Frequent", kJumpFrequent, {{L"C.docx", false, L"", L"C.docx|y||"}}},
    };
    std::set<std::wstring> pinned{JumpTileId(L"App", L"c:\\b.txt")};
    using Choices = std::vector<std::pair<std::wstring, std::wstring>>;
    CHECK(JumpPickChoices(data, L"App", pinned, false) ==
          (Choices{{L"0/0", L"A.txt"}, {L"2/0", L"C.docx"}}));
    CHECK(JumpPickChoices(data, L"App", pinned, true) ==
          (Choices{{L"1/0", L"New window"}}));
    CHECK(JumpPickChoices(data, L"Other", pinned, false).size() == 3);
    pinned.insert(JumpTileId(L"App", L"New window|x||"));
    CHECK(JumpPickChoices(data, L"App", pinned, true).empty());
    size_t c = 9, e = 9;
    CHECK(ParseJumpPick(L"1/0", c, e));
    CHECK_EQ(c, (size_t)1);
    CHECK_EQ(e, (size_t)0);
    CHECK(ParseJumpPick(L"12/34", c, e));
    CHECK_EQ(c, (size_t)12);
    CHECK_EQ(e, (size_t)34);
    for (wchar_t const* bad : {L"", L"/", L"1/", L"/1", L"a/1", L"1/2/3", L"-1/2",
                               L"Co.App!App", L"99999999/9999"}) {
        CHECK(!ParseJumpPick(bad, c, e));
    }
}


// TARGET NAME TEST
// Checks that a link's target names its entry only when it is not the app
// itself: never an exe, an AUMID or an AppsFolder item (#116).
TEST(TargetNamesEntry_RefusesTheAppItself) {
    std::wstring phone = L"Microsoft.YourPhone_8wekyb3d8bbwe!App";
    CHECK(!TargetNamesEntry(L"c:\\apps\\discord\\discord.exe", L"Discord.exe", L""));
    CHECK(!TargetNamesEntry(L"c:\\apps\\discord\\discord.exe", L"Discord", L""));
    CHECK(!TargetNamesEntry(L"", phone, phone));
    CHECK(!TargetNamesEntry(L"", L"Co.Mail_8w!App", L"Other!App"));
    CHECK(!TargetNamesEntry(L"::{4234d49b-0245-4df3-b780-3893943456e1}\\" + Lower(phone),
                            L"Phone Link", phone));
    CHECK(!TargetNamesEntry(L"c:\\a\\co.app!app", L"Phone Link", L"Co.App!App"));
    CHECK(!TargetNamesEntry(L"c:\\report.docx", L"", L"Co.App!App"));
    CHECK(!TargetNamesEntry(L"c:\\report.docx", L"ms-resource:Pin", L"Co.App!App"));
    CHECK(TargetNamesEntry(L"c:\\users\\me\\report.docx", L"Report.docx", L"Co.App!App"));
    CHECK(TargetNamesEntry(L"c:\\users\\me\\notes", L"Notes", L""));
    CHECK(TargetNamesEntry(L"", L"Hello! World", L""));
}


// JUMP TARGET TEST
// Checks which saved task targets count as the app's own: its exe, or what
// is beside or below it, unless the exe is one of Windows' own.
TEST(JumpTargetInApp_AllowsOnlyTheAppsFolder) {
    std::wstring win = L"C:\\Windows";
    std::wstring co = L"C:\\Apps\\Co\\Co.exe";
    CHECK(JumpTargetInApp(L"c:\\apps\\co\\co.exe", co, win));
    CHECK(JumpTargetInApp(L"C:\\Apps\\Co\\app-2\\Co.exe", co, win));
    CHECK(JumpTargetInApp(L"C:\\Apps\\Co\\Update.exe", co, win));
    CHECK(!JumpTargetInApp(L"C:\\Apps\\Co\\..\\Other.exe", co, win));
    CHECK(!JumpTargetInApp(L"C:\\Apps\\Cobalt\\Co.exe", co, win));
    CHECK(!JumpTargetInApp(L"C:\\Windows\\System32\\cmd.exe", co, win));
    CHECK(!JumpTargetInApp(L"C:/Apps/Co/Co.exe", co, win));
    CHECK(!JumpTargetInApp(L"", co, win));
    CHECK(!JumpTargetInApp(L"C:\\Apps\\Co\\Co.exe", L"", win));
    CHECK(!JumpTargetInApp(L"C:\\Apps\\Co\\Co.exe", L"Co.exe", win));
    std::wstring notepad = L"C:\\Windows\\System32\\notepad.exe";
    CHECK(JumpTargetInApp(notepad, notepad, win));
    CHECK(!JumpTargetInApp(L"C:\\Windows\\System32\\cmd.exe", notepad, win));
    CHECK(!JumpTargetInApp(L"C:\\Windows\\cmd.exe", L"C:\\Windows\\notepad.exe", win));
}


// WHITE GLYPH TEST
// Checks that an all-white icon darkens to black with its alpha kept, and
// that one with any colored pixel, or none visible, is left alone.
TEST(DarkenWhiteGlyph_DarkensOnlyWhiteGlyphs) {
    AppEntry glyph;
    glyph.bgra = {128, 128, 128, 128, 0, 0, 0, 0, 255, 255, 255, 255};
    CHECK(DarkenWhiteGlyph(glyph));
    CHECK(glyph.bgra == (std::vector<uint8_t>{0, 0, 0, 128, 0, 0, 0, 0, 0, 0, 0, 255}));
    AppEntry color;
    color.bgra = {255, 255, 255, 255, 200, 40, 40, 255};
    auto before = color.bgra;
    CHECK(!DarkenWhiteGlyph(color));
    CHECK(color.bgra == before);
    AppEntry empty;
    empty.bgra = {0, 0, 0, 0};
    CHECK(!DarkenWhiteGlyph(empty));
}


// LINK NAME AND ICON PADDING TEST
// Checks that link names are told from file names, and that a small icon is
// centered in a transparent square while a large one is left alone.
TEST(IsLinkName_AndPadIcon) {
    CHECK(IsLinkName(L"ms-gamingoverlay:///"));
    CHECK(IsLinkName(L"ms-gamingoverlay://startuptips/?TitleId=1"));
    CHECK(!IsLinkName(L"Report.docx"));
    CHECK(!IsLinkName(L"See https://example.com"));
    AppEntry icon;
    icon.w = icon.h = 1;
    icon.bgra = {1, 2, 3, 4};
    PadIcon(icon, 3);
    CHECK(icon.w == 3 && icon.h == 3 && icon.bgra.size() == 36);
    CHECK(icon.bgra[16] == 1 && icon.bgra[19] == 4 && icon.bgra[0] == 0);
    PadIcon(icon, 2);
    CHECK(icon.w == 3);
}
