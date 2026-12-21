// =============================================================================
// MEMORY AND DISK BOUND TESTS
// =============================================================================
// Pins the caps that keep the mod's caches, decodes, log and site icon folder
// bounded over a session; included by run.cpp.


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
// Checks that Log writes its line to the run's temp folder, so the rotation
// above and the real log never meet.
TEST(Log_WritesToTheRedirectedTemp) {
    Log(L"[test] a line for %s", L"unit_memory");
    auto log = ReadBytes(g_test.temp + L"\\metrology-start-menu.log");
    CHECK(log && log->find("[test] a line for unit_memory\n") !=
                     std::string::npos);
}
