// =============================================================================
// TEXT TESTS
// =============================================================================
// Pins the mod's text parsers as they behave today; included by run.cpp.


// TRIM TEST
// Checks that Trim drops spaces, tabs and line breaks from both ends only.
TEST(Trim_DropsOuterWhitespace) {
    CHECK_EQ(Trim(L"  a b\t\r\n"), L"a b");
    CHECK_EQ(Trim(L" \t\r\n"), L"");
    CHECK_EQ(Trim(L""), L"");
    // A no-break space is not one of its spaces.
    CHECK_EQ(Trim(L"\u00A0a"), L"\u00A0a");
}
