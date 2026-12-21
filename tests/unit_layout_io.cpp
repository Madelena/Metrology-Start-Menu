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
