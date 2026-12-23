// =============================================================================
// TEST RUNNER
// =============================================================================
// The whole mod as a console exe, its Windhawk API stubbed, running the tests
// in the files included below; built and run by scripts/test.ps1.

#include <filesystem>
#include <map>
#include <string>
#include <variant>



// =============================================================================
// WINDHAWK STUBS
// =============================================================================
// The engine functions windhawk_api.h's wrappers call, in place of
// windhawk.lib: logging is off, the mod's storage is the run's folder and a
// setting reads as missing unless a test set it in g_testStringSettings or
// g_testIntSettings.

// String and integer settings a test has set, by name.
std::map<std::wstring, std::wstring> g_testStringSettings;
std::map<std::wstring, int> g_testIntSettings;
// String settings read in all, and read but not yet freed.
int g_testStringsRead = 0;
int g_testStringsHeld = 0;
// The mod's storage folder, the run's own (MakeTestTemp).
std::wstring g_testStoragePath;

extern "C" {


// LOG SWITCH STUB
// Reports Windhawk's log as off, so Wh_Log formats nothing.
BOOL InternalWh_IsLogEnabled(void*) {
    return FALSE;
}


// LOG STUB
// Drops a log line.
void InternalWh_Log(void*, PCWSTR, va_list) {}


// INT SETTING STUB
// Reads an integer setting from g_testIntSettings, 0 when a test set none.
int InternalWh_GetIntSetting(void*, PCWSTR name, va_list) {
    auto it = g_testIntSettings.find(name);
    return it == g_testIntSettings.end() ? 0 : it->second;
}


// STRING SETTING STUB
// Reads a string setting from g_testStringSettings, "" when a test set none.
PCWSTR InternalWh_GetStringSetting(void*, PCWSTR name, va_list) {
    g_testStringsRead++;
    g_testStringsHeld++;
    auto it = g_testStringSettings.find(name);
    return it == g_testStringSettings.end() ? L"" : it->second.c_str();
}


// STRING SETTING FREE STUB
// Counts a string setting freed; the stub above owns what it hands out.
void InternalWh_FreeStringSetting(void*, PCWSTR) {
    g_testStringsHeld--;
}


// MOD STORAGE STUB
// Gives the run's own folder, which main sets in g_testStoragePath, as the
// mod's storage.
size_t InternalWh_GetModStoragePath(void*, PWSTR buffer, size_t chars) {
    if (g_testStoragePath.size() >= chars) {
        return 0;
    }
    wcscpy_s(buffer, chars, g_testStoragePath.c_str());
    return g_testStoragePath.size();
}


// SYMBOL HOOK STUB
// Hooks nothing and says so.
BOOL InternalWh_HookSymbols(void*, HMODULE, const WH_SYMBOL_HOOK*, size_t,
                            const WH_HOOK_SYMBOLS_OPTIONS*) {
    return FALSE;
}

}  // extern "C"



// =============================================================================
// FIXED TIME ZONE
// =============================================================================
// The zone IcsLocalToUnix and IcsUnixToLocal see in place of the machine's,
// so calendar goldens are the same everywhere.


// TEST TIME ZONE
// Names Windows' Adelaide zone in `tz`: UTC+9:30, and UTC+10:30 from
// October's first Sunday at 2:00 to April's first at 3:00.
DWORD TestTimeZone(DYNAMIC_TIME_ZONE_INFORMATION* tz) {
    *tz = {};
    // Windows reads the rules from its registry by this name alone.
    wcscpy_s(tz->TimeZoneKeyName, L"Cen. Australia Standard Time");
    return TIME_ZONE_ID_UNKNOWN;
}

// Only the mod's two calls are renamed; Windows' headers are already in.
#define GetDynamicTimeZoneInformation TestTimeZone
#include "../metrology-start-menu.wh.cpp"
#undef GetDynamicTimeZoneInformation

// Points StoredSetting at a key of the tests' own, so that no machine's real
// Windhawk settings leak into a test; kTestSettingsKey's tests fill it.
constexpr wchar_t kTestSettingsKey[] = L"Software\\MetrologyStartMenuTests";
static bool g_settingsMoved = [] {
    g_settingsRoot = HKEY_CURRENT_USER;
    g_settingsKey = std::wstring(kTestSettingsKey) + L"\\Settings";
    return true;
}();

#include "harness.h"
#include "unit_tiles.cpp"
#include "unit_text.cpp"
#include "unit_urls.cpp"
#include "unit_steam.cpp"
#include "unit_ics.cpp"
#include "golden.cpp"
#include "unit_feeds.cpp"
#include "unit_layout_io.cpp"
#include "unit_ui.cpp"
#include "unit_memory.cpp"
#include "unit_helpers.cpp"
#include "unit_wallpaper.cpp"
#include "unit_jumplist.cpp"
#include "unit_power.cpp"
#include "unit_import.cpp"



// =============================================================================
// MAIN
// =============================================================================
// Runs the registered tests.


// TEMP FOLDER MAKER
// Makes the run's own folder and points TMP, TEMP, LOCALAPPDATA and the
// mod's storage at it, so tests never touch the real log or layout.json.
void MakeTestTemp() {
    wchar_t base[MAX_PATH];
    GetTempPathW(MAX_PATH, base);
    g_test.temp = std::wstring(base) + L"metrology-tests-" +
                  std::to_wstring(GetCurrentProcessId());
    std::filesystem::create_directories(g_test.temp);
    for (auto name : {L"TMP", L"TEMP", L"LOCALAPPDATA"}) {
        SetEnvironmentVariableW(name, g_test.temp.c_str());
    }
    g_testStoragePath = g_test.temp;
}


// THE TEST RUNNER
// Runs the tests whose names contain --filter's text, with fixtures from
// --fixtures and goldens rewritten on --update; returns 1 on any failure.
int main() {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::string filter;
    for (int i = 1; i < argc; i++) {
        std::wstring arg = argv[i];
        if (arg == L"--update") {
            g_test.update = true;
        } else if (arg == L"--fixtures" && i + 1 < argc) {
            g_test.fixtures = argv[++i];
        } else if (arg == L"--filter" && i + 1 < argc) {
            filter = winrt::to_string(argv[++i]);
        } else {
            printf("usage: run.exe --fixtures <dir> [--update] [--filter <text>]\n");
            return 2;
        }
    }
    // Before any mod code, so nothing is logged to the real %TEMP%.
    MakeTestTemp();
    // Windows.Data.Json and Windows.Data.Xml.Dom need an apartment.
    winrt::init_apartment();

    int ran = 0, failed = 0;
    for (auto const& test : Tests()) {
        if (std::string_view(test.name).find(filter) == std::string_view::npos) {
            continue;
        }
        int before = g_test.failures;
        printf("%s\n", test.name);
        fflush(stdout);
        try {
            test.run();
        } catch (winrt::hresult_error const& e) {
            Fail(__FILE__, __LINE__,
                 "threw hresult " + std::to_string((uint32_t)e.code().value) +
                     " " + winrt::to_string(e.message()));
        } catch (std::exception const& e) {
            Fail(__FILE__, __LINE__, std::string("threw ") + e.what());
        } catch (...) {
            Fail(__FILE__, __LINE__, "threw an unknown exception");
        }
        ran++;
        failed += g_test.failures != before;
    }

    std::error_code ignored;
    std::filesystem::remove_all(g_test.temp, ignored);
    if (g_test.updated) printf("%d goldens rewritten\n", g_test.updated);
    printf("%d tests, %d checks, %d failed checks in %d tests\n", ran,
           g_test.checks, g_test.failures, failed);
    printf(g_test.failures ? "FAILED\n" : "PASSED\n");
    return g_test.failures ? 1 : 0;
}
