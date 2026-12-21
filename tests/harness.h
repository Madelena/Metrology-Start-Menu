// =============================================================================
// TEST HARNESS
// =============================================================================
// The test registry, checks and golden file comparer for run.cpp's test files.

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// One registered test.
struct TestCase {
    char const* name;
    void (*run)();
};

// What the run was asked for and how it is going.
struct TestRun {
    std::wstring fixtures;  // tests/fixtures, from --fixtures
    std::wstring temp;      // the run's own folder, standing in for %TEMP%
    bool update = false;    // --update: goldens are rewritten, not compared
    int checks = 0;
    int failures = 0;
    int updated = 0;
};
inline TestRun g_test;


// TEST LISTER
// Lists the registered tests, in the order their files are included.
inline std::vector<TestCase>& Tests() {
    static std::vector<TestCase> tests;
    return tests;
}


// Registers a test before main runs.
struct TestAdder {
    TestAdder(char const* name, void (*run)()) { Tests().push_back({name, run}); }
};

// Defines and registers a test: TEST(Name) { ... }.
#define TEST(name)                                \
    static void name();                           \
    static TestAdder g_add_##name{#name, name};   \
    static void name()


// VALUE SHOWER
// Shows a compared value as UTF-8 for a failure message, strings in quotes.
template <typename T>
std::string Show(T const& v) {
    if constexpr (std::is_convertible_v<T const&, std::wstring_view>) {
        return "\"" + winrt::to_string(std::wstring_view(v)) + "\"";
    } else if constexpr (std::is_convertible_v<T const&, std::string_view>) {
        return "\"" + std::string(std::string_view(v)) + "\"";
    } else if constexpr (std::is_same_v<T, bool>) {
        return v ? "true" : "false";
    } else {
        return std::to_string(v);
    }
}


// FAILURE REPORTER
// Reports a failed check at its file and line, and counts it.
inline void Fail(char const* file, int line, std::string const& what) {
    g_test.failures++;
    printf("  FAIL %s:%d\n    %s\n", file, line, what.c_str());
}


// EQUALITY CHECKER
// Checks that `actual` equals `expected`, reporting both when they differ.
template <typename A, typename E>
void CheckEq(A const& actual, E const& expected, char const* expr,
             char const* file, int line) {
    g_test.checks++;
    if (!(actual == expected)) {
        Fail(file, line, std::string(expr) + "\n    actual:   " + Show(actual) +
                             "\n    expected: " + Show(expected));
    }
}

// Checks a condition, or that two values are equal, and keeps going on failure.
#define CHECK(cond)                                           \
    do {                                                      \
        g_test.checks++;                                      \
        if (!(cond)) Fail(__FILE__, __LINE__, #cond);         \
    } while (0)
#define CHECK_EQ(actual, expected) \
    CheckEq((actual), (expected), #actual, __FILE__, __LINE__)


// FILE READER
// Reads a whole file's bytes; nullopt when it cannot be opened.
inline std::optional<std::string> ReadBytes(std::wstring const& path) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return std::nullopt;
    std::string data;
    char buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;) data.append(buf, n);
    fclose(f);
    return data;
}


// FILE WRITER
// Writes `data` as a whole file's bytes; false when it cannot.
inline bool WriteBytes(std::wstring const& path, std::string const& data) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    return fclose(f) == 0 && ok;
}


// FIXTURE READER
// Reads fixture `name` from tests/fixtures as UTF-8, failing the test and
// returning "" when it is missing.
inline std::string ReadFixture(std::wstring const& name) {
    auto data = ReadBytes(g_test.fixtures + L"\\" + name);
    g_test.checks++;
    if (!data) Fail(__FILE__, __LINE__, "no fixture " + winrt::to_string(name));
    return data.value_or("");
}


// DIFF PRINTER
// Prints where `actual` departs from `expected`: each differing line with its
// number, cut to the 60 characters around the first difference in it.
inline void PrintDiff(std::string const& expected, std::string const& actual) {
    // Splits text into lines, the last one with or without its line break.
    auto split = [](std::string const& s) {
        std::vector<std::string> lines;
        for (size_t at = 0; at < s.size();) {
            size_t end = std::min(s.find('\n', at), s.size());
            lines.push_back(s.substr(at, end - at));
            at = end + 1;
        }
        return lines;
    };
    auto want = split(expected), got = split(actual);
    int shown = 0;
    for (size_t i = 0; i < std::max(want.size(), got.size()) && shown < 20; i++) {
        std::string const none = "<no line>";
        std::string const& w = i < want.size() ? want[i] : none;
        std::string const& g = i < got.size() ? got[i] : none;
        if (w == g) continue;
        size_t at = 0;
        while (at < w.size() && at < g.size() && w[at] == g[at]) at++;
        size_t from = at > 20 ? at - 20 : 0;
        printf("    line %zu, column %zu:\n      - %s\n      + %s\n", i + 1, at + 1,
               w.substr(from, 60).c_str(), g.substr(from, 60).c_str());
        shown++;
    }
}


// GOLDEN COMPARER
// Compares `actual` with golden file `name` in tests/fixtures, printing a diff
// when they differ; with --update it rewrites the file instead.
inline void CheckGolden(std::wstring const& name, std::string const& actual) {
    std::wstring path = g_test.fixtures + L"\\" + name;
    auto expected = ReadBytes(path);
    g_test.checks++;
    if (expected && *expected == actual) return;
    std::string shown = winrt::to_string(name);
    if (g_test.update) {
        if (WriteBytes(path, actual)) {
            g_test.updated++;
            printf("  updated %s\n", shown.c_str());
        } else {
            Fail(__FILE__, __LINE__, "cannot write " + shown);
        }
        return;
    }
    Fail(__FILE__, __LINE__,
         shown + (expected ? " differs from the golden (- golden, + actual)"
                           : " has no golden; run test.ps1 -Update"));
    if (expected) PrintDiff(*expected, actual);
}
