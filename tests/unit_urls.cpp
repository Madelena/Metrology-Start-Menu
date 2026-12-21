// =============================================================================
// URL AND PATH TESTS
// =============================================================================
// Pins the mod's URL, path and image source normalizers as they behave today,
// known defects included, each marked TODO with its issue; included by
// run.cpp.


// TEST FILE MAKER
// Makes an empty file at `path` under the run's temp folder, with its
// folders, and returns its full path.
static std::wstring MakeTestFile(std::wstring const& path) {
    std::filesystem::path full = std::filesystem::path(g_test.temp) / path;
    std::filesystem::create_directories(full.parent_path());
    WriteBytes(full.wstring(), "");
    return full.wstring();
}


// WEB URL TEST
// Checks that IsWebUrl takes http and https URLs with a host, in any case
// and with outer whitespace, and nothing else.
TEST(IsWebUrl_HttpAndHttpsWithHost) {
    CHECK(IsWebUrl(L"https://example.com/feed"));
    CHECK(IsWebUrl(L"http://example.com"));
    CHECK(IsWebUrl(L"  HTTPS://Example.com/Feed \r\n"));
    CHECK(IsWebUrl(L"hTtP://example.com:8080/x?q=1#f"));
    CHECK(IsWebUrl(L"https://user:pw@example.com/"));
    CHECK(IsWebUrl(L"https://[::1]:8080/"));
    CHECK(IsWebUrl(L"https://example.com/a b"));
    CHECK(!IsWebUrl(L""));
    CHECK(!IsWebUrl(L"   "));
    CHECK(!IsWebUrl(L"example.com/feed"));
    CHECK(!IsWebUrl(L"/posts/2"));
    CHECK(!IsWebUrl(L"https:example.com"));
    CHECK(!IsWebUrl(L"https:/example.com"));
    // No host: nothing, only credentials or only a port.
    CHECK(!IsWebUrl(L"https://"));
    CHECK(!IsWebUrl(L"http:///path"));
    CHECK(!IsWebUrl(L"https://?q=1"));
    CHECK(!IsWebUrl(L"https://user@"));
    CHECK(!IsWebUrl(L"https://user@/path"));
    CHECK(!IsWebUrl(L"https://:8080/"));
    CHECK(!IsWebUrl(L"file:///C:/feed.xml"));
    CHECK(!IsWebUrl(L"file://server/share/a.exe"));
    CHECK(!IsWebUrl(L"ftp://example.com/feed"));
    CHECK(!IsWebUrl(L"javascript:alert(1)"));
    CHECK(!IsWebUrl(L"javascript://example.com/%0Aalert(1)"));
    CHECK(!IsWebUrl(L"mailto:someone@example.com"));
    CHECK(!IsWebUrl(L"ms-settings:display"));
    CHECK(!IsWebUrl(L"C:\\Windows\\System32\\calc.exe"));
    CHECK(!IsWebUrl(L"\\\\server\\share\\a.exe"));
    CHECK(!IsWebUrl(L"xhttps://example.com"));
    // A scheme elsewhere in the text does not count.
    CHECK(!IsWebUrl(L"calc.exe https://example.com"));
    CHECK(!IsWebUrl(L"https://example.com/a\nb"));
    CHECK(!IsWebUrl(std::wstring(L"https://example.com/\0x", 22)));
}


// FEED URL TEST
// Checks that FeedUrl trims, takes https when no scheme is typed, and gives
// "" for a scheme other than http(s) or an address with no host.
TEST(FeedUrl_TrimsAndAddsHttps) {
    CHECK_EQ(FeedUrl(L"  example.com/feed \r\n"), L"https://example.com/feed");
    CHECK_EQ(FeedUrl(L"http://example.com/feed"), L"http://example.com/feed");
    CHECK_EQ(FeedUrl(L"HTTPS://Example.com/Feed"), L"HTTPS://Example.com/Feed");
    CHECK_EQ(FeedUrl(L""), L"");
    CHECK_EQ(FeedUrl(L" \t "), L"");
    CHECK_EQ(FeedUrl(L"file:///C:/feed.xml"), L"");
    CHECK_EQ(FeedUrl(L"ftp://example.com/feed"), L"");
    CHECK_EQ(FeedUrl(L"javascript://x%0Aalert(1)"), L"");
    CHECK_EQ(FeedUrl(L"https://"), L"");
    // Without "://" a scheme is taken for a host, which is still a web URL.
    CHECK_EQ(FeedUrl(L"mailto:a@example.com"), L"https://mailto:a@example.com");
    CHECK_EQ(FeedUrl(L"javascript:alert(1)"), L"https://javascript:alert(1)");
}


// FEED FETCH REFUSAL TEST
// Checks that FetchFeed gives an unparsed, empty feed for an address that is
// not a web URL, as an rss: tile saved by an older build may hold.
TEST(FetchFeed_RefusesOtherSchemes) {
    for (auto url : {L"file:///C:/Windows/win.ini", L"ftp://example.com/feed",
                     L"\\\\server.invalid\\share\\feed.xml", L"C:\\feed.xml", L""}) {
        Feed feed = FetchFeed(url);
        CHECK(!feed.parsed);
        CHECK(feed.items.empty());
        CHECK(feed.title.empty());
    }
}


// HTTP GET REFUSAL TEST
// Checks that HttpGet gives nothing, with a status of 0 and no final URL,
// for what is not an http(s) URL; nothing here reaches the network.
TEST(HttpGet_RefusesWhatIsNotHttp) {
    for (auto url : {L"", L"not a url", L"file:///C:/Windows/win.ini",
                     L"ftp://example.com/x", L"C:\\Windows\\win.ini"}) {
        DWORD status = 200;
        std::wstring at = L"unset";
        CHECK(HttpGet(url, &status, 1 << 20, &at).empty());
        CHECK_EQ(status, 0u);
        CHECK_EQ(at, L"");
    }
}


// CALENDAR URL TEST
// Checks that CalendarUrl makes an "ics:" key from https and webcal
// addresses only.
TEST(CalendarUrl_HttpsAndWebcalOnly) {
    CHECK_EQ(CalendarUrl(L"webcal://host/cal.ics"), L"ics:https://host/cal.ics");
    CHECK_EQ(CalendarUrl(L"WebCal://Host/Cal.ics"), L"ics:https://Host/Cal.ics");
    CHECK_EQ(CalendarUrl(L" host/cal.ics "), L"ics:https://host/cal.ics");
    CHECK_EQ(CalendarUrl(L"HTTPS://host/cal.ics"), L"ics:HTTPS://host/cal.ics");
    CHECK_EQ(CalendarUrl(L"http://host/cal.ics"), L"");
    CHECK_EQ(CalendarUrl(L"file:///C:/cal.ics"), L"");
    CHECK_EQ(CalendarUrl(L"webcal://"), L"");
    CHECK_EQ(CalendarUrl(L"https://"), L"");
    CHECK_EQ(CalendarUrl(L""), L"");
}


// CALENDAR HOST TEST
// Checks that CalendarHost and SiteHost keep only the host, without
// credentials, and SiteHost without "www." or a port.
TEST(CalendarHost_AndSiteHost) {
    CHECK_EQ(CalendarHost(L"ics:https://calendar.google.com/ical/secret/basic.ics"),
             L"calendar.google.com");
    CHECK_EQ(CalendarHost(L"https://user:pw@Host.com:8443/p?q#f"), L"Host.com:8443");
    CHECK_EQ(CalendarHost(L"host.com"), L"host.com");
    CHECK_EQ(SiteHost(L"https://WWW.Example.com:8080/x"), L"example.com");
    CHECK_EQ(SiteHost(L"https://user:pw@host.com/p"), L"host.com");
    CHECK_EQ(SiteHost(L"https://[::1]:8080/"), L"[::1]:8080");
    CHECK_EQ(SiteHost(L"https://"), L"");
    CHECK_EQ(FeedLogName(L"ics:https://host/secret.ics"), L"calendar at host");
    CHECK_EQ(FeedLogName(L"https://host/feed"), L"https://host/feed");
}


// WEBSITE URL TEST
// Checks that WebsiteUrl takes https, lowercases the scheme, adds a bare
// host's "/" and refuses other schemes and hostless addresses.
TEST(WebsiteUrl_NormalizesHttpOnly) {
    CHECK_EQ(WebsiteUrl(L"example.com"), L"https://example.com/");
    CHECK_EQ(WebsiteUrl(L" example.com:8080 "), L"https://example.com:8080/");
    CHECK_EQ(WebsiteUrl(L"HTTP://Example.com/Path?q"), L"http://Example.com/Path?q");
    CHECK_EQ(WebsiteUrl(L"https://example.com?x=1"), L"https://example.com?x=1");
    CHECK_EQ(WebsiteUrl(L"https://user@host"), L"https://user@host/");
    CHECK_EQ(WebsiteUrl(L"ftp://example.com"), L"");
    CHECK_EQ(WebsiteUrl(L"file:///C:/x.html"), L"");
    CHECK_EQ(WebsiteUrl(L"https://"), L"");
    CHECK_EQ(WebsiteUrl(L""), L"");
    // A space in the host is not refused.
    CHECK_EQ(WebsiteUrl(L"not a host"), L"https://not a host/");
}


// RESOLVE WEB URL TEST
// Checks that ResolveWebUrl joins a link to its page as a browser does and
// gives "" for anything that is not http(s).
TEST(ResolveWebUrl_JoinsAndFilters) {
    std::wstring page = L"https://a.com/dir/page.html";
    CHECK_EQ(ResolveWebUrl(page, L"icon.png"), L"https://a.com/dir/icon.png");
    CHECK_EQ(ResolveWebUrl(page, L"  /root.png\n"), L"https://a.com/root.png");
    CHECK_EQ(ResolveWebUrl(page, L"../up.png"), L"https://a.com/up.png");
    CHECK_EQ(ResolveWebUrl(page, L"//cdn.x/y.png"), L"https://cdn.x/y.png");
    CHECK_EQ(ResolveWebUrl(page, L"http://b.com/z?q=1&r=2"), L"http://b.com/z?q=1&r=2");
    CHECK_EQ(ResolveWebUrl(page, L"a b.png"), L"https://a.com/dir/a%20b.png");
    CHECK_EQ(ResolveWebUrl(page, L"?q=1"), L"https://a.com/dir/page.html?q=1");
    CHECK_EQ(ResolveWebUrl(page, L""), L"");
    CHECK_EQ(ResolveWebUrl(page, L"   "), L"");
    CHECK_EQ(ResolveWebUrl(page, L"data:image/png;base64,AAAA"), L"");
    CHECK_EQ(ResolveWebUrl(page, L"javascript:alert(1)"), L"");
    CHECK_EQ(ResolveWebUrl(page, L"file:///C:/x.png"), L"");
    CHECK_EQ(ResolveWebUrl(page, L"ftp://b.com/x.png"), L"");
    // TODO: #71 may refuse loopback and private hosts a fetched page names.
    CHECK_EQ(ResolveWebUrl(page, L"http://127.0.0.1:8080/icon.png"),
             L"http://127.0.0.1:8080/icon.png");
    CHECK_EQ(ResolveWebUrl(L"", L"https://b.com/x"), L"https://b.com/x");
    CHECK_EQ(ResolveWebUrl(L"", L"x.png"), L"");
}


// ICON URI TEST
// Checks that IconUri passes web and file URIs with a lowercase scheme, turns
// an absolute path into a file URI and gives "" for anything else.
TEST(IconUri_UrisAndPaths) {
    CHECK_EQ(IconUri(L" https://x.com/Y.png "), L"https://x.com/Y.png");
    CHECK_EQ(IconUri(L"HTTP://x.com/Y.png"), L"http://x.com/Y.png");
    CHECK_EQ(IconUri(L"FILE:///C:/a.png"), L"file:///C:/a.png");
    CHECK_EQ(IconUri(L"C:\\Icons\\a.png"), L"file:///C:/Icons/a.png");
    CHECK_EQ(IconUri(L" \"C:\\My Icons\\a b.png\" "), L"file:///C:/My%20Icons/a%20b.png");
    CHECK_EQ(IconUri(L"%TEMP%\\a.png"), FileUri(g_test.temp + L"\\a.png"));
    CHECK_EQ(IconUri(L"\\\\server\\share\\a.png"), L"file://server/share/a.png");
    CHECK_EQ(IconUri(L"icons\\a.png"), L"");
    CHECK_EQ(IconUri(L"a.png"), L"");
    CHECK_EQ(IconUri(L"ftp://x.com/a.png"), L"");
    CHECK_EQ(IconUri(L""), L"");
    CHECK_EQ(IconUri(L"\"\""), L"");
}


// ICON PATH TEST
// Checks that IconPath turns a file URI back into its path and leaves
// anything else as typed.
TEST(IconPath_FileUriToPath) {
    CHECK_EQ(IconPath(L"file:///C:/My%20Icons/a%20b.png"), L"C:\\My Icons\\a b.png");
    CHECK_EQ(IconPath(L"https://x.com/a.png"), L"https://x.com/a.png");
    CHECK_EQ(IconPath(L"C:\\a.png"), L"C:\\a.png");
    CHECK_EQ(IconPath(L""), L"");
}


// LOCAL PATH TEST
// Checks that LocalPath gives a full path without a trailing backslash for a
// typed path, quoted path or file URI, and "" for a relative one.
TEST(LocalPath_FullPathsOnly) {
    CHECK_EQ(LocalPath(L" C:\\Notes\\Daily\\ "), L"C:\\Notes\\Daily");
    CHECK_EQ(LocalPath(L"\"C:\\My Notes\""), L"C:\\My Notes");
    CHECK_EQ(LocalPath(L"C:/Notes/Daily"), L"C:\\Notes\\Daily");
    CHECK_EQ(LocalPath(L"C:\\Notes\\..\\Other\\.\\x.md"), L"C:\\Other\\x.md");
    CHECK_EQ(LocalPath(L"C:\\"), L"C:\\");
    CHECK_EQ(LocalPath(L"C:\\\\"), L"C:\\");
    CHECK_EQ(LocalPath(L"file:///C:/My%20Notes/a.md"), L"C:\\My Notes\\a.md");
    CHECK_EQ(LocalPath(L"%TEMP%\\notes"), g_test.temp + L"\\notes");
    CHECK_EQ(LocalPath(L"\\\\server\\share\\notes\\"), L"\\\\server\\share\\notes");
    CHECK_EQ(LocalPath(L"notes\\daily"), L"");
    CHECK_EQ(LocalPath(L"daily.md"), L"");
    CHECK_EQ(LocalPath(L"https://x.com/a.md"), L"");
    CHECK_EQ(LocalPath(L""), L"");
}


// PICTURE SOURCE TEST
// Checks that PictureSource keeps an http(s) URL that parses, in WinRT's
// canonical form, and reads anything else as a path.
TEST(PictureSource_UrlOrPath) {
    CHECK(IsWebPicture(L"HTTPS://x.com/a.jpg"));
    CHECK(!IsWebPicture(L"C:\\a.jpg"));
    CHECK_EQ(PictureSource(L" https://Example.com/a b.jpg "),
             L"https://example.com/a%20b.jpg");
    // WinRT parses a URL with no host or a space in it, so neither is refused.
    CHECK_EQ(PictureSource(L"http://"), L"http:///");
    CHECK_EQ(PictureSource(L"http://exa mple.com/"), L"http://exa%20mple.com/");
    CHECK_EQ(PictureSource(L"\"C:\\Pictures\\a.jpg\""), L"C:\\Pictures\\a.jpg");
    CHECK_EQ(PictureSource(L"a.jpg"), L"");
}


// LOADABLE IMAGE URI TEST
// Checks that IsLoadableImageUri takes web URLs and file URIs of local
// paths, as FileUri makes them, and a network path's only when told to.
TEST(IsLoadableImageUri_WebAndLocalFiles) {
    CHECK(IsLoadableImageUri(L"https://x.com/a.png"));
    CHECK(IsLoadableImageUri(L"HTTP://x.com/a.png"));
    CHECK(IsLoadableImageUri(L"file:///C:/Icons/a.png"));
    CHECK(IsLoadableImageUri(L"FILE:///C:/Icons/a.png"));
    CHECK(IsLoadableImageUri(L"file:///C:/My%20Icons/a%20b.png"));
    CHECK(IsLoadableImageUri(FileUri(L"C:\\My Icons\\a b.png")));
    CHECK(IsLoadableImageUri(FileUri(g_test.temp + L"\\images\\a.png")));
    for (auto refused : {L"", L"a.png", L"C:\\Icons\\a.png", L"httpx://x.com/a.png",
                         L"https://", L"ftp://x.com/a.png", L"data:image/png;base64,AA",
                         L"ms-appx:///Assets/a.png", L"filex:///C:/a.png",
                         L"file:", L"file:///", L"file:C:/a.png", L"file:/C:/a.png"}) {
        CHECK(!IsLoadableImageUri(refused));
        CHECK(!IsLoadableImageUri(refused, true) ||
              std::wstring_view(refused).starts_with(L"file:"));
    }
    // A host, or a path that spells one, is taken only from the user.
    for (auto remote : {L"file://server/share/a.png", L"file://localhost/C:/a.png",
                        L"file:////server/share/a.png",
                        L"file://///server/share/a.png",
                        L"file:///\\server\\share\\a.png",
                        L"file:///%5C%5Cserver/share/a.png",
                        L"file:///%2F%2Fserver/share/a.png",
                        L"file:\\\\server\\share\\a.png"}) {
        CHECK(!IsLoadableImageUri(remote));
        CHECK(IsLoadableImageUri(remote, true));
    }
    CHECK_EQ(FileUri(L"\\\\server\\share\\a.png"), L"file://server/share/a.png");
    CHECK(IsNetworkPath(L"\\\\server\\share"));
    CHECK(IsNetworkPath(L"//server/share"));
    CHECK(IsNetworkPath(L"\\\\?\\C:\\a.png"));
    CHECK(!IsNetworkPath(L"C:\\a.png"));
    CHECK(!IsNetworkPath(L"\\a.png"));
    CHECK(!IsNetworkPath(L""));
}


// RESOLVE IMAGE URI WEB AND FILE TEST
// Checks ResolveImageUri without a package: web sources pass through, and
// file URIs and bare drive paths resolve only when the file exists and is
// not on a network path.
TEST(ResolveImageUri_WebAndFileSources) {
    AssetContext ctx;
    std::wstring file = MakeTestFile(L"images\\a b.png");
    std::wstring uri = FileUri(file);
    CHECK_EQ(ResolveImageUri(L"", L"", L"", ctx), L"");
    CHECK_EQ(ResolveImageUri(L"", L"", L" \r\n", ctx), L"");
    CHECK_EQ(ResolveImageUri(L"", L"", L" https://x.com/a.png ", ctx),
             L"https://x.com/a.png");
    CHECK_EQ(ResolveImageUri(L"", L"", L"HTTP://x.com/a.png", ctx),
             L"HTTP://x.com/a.png");
    CHECK_EQ(ResolveImageUri(L"", L"", uri, ctx), uri);
    CHECK_EQ(ResolveImageUri(L"", L"", file, ctx), uri);
    CHECK_EQ(ResolveImageUri(L"", L"", uri + L".missing", ctx), L"");
    CHECK_EQ(ResolveImageUri(L"", L"", file + L".missing", ctx), L"");
    // A folder is not an image.
    CHECK_EQ(ResolveImageUri(L"", L"", g_test.temp + L"\\images", ctx), L"");
    // Every file URI comes back in FileUri's form.
    CHECK_EQ(ResolveImageUri(L"", L"", L"FILE:///" + file, ctx), uri);
    // A network path is refused unprobed, however it is spelled.
    for (auto remote : {L"file://server.invalid/share/x.png",
                        L"file:////server.invalid/share/x.png",
                        L"file://///server.invalid/share/x.png",
                        L"file:\\\\server.invalid\\share\\x.png",
                        L"FILE://server.invalid/share/x.png",
                        L"file://server.invalid@/share/x.png"}) {
        CHECK_EQ(ResolveImageUri(L"", L"", remote, ctx), L"");
        CHECK_EQ(ResolveImageUri(L"", L"file://server.invalid/share", L"x.png", ctx),
                 L"");
    }
    CHECK_EQ(ResolveImageUri(L"", L"https://cdn.x.com/img", L"a.png", ctx),
             L"https://cdn.x.com/img/a.png");
    CHECK_EQ(ResolveImageUri(L"", L"https://cdn.x.com/img/", L"a.png", ctx),
             L"https://cdn.x.com/img/a.png");
    // Without an app id, a package-relative source resolves to nothing.
    CHECK_EQ(ResolveImageUri(L"", L"", L"Assets/a.png", ctx), L"");
    CHECK_EQ(ResolveImageUri(L"MSEdge", L"", L"ms-appx:///Assets/a.png", ctx), L"");
    CHECK_EQ(ResolveImageUri(L"Fam_x!App", L"", L"ms-resource:Logo", ctx), L"");
}


// RESOLVE IMAGE URI PACKAGE TEST
// Checks ResolveImageUri's ms-appx sources against a made-up package folder,
// seeded into g_packageDirs: exact files, qualified variants picked by scale,
// and paths it refuses.
TEST(ResolveImageUri_PackageSources) {
    std::wstring const family = L"Test.Package_abcdefghjkmnp";
    std::wstring const aumid = family + L"!App";
    std::wstring logo = MakeTestFile(L"pkg\\Assets\\Logo.png");
    std::wstring spaced = MakeTestFile(L"pkg\\Assets\\My Logo.png");
    std::wstring tile100 = MakeTestFile(L"pkg\\Assets\\Tile.scale-100.png");
    std::wstring tile200 = MakeTestFile(L"pkg\\Assets\\Tile.scale-200.png");
    std::wstring wide = MakeTestFile(L"pkg\\Assets\\scale-200\\Wide.png");
    g_packageDirs[family] = {GetTickCount64(), {g_test.temp + L"\\pkg"}};
    g_appxImages.clear();

    AssetContext ctx;
    CHECK_EQ(ResolveImageUri(aumid, L"", L"Assets/Logo.png", ctx), FileUri(logo));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets\\Logo.png", ctx),
             FileUri(logo));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"MS-APPX://Some.Package/Assets/Logo.png?x#y",
                             ctx),
             FileUri(logo));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/My%20Logo.png", ctx),
             FileUri(spaced));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/Tile.png", ctx),
             FileUri(tile100));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/Wide.png", ctx),
             FileUri(wide));
    ctx.scale = 200;
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/Tile.png", ctx),
             FileUri(tile200));
    // Halfway between two scales, the larger wins.
    ctx.scale = 150;
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/Tile.png", ctx),
             FileUri(tile200));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/../../secret.png", ctx),
             L"");
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///", ctx), L"");

    // A miss is cached, so a file that appears later is not found.
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/Late.png", ctx), L"");
    MakeTestFile(L"pkg\\Assets\\Late.png");
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appx:///Assets/Late.png", ctx), L"");
    g_packageDirs.clear();
    g_appxImages.clear();
}


// RESOLVE IMAGE URI APP DATA TEST
// Checks ResolveImageUri's ms-appdata sources against a made-up package data
// folder under the run's %LOCALAPPDATA%.
TEST(ResolveImageUri_AppDataSources) {
    std::wstring const aumid = L"Test.Data_abcdefghjkmnp!App";
    std::wstring const data = L"Packages\\Test.Data_abcdefghjkmnp\\";
    std::wstring local = MakeTestFile(data + L"LocalState\\img\\a.png");
    std::wstring roaming = MakeTestFile(data + L"RoamingState\\b.png");
    std::wstring temp = MakeTestFile(data + L"TempState\\c.png");
    AssetContext ctx;
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appdata:///local/img/a.png", ctx),
             FileUri(local));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appdata:///Roaming/b.png", ctx),
             FileUri(roaming));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appdata:///temp/c.png", ctx),
             FileUri(temp));
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appdata:///local/missing.png", ctx), L"");
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appdata:///other/a.png", ctx), L"");
    CHECK_EQ(ResolveImageUri(aumid, L"", L"ms-appdata:///local", ctx), L"");
}


// QUALIFIER SCORE TEST
// Checks QualifierScore's ranking of MRT qualifiers against the display.
TEST(QualifierScore_RanksQualifiers) {
    AssetContext ctx;
    CHECK_EQ(QualifierScore(L"", ctx), 1000);
    CHECK_EQ(QualifierScore(L"scale-100", ctx), 1000);
    CHECK_EQ(QualifierScore(L"scale-200", ctx), 900);
    CHECK_EQ(QualifierScore(L"theme-dark", ctx), 1020);
    CHECK_EQ(QualifierScore(L"theme-light", ctx), 700);
    CHECK_EQ(QualifierScore(L"contrast-black", ctx), -1);
    CHECK_EQ(QualifierScore(L"targetsize-48_altform-unplated", ctx), 848);
    CHECK_EQ(QualifierScore(L"bogus", ctx), -1);
    CHECK_EQ(QualifierScore(L"mystery-1", ctx), -1);
}
