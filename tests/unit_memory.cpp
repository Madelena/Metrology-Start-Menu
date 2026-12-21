// =============================================================================
// MEMORY AND DISK BOUND TESTS
// =============================================================================
// Pins the caps that keep the mod's caches, decodes, log and site icon folder
// bounded over a session; included by run.cpp.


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
