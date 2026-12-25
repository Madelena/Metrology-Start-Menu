// =============================================================================
// MEMORY AND DISK BOUND TESTS
// =============================================================================
// Pins the caps that keep the mod's caches, decodes, log and site icon folder
// bounded over a session; included by run.cpp.


// LITTLE ENDIAN APPENDER
// Appends `value` to `out` as `bytes` little-endian bytes.
static void PutLe(std::string& out, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; i++) out += (char)(value >> (8 * i));
}


// BITMAP HEADER APPENDER
// Appends a 40-byte BITMAPINFOHEADER to `out` for an image `w` by `h` at
// `bpp` bits, compressed as `compression` says, with `colors` palette entries.
static void PutBitmapHeader(std::string& out, uint32_t w, uint32_t h, int bpp,
                            uint32_t compression, uint32_t colors) {
    PutLe(out, 40, 4);
    PutLe(out, w, 4);
    PutLe(out, h, 4);
    PutLe(out, 1, 2);
    PutLe(out, bpp, 2);
    PutLe(out, compression, 4);
    for (int i = 0; i < 3; i++) PutLe(out, 0, 4);
    PutLe(out, colors, 4);
    PutLe(out, 0, 4);
}


// RLE BITMAP MAKER
// Makes a one-color 8-bit run-length .bmp `w` by `h`, whose bytes grow with
// its rows alone, so a huge picture stays a small file.
static std::string MakeRleBmp(uint32_t w, uint32_t h) {
    std::string data;
    for (uint32_t row = 0; row < h; row++) {
        for (uint32_t left = w; left > 0;) {
            uint32_t run = std::min(left, 255u);
            data += (char)run;
            data += '\1';
            left -= run;
        }
        // End of line, and after the last row end of bitmap.
        data += '\0';
        data += row + 1 == h ? '\1' : '\0';
    }
    std::string bmp = "BM";
    uint32_t offset = 14 + 40 + 2 * 4;
    PutLe(bmp, offset + (uint32_t)data.size(), 4);
    PutLe(bmp, 0, 4);
    PutLe(bmp, offset, 4);
    // 1 is BI_RLE8.
    PutBitmapHeader(bmp, w, h, 8, 1, 2);
    PutLe(bmp, 0x00000000, 4);
    PutLe(bmp, 0x00FFFFFF, 4);
    return bmp + data;
}


// ICO MAKER
// Makes an .ico with one opaque 32-bit frame per entry of `sides`, each that
// many pixels square.
static std::string MakeIco(std::vector<uint32_t> const& sides) {
    std::string dir, images;
    PutLe(dir, 0, 2);
    PutLe(dir, 1, 2);
    PutLe(dir, (uint32_t)sides.size(), 2);
    uint32_t offset = 6 + 16 * (uint32_t)sides.size();
    for (uint32_t side : sides) {
        std::string image;
        // An icon's height counts its color rows and its mask rows.
        PutBitmapHeader(image, side, side * 2, 32, 0, 0);
        image.append((size_t)side * side * 4, '\xFF');
        // The mask, a bit per pixel in rows padded to 4 bytes.
        image.append((size_t)side * ((side + 31) / 32 * 4), '\0');
        PutLe(dir, side, 1);
        PutLe(dir, side, 1);
        PutLe(dir, 0, 2);
        PutLe(dir, 1, 2);
        PutLe(dir, 32, 2);
        PutLe(dir, (uint32_t)image.size(), 4);
        PutLe(dir, offset, 4);
        offset += (uint32_t)image.size();
        images += image;
    }
    return dir + images;
}


// ICON DECODE RUNNER
// Runs DecodeIconBytes on `bytes` at 256px, giving the decoded width, or 0
// when it refuses or throws, as its callers catch.
static int DecodedWidth(std::string const& bytes) {
    AppEntry icon;
    try {
        return DecodeIconBytes(bytes, 256, icon) ? icon.w : 0;
    } catch (...) {
        return 0;
    }
}


// OLD FILE MAKER
// Makes a file named `name` in `dir`, made and written `ageMs` ago.
static void MakeAgedFile(std::wstring const& dir, std::wstring const& name,
                         ULONGLONG ageMs) {
    std::wstring path = dir + L"\\" + name;
    WriteBytes(path, "icon");
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    ULONGLONG ticks = (((ULONGLONG)now.dwHighDateTime << 32) |
                       now.dwLowDateTime) - ageMs * 10000;
    FILETIME then{(DWORD)ticks, (DWORD)(ticks >> 32)};
    HANDLE h = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    SetFileTime(h, &then, nullptr, &then);
    CloseHandle(h);
}


// FILE PRESENCE CHECKER
// Checks whether a file or folder is at `path`.
static bool Exists(std::wstring const& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}


// GLASS URI PRUNE TEST
// Checks that PruneGlassUris leaves a cache within kGlassUriKeep alone,
// prunes a larger one to the keys used since the last prune, and forgets
// only the retry times that have passed.
TEST(PruneGlassUris_KeepsUsedOnceOverCap) {
    g_glassUris.clear();
    g_glassUrisUsed.clear();
    g_glassUriRetry.clear();
    // Null stands for a failed decode, and needs no XAML thread.
    auto fill = [](size_t count) {
        for (size_t i = 0; i < count; i++) {
            g_glassUris.insert_or_assign(L"k" + std::to_wstring(i), nullptr);
        }
    };
    fill(kGlassUriKeep);
    PruneGlassUris();
    CHECK_EQ(g_glassUris.size(), kGlassUriKeep);

    fill(kGlassUriKeep + 40);
    g_glassUrisUsed = {L"k0", L"k1", L"k100", L"never decoded"};
    g_glassUriRetry[L"past"] = 1;
    g_glassUriRetry[L"future"] = GetTickCount64() + 60000;
    PruneGlassUris();
    CHECK_EQ(g_glassUris.size(), (size_t)3);
    CHECK(g_glassUris.contains(L"k0"));
    CHECK(g_glassUris.contains(L"k100"));
    CHECK(!g_glassUris.contains(L"k2"));
    CHECK(g_glassUrisUsed.empty());
    CHECK(!g_glassUriRetry.contains(L"past"));
    CHECK(g_glassUriRetry.contains(L"future"));

    // Nothing used since: a small cache still stays whole.
    PruneGlassUris();
    CHECK_EQ(g_glassUris.size(), (size_t)3);
    g_glassUris.clear();
    g_glassUriRetry.clear();
}


// LOG ROTATION TEST
// Checks that RotateLog moves a log over its cap to .old, replacing the last
// one, leaves a smaller log alone, and gives way without failing to a
// writer holding the file open.
TEST(RotateLog_RotatesOverCapAndYieldsToWriters) {
    std::wstring path = g_test.temp + L"\\rotate.log";
    std::wstring old = path + L".old";
    CHECK(!RotateLog(path, 10));
    WriteBytes(path, "short");
    CHECK(!RotateLog(path, 10));
    CHECK(Exists(path));
    CHECK(!Exists(old));

    WriteBytes(path, "first log over the cap");
    CHECK(RotateLog(path, 10));
    CHECK(!Exists(path));
    CHECK_EQ(ReadBytes(old).value_or(""), "first log over the cap");

    WriteBytes(path, "second log over the cap");
    // As Log opens it: another writer is locked out, and so is a rename.
    HANDLE writer = CreateFileW(path.c_str(), FILE_APPEND_DATA,
                                FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0,
                                nullptr);
    CHECK(writer != INVALID_HANDLE_VALUE);
    CHECK(!RotateLog(path, 10));
    CHECK(Exists(path));
    CHECK_EQ(ReadBytes(old).value_or(""), "first log over the cap");
    CloseHandle(writer);
    CHECK(RotateLog(path, 10));
    CHECK_EQ(ReadBytes(old).value_or(""), "second log over the cap");
}


// LOG PATH TEST
// Checks that LogFilePath names each process's file in a folder for this user
// in the mod's storage, here the run's own folder, SearchHost's in a folder
// of its own that Start's call makes.
TEST(LogFilePath_IsPerUserAndProcess) {
    std::wstring dir = g_test.temp + L"\\" + ReadUserSid();
    CHECK(LogFilePath(false) == dir + L"\\start.log");
    CHECK(LogFilePath(true) == dir + L"\\search\\search.log");
    CHECK(std::filesystem::is_directory(dir));
    CHECK(std::filesystem::is_directory(dir + L"\\search"));
}


// LOG SWITCH TEST
// Checks that Log writes its line only while the Write a log file setting
// is on.
TEST(Log_WritesOnlyWhenTheSettingIsOn) {
    auto path = g_logPath;
    g_logPath = g_test.temp + L"\\switch.log";
    g_testIntSettings[L"troubleshooting.logFile"] = 0;
    ReadLogSetting();
    Log(L"[test] a line while %s", L"off");
    CHECK(!Exists(g_logPath));
    g_testIntSettings[L"troubleshooting.logFile"] = 1;
    ReadLogSetting();
    Log(L"[test] a line while %s", L"on");
    auto log = ReadBytes(g_logPath);
    CHECK(log && *log == "[test] a line while on\n");
    g_testIntSettings.erase(L"troubleshooting.logFile");
    ReadLogSetting();
    g_logPath = path;
}


// FACE DECODE WIDTH TEST
// Checks that FaceDecodeWidth gives a whole picture the face's width and a
// filling one kFillAspect times the face's height where that is more.
TEST(FaceDecodeWidth_CoversTheFace) {
    auto grid = g_grid;
    g_grid.cell = 52;
    g_grid.gap = 4;
    // Small 48, Medium 100, Wide 204x100, Large 204.
    CHECK_EQ(FaceDecodeWidth(1, false), 100);
    CHECK_EQ(FaceDecodeWidth(2, false), 204);
    CHECK_EQ(FaceDecodeWidth(0, true), 120);
    CHECK_EQ(FaceDecodeWidth(1, true), 250);
    CHECK_EQ(FaceDecodeWidth(2, true), 250);
    CHECK_EQ(FaceDecodeWidth(3, true), 510);
    g_grid = grid;
}


// ICON SIZE TEST
// Checks that IconSizeOk takes real pictures up to an 8K screenshot and
// refuses empty and absurd ones, without overflowing on the largest.
TEST(IconSizeOk_RefusesEmptyAndHuge) {
    CHECK(IconSizeOk(1, 1));
    CHECK(IconSizeOk(256, 256));
    CHECK(IconSizeOk(7680, 4320));
    CHECK(IconSizeOk(6000, 6000));
    CHECK(!IconSizeOk(0, 16));
    CHECK(!IconSizeOk(16, 0));
    CHECK(!IconSizeOk(6001, 6000));
    CHECK(!IconSizeOk(30000, 30000));
    CHECK(!IconSizeOk(0xFFFFFFFF, 0xFFFFFFFF));
}


// ICON DECODE CAP TEST
// Checks that DecodeIconBytes decodes a small run-length .bmp and refuses
// one of the same kind that declares more pixels than kIconMaxPixels.
TEST(DecodeIconBytes_RefusesHugePictures) {
    CHECK_EQ(DecodedWidth(MakeRleBmp(100, 100)), 100);
    // 49 million pixels in under half a megabyte.
    std::string huge = MakeRleBmp(7000, 7000);
    CHECK(huge.size() < 512 * 1024);
    CHECK_EQ(DecodedWidth(huge), 0);
    CHECK_EQ(DecodedWidth(""), 0);
}


// ICO FRAME CAP TEST
// Checks that DecodeIconBytes takes an .ico's largest frame, and still
// decodes one with more frames than the kIcoMaxFrames it looks through.
TEST(DecodeIconBytes_BoundsIcoFrames) {
    CHECK_EQ(DecodedWidth(MakeIco({16, 48, 32})), 48);
    std::vector<uint32_t> sides(kIcoMaxFrames + 6, 16);
    sides[5] = 24;
    sides[kIcoMaxFrames + 4] = 48;
    // Windows' decoder orders the frames itself, so either may be in reach.
    int width = DecodedWidth(MakeIco(sides));
    CHECK(width == 24 || width == 48);
}


// ICON COVER DECODE TEST
// Checks that DecodeIconBytes with `cover` scales a picture's shorter side,
// not its longer, to the side asked, within kCoverMaxAspect, never larger.
TEST(DecodeIconBytes_CoversByShorterSide) {
    AppEntry fit, cover, wide, small;
    CHECK(DecodeIconBytes(MakeRleBmp(400, 200), 100, fit));
    CHECK_EQ(fit.w, 100);
    CHECK_EQ(fit.h, 50);
    CHECK(DecodeIconBytes(MakeRleBmp(400, 200), 100, cover, true));
    CHECK_EQ(cover.w, 200);
    CHECK_EQ(cover.h, 100);
    // Example: 1000x100 at 50 would be 500x50, but caps at 4 x 50 = 200 long.
    CHECK(DecodeIconBytes(MakeRleBmp(1000, 100), 50, wide, true));
    CHECK_EQ(wide.w, 200);
    CHECK_EQ(wide.h, 20);
    CHECK(DecodeIconBytes(MakeRleBmp(40, 20), 100, small, true));
    CHECK_EQ(small.w, 40);
}


// SITE NAME CAP TEST
// Checks that CapSiteName keeps an ordinary name, drops control characters
// and bidi marks, joins lines and spaces, and cuts at kSiteNameMax without
// splitting a surrogate pair.
TEST(CapSiteName_CapsAndCleans) {
    CHECK_EQ(CapSiteName(L"The Verge"), L"The Verge");
    CHECK_EQ(CapSiteName(L""), L"");
    CHECK_EQ(CapSiteName(L"  A \r\n\t B\x00A0\x2028 C  "), L"A B C");
    CHECK_EQ(CapSiteName(std::wstring(L"a\0b\x0007" L"c\x007F\x0090" L"d", 8)),
             L"abcd");
    // A right-to-left override would show "gpj.exe" as "exe.jpg".
    CHECK_EQ(CapSiteName(L"safe\x202E" L"gpj.exe\x202C\x200F\x2066\x2069"
                         L"\x061C\xFEFF"),
             L"safegpj.exe");
    CHECK_EQ(CapSiteName(L"\x202E \x0001\x2069"), L"");
    // Letters of any script and an emoji's joiner stay.
    CHECK_EQ(CapSiteName(L"\x65E5\x672C \x05E9\x05DC\x05D5\x05DD "
                         L"\xD83D\xDC69\x200D\xD83D\xDCBB"),
             L"\x65E5\x672C \x05E9\x05DC\x05D5\x05DD "
             L"\xD83D\xDC69\x200D\xD83D\xDCBB");

    CHECK_EQ(CapSiteName(std::wstring(2000000, L'x')).size(), kSiteNameMax);
    CHECK_EQ(CapSiteName(std::wstring(kSiteNameMax, L'x')).size(),
             kSiteNameMax);
    // The cap falls inside the pair, which goes whole.
    std::wstring pair = std::wstring(kSiteNameMax - 1, L'x') + L"\xD83D\xDE00";
    CHECK_EQ(CapSiteName(pair), std::wstring(kSiteNameMax - 1, L'x'));
    // The cap falls on a space, which is not left trailing.
    std::wstring spaced = std::wstring(kSiteNameMax - 1, L'x') + L" tail";
    CHECK_EQ(CapSiteName(spaced), std::wstring(kSiteNameMax - 1, L'x'));
}


// SITE ICON NAME TEST
// Checks that SiteIconName takes the file name from a file URI or a path,
// lowercased, and gives "" for no icon.
TEST(SiteIconName_TakesTheFileName) {
    CHECK_EQ(SiteIconName(L"file:///C:/Users/a/AppData/Local/"
                          L"MetrologyStartMenu/sites/0123ABCDEF.png"),
             L"0123abcdef.png");
    CHECK_EQ(SiteIconName(L"C:\\icons\\Mine.ICO"), L"mine.ico");
    CHECK_EQ(SiteIconName(L"https://example.com/favicon.ico"), L"favicon.ico");
    CHECK_EQ(SiteIconName(L"plain.png"), L"plain.png");
    CHECK_EQ(SiteIconName(L""), L"");
}


// SITE FILE PRUNE TEST
// Checks that PruneSiteFiles deletes only old files that `keep` lacks:
// never a kept one, a fresh one or a folder, and nothing in a missing folder.
TEST(PruneSiteFiles_DeletesOnlyOldUnusedFiles) {
    std::wstring dir = g_test.temp + L"\\sites-prune";
    std::set<std::wstring> keep{L"kept.png", L""};
    CHECK_EQ(PruneSiteFiles(dir, keep, 600000), 0);

    std::filesystem::create_directories(dir + L"\\folder");
    constexpr ULONGLONG kHour = 3600000;
    MakeAgedFile(dir, L"Kept.png", kHour);
    MakeAgedFile(dir, L"orphan.png", kHour);
    MakeAgedFile(dir, L"orphan.jpg", kHour);
    MakeAgedFile(dir, L"fresh.png", 60000);
    MakeAgedFile(dir + L"\\folder", L"inside.png", kHour);
    CHECK_EQ(PruneSiteFiles(dir, keep, 600000), 2);
    CHECK(Exists(dir + L"\\Kept.png"));
    CHECK(!Exists(dir + L"\\orphan.png"));
    CHECK(!Exists(dir + L"\\orphan.jpg"));
    CHECK(Exists(dir + L"\\fresh.png"));
    CHECK(Exists(dir + L"\\folder\\inside.png"));
    CHECK_EQ(PruneSiteFiles(dir, keep, 600000), 0);

    // A file locked by a reader is left, not waited for.
    MakeAgedFile(dir, L"locked.png", kHour);
    HANDLE reader = CreateFileW((dir + L"\\locked.png").c_str(), GENERIC_READ,
                                FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0,
                                nullptr);
    CHECK_EQ(PruneSiteFiles(dir, keep, 600000), 0);
    CHECK(Exists(dir + L"\\locked.png"));
    CloseHandle(reader);
}


// START WINDOW CACHE TEST
// Checks that FindStartWindow finds this process's CoreWindow, finds it
// again from its cache, and finds a new one once the first is destroyed.
TEST(FindStartWindow_FollowsARecreatedWindow) {
    WNDCLASSW cls{};
    cls.lpfnWndProc = DefWindowProcW;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = kCoreWindowClass;
    CHECK(RegisterClassW(&cls) != 0);
    // Never shown: a top-level window is found whether visible or not.
    auto make = [&] {
        return CreateWindowExW(0, cls.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0,
                               nullptr, nullptr, cls.hInstance, nullptr);
    };
    CHECK(FindStartWindow() == nullptr);
    HWND first = make();
    CHECK(first != nullptr);
    CHECK(FindStartWindow() == first);
    // A second one does not take over while the first lives.
    HWND second = make();
    CHECK(FindStartWindow() == first);
    DestroyWindow(first);
    CHECK(FindStartWindow() == second);
    DestroyWindow(second);
    CHECK(FindStartWindow() == nullptr);
    UnregisterClassW(cls.lpszClassName, cls.hInstance);
}
