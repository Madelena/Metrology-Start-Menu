// =============================================================================
// TEST RUNNER
// =============================================================================
// Builds the whole mod into a console exe with the Windhawk API stubbed, and
// runs the tests in the files included at the bottom; scripts/test.ps1 builds
// and runs it.

#include <filesystem>



// =============================================================================
// WINDHAWK STUBS
// =============================================================================
// The engine functions windhawk_api.h's inline wrappers call, which the mod
// gets from windhawk.lib: logging is off and every setting reads as missing.

extern "C" {


// LOG SWITCH STUB
// Reports Windhawk's log as off, so Wh_Log formats nothing.
BOOL InternalWh_IsLogEnabled(void*) {
    return FALSE;
}


// LOG STUB
// Drops a Wh_Log line.
void InternalWh_Log(void*, PCWSTR, va_list) {}


// INT SETTING STUB
// Reads every integer setting as missing, 0.
int InternalWh_GetIntSetting(void*, PCWSTR, va_list) {
    return 0;
}


// STRING SETTING STUB
// Reads every string setting as missing, "".
PCWSTR InternalWh_GetStringSetting(void*, PCWSTR, va_list) {
    return L"";
}


// STRING SETTING FREE STUB
// Frees nothing, as InternalWh_GetStringSetting hands out a literal.
void InternalWh_FreeStringSetting(void*, PCWSTR) {}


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
// The zone the mod's IcsLocalToUnix and IcsUnixToLocal see in place of the
// machine's, so the calendar tests and goldens are the same everywhere.


// TEST TIME ZONE
// Fills `tz` with Adelaide's rules, held for every year: UTC+9:30, and
// UTC+10:30 from October's first Sunday at 2:00 to April's first at 3:00.
DWORD TestTimeZone(DYNAMIC_TIME_ZONE_INFORMATION* tz) {
    *tz = {};
    tz->Bias = -570;
    tz->StandardDate.wMonth = 4;
    tz->StandardDate.wDay = 1;
    tz->StandardDate.wHour = 3;
    tz->DaylightDate.wMonth = 10;
    tz->DaylightDate.wDay = 1;
    tz->DaylightDate.wHour = 2;
    tz->DaylightBias = -60;
    // No key name, so Windows applies these dates and not its registry's.
    tz->DynamicDaylightTimeDisabled = TRUE;
    return TIME_ZONE_ID_UNKNOWN;
}

// Only the mod's two calls are renamed; Windows' headers are already in.
#define GetDynamicTimeZoneInformation TestTimeZone
#include "../metrology-start-menu.wh.cpp"
#undef GetDynamicTimeZoneInformation

#include "harness.h"
#include "unit_text.cpp"



// =============================================================================
// MAIN
// =============================================================================
// Runs every registered test and exits non-zero when any check failed.


// TEMP FOLDER MAKER
// Makes the run's own folder and points TMP, TEMP and LOCALAPPDATA at it, so
// the mod's Log and LayoutPath never touch the real log or layout.json.
void MakeTestTemp() {
    wchar_t base[MAX_PATH];
    GetTempPathW(MAX_PATH, base);
    g_test.temp = std::wstring(base) + L"metrology-tests-" +
                  std::to_wstring(GetCurrentProcessId());
    std::filesystem::create_directories(g_test.temp);
    for (auto name : {L"TMP", L"TEMP", L"LOCALAPPDATA"}) {
        SetEnvironmentVariableW(name, g_test.temp.c_str());
    }
}


// THE TEST RUNNER
// Runs the tests whose names contain --filter's text, reading fixtures from
// --fixtures and rewriting goldens with --update; returns 1 on any failure.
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
