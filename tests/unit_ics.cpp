// =============================================================================
// ICS TESTS
// =============================================================================
// Pins the calendar parser's pieces and IcsRecur as they behave today, in
// run.cpp's fixed time zone; included by run.cpp, and golden.cpp expands whole
// calendars.


// WALL TIME MAKER
// Makes wall-clock seconds from a civil date and time of day.
static int64_t Wall(int y, int m, int d, int hh = 0, int mi = 0) {
    return IcsDays(y, m, d) * 86400 + hh * 3600 + mi * 60;
}


// TIME SHOWER
// Shows seconds since 1970 as "2026-01-05T09:00:00", on whatever clock they
// count.
static std::string ShowTime(int64_t t) {
    int64_t days = IcsFloorDiv(t, 86400), secs = t - days * 86400, y;
    int m, d;
    IcsCivil(days, y, m, d);
    char buf[40];
    snprintf(buf, sizeof(buf), "%04lld-%02d-%02dT%02d:%02d:%02d", (long long)y, m,
             d, (int)(secs / 3600), (int)(secs / 60 % 60), (int)(secs % 60));
    return buf;
}


// RECURRENCE LISTER
// Lists the days RRULE `rule` gives from wall time `start`, up to `max` of
// them and none in a period starting after `limit`, as "01-05 01-07".
static std::string Recur(wchar_t const* rule, int64_t start, int max = 6,
                         int64_t limit = INT64_MAX / 2) {
    std::string days;
    int n = 0;
    IcsRecur(IcsParseRule(rule), start, limit, [&](int64_t wall) {
        days += (days.empty() ? "" : " ") + ShowTime(wall).substr(5, 5);
        return ++n < max;
    });
    return days;
}


// CIVIL DATE TEST
// Checks the day counting under every calendar computation.
TEST(Ics_CivilDates) {
    CHECK_EQ(IcsDays(1970, 1, 1), 0);
    CHECK_EQ(IcsDays(2024, 2, 29), 19782);
    CHECK_EQ(IcsDays(1969, 12, 31), -1);
    int64_t y;
    int m, d;
    IcsCivil(19782, y, m, d);
    CHECK_EQ(y, 2024);
    CHECK_EQ(m, 2);
    CHECK_EQ(d, 29);
    // 1970-01-01 was a Thursday, 3 counting from Monday.
    CHECK_EQ(IcsWeekday(0), 3);
    CHECK_EQ(IcsWeekday(-1), 2);
    CHECK_EQ(IcsMonthLength(2024, 2), 29);
    CHECK_EQ(IcsMonthLength(2100, 2), 28);
    CHECK_EQ(IcsMonthLength(2026, 12), 31);
    CHECK_EQ(IcsFloorDiv(-1, 86400), -1);
    CHECK_EQ(IcsFloorDiv(-86400, 86400), -1);
    CHECK_EQ(IcsFloorDiv(86399, 86400), 0);
}


// FIXED ZONE TEST
// Checks that the mod's local time is run.cpp's test zone, not the
// machine's: UTC+10:30 in January, UTC+9:30 in July.
TEST(Ics_LocalTimeIsTheTestZone) {
    CHECK_EQ(IcsLocalToUnix(Wall(2026, 1, 15, 12)), Wall(2026, 1, 15, 1, 30));
    CHECK_EQ(IcsLocalToUnix(Wall(2026, 7, 15, 12)), Wall(2026, 7, 15, 2, 30));
    CHECK_EQ(IcsUnixToLocal(Wall(2026, 1, 15, 1, 30)), Wall(2026, 1, 15, 12));
    CHECK_EQ(IcsUnixToLocal(Wall(2026, 7, 15, 2, 30)), Wall(2026, 7, 15, 12));
    // Daylight time ends on 2026-04-05 at 3:00, back to 2:00.
    CHECK_EQ(IcsUnixToLocal(Wall(2026, 4, 4, 16, 29)), Wall(2026, 4, 5, 2, 59));
    CHECK_EQ(IcsUnixToLocal(Wall(2026, 4, 4, 16, 30)), Wall(2026, 4, 5, 2, 0));
}


// ICS LINE TEST
// Checks that IcsLines unfolds lines and splits names, parameters and
// values, upper-casing names and parameter keys.
TEST(IcsLines_UnfoldsAndSplits) {
    auto lines = IcsLines(L"summary;Language=en;x=\"a;b:c\":Team\r\n"
                          L"  sync\r\n"
                          L"\tup\r\n"
                          L"no colon here\n"
                          L":no name\n"
                          L"DTSTART;TZID=Europe/Berlin:20260105T090000");
    CHECK_EQ(lines.size(), 2u);
    CHECK_EQ(lines[0].name, L"SUMMARY");
    CHECK_EQ(lines[0].value, L"Team syncup");
    CHECK_EQ(lines[0].Param(L"LANGUAGE"), L"en");
    CHECK_EQ(lines[0].Param(L"X"), L"a;b:c");
    CHECK_EQ(lines[0].Param(L"MISSING"), L"");
    CHECK_EQ(lines[1].name, L"DTSTART");
    CHECK_EQ(lines[1].Param(L"TZID"), L"Europe/Berlin");
    CHECK_EQ(lines[1].value, L"20260105T090000");
}


// ICS VALUE TEST
// Checks the value readers: IcsText, IcsDuration, IcsOffset and
// IcsParseTime, with the example in IcsParseTime's header.
TEST(Ics_ValueReaders) {
    CHECK_EQ(IcsText(L"  Lunch\\, then\\nwalk\\; \\\\o/ \t"), L"Lunch, then walk; \\o/");
    CHECK_EQ(IcsText(L" \t"), L"");

    CHECK_EQ(IcsDuration(L"PT1H30M"), 5400);
    CHECK_EQ(IcsDuration(L"P1W"), 604800);
    CHECK_EQ(IcsDuration(L"+P1DT12H"), 129600);
    CHECK_EQ(IcsDuration(L"PT"), 0);
    CHECK_EQ(IcsDuration(L"-PT5M"), -1);
    CHECK_EQ(IcsDuration(L"1H"), -1);
    CHECK_EQ(IcsDuration(L"P1X"), -1);
    CHECK_EQ(IcsDuration(L"PH"), -1);
    CHECK_EQ(IcsDuration(L""), -1);
    // A century is the most, however the digits are spread.
    CHECK_EQ(IcsDuration(L"P36525D"), kIcsMaxDuration);
    CHECK_EQ(IcsDuration(L"P36525DT1S"), -1);
    CHECK_EQ(IcsDuration(L"P5218W"), -1);
    CHECK_EQ(IcsDuration(L"PT" + std::wstring(4000, L'9') + L"S"), -1);
    std::wstring many = L"P";
    for (int i = 0; i < 100000; i++) many += L"3000000000S";
    CHECK_EQ(IcsDuration(many), -1);

    CHECK_EQ(IcsOffset(L"-0500"), -18000);
    CHECK_EQ(IcsOffset(L"+0930"), 34200);
    CHECK_EQ(IcsOffset(L"+053045"), 19845);
    CHECK_EQ(IcsOffset(L"Z"), 0);

    IcsLine plain;
    IcsTime t = IcsParseTime(L"20261221T100000Z", plain);
    CHECK(t.ok && t.utc && !t.date);
    CHECK_EQ(t.wall, 1797847200);
    t = IcsParseTime(L"20261221", plain);
    CHECK(t.ok && t.date && !t.utc);
    CHECK_EQ(t.wall, Wall(2026, 12, 21));
    IcsLine zoned;
    zoned.params = {{L"TZID", L"/Europe/Berlin"}};
    t = IcsParseTime(L"20261221T100000/PT1H", zoned);
    CHECK(t.ok && !t.utc && !t.date);
    CHECK_EQ(t.tzid, L"Europe/Berlin");
    CHECK_EQ(t.wall, Wall(2026, 12, 21, 10));
    CHECK(!IcsParseTime(L"20261321T100000Z", plain).ok);
    CHECK(!IcsParseTime(L"2026-12-21", plain).ok);
    // A day its month does not have is not carried into the next month.
    CHECK(!IcsParseTime(L"20260231", plain).ok);
    CHECK(!IcsParseTime(L"20260431T100000Z", plain).ok);
    CHECK(!IcsParseTime(L"20260229", plain).ok);
    CHECK(IcsParseTime(L"20240229", plain).ok);
    CHECK(IcsParseTime(L"20261231", plain).ok);
    // A time cut short is read as its date alone.
    CHECK(IcsParseTime(L"20261221T1000", plain).date);
}


// ICS RULE TEST
// Checks that IcsParseRule reads every part it knows and leaves out the rest.
TEST(IcsParseRule_ReadsParts) {
    IcsRule r = IcsParseRule(
        L"freq=weekly;INTERVAL=2;COUNT=3;WKST=SU;BYDAY=MO,-1FR,2xx;BYHOUR=9;"
        L"BYMONTHDAY=1,-1,0;BYMONTH=3;BYSETPOS=-1;UNTIL=20260301T000000Z");
    CHECK_EQ(r.freq, (int)kIcsWeekly);
    CHECK_EQ(r.interval, 2);
    CHECK_EQ(r.count, 3);
    CHECK_EQ(r.wkst, 6);
    CHECK_EQ(r.byDay.size(), 2u);
    CHECK(r.byDay[0] == std::pair(0, 0));
    CHECK(r.byDay[1] == std::pair(-1, 4));
    CHECK(r.byMonthDay == std::vector<int>({1, -1}));
    CHECK(r.byMonth == std::vector<int>({3}));
    CHECK(r.bySetPos == std::vector<int>({-1}));
    CHECK(r.until.ok && r.until.utc);
    CHECK_EQ(r.until.wall, Wall(2026, 3, 1));

    r = IcsParseRule(L"FREQ=HOURLY;INTERVAL=0;COUNT=-4");
    CHECK_EQ(r.freq, 0);
    CHECK_EQ(r.interval, 1);
    CHECK_EQ(r.count, 1);

    // A hostile rule's long lists shrink to their distinct in-range items.
    std::wstring days, monthDays;
    for (int i = 0; i < 5000; i++) {
        days += L"MO,";
        monthDays += L"1,";
    }
    r = IcsParseRule(L"FREQ=MONTHLY;BYDAY=" + days + L"99MO,-54TU;BYMONTHDAY=" +
                     monthDays + L"32,-32;BYMONTH=0,13,12;BYSETPOS=367");
    CHECK_EQ(r.byDay.size(), 1u);
    CHECK(r.byMonthDay == std::vector<int>({1}));
    CHECK(r.byMonth == std::vector<int>({12}));
    CHECK(r.bySetPos.empty());
}


// RECURRENCE TEST
// Checks IcsRecur's daily, weekly, monthly and yearly expansions; 2026-01-01
// is a Thursday.
TEST(IcsRecur_Frequencies) {
    int64_t jan1 = Wall(2026, 1, 1, 9);
    // With no rule, or one it does not know, only the start comes out.
    CHECK_EQ(Recur(L"", jan1), "01-01");
    CHECK_EQ(Recur(L"FREQ=HOURLY", jan1), "01-01");
    CHECK_EQ(Recur(L"FREQ=DAILY;COUNT=3", jan1), "01-01 01-02 01-03");
    CHECK_EQ(Recur(L"FREQ=DAILY;INTERVAL=10", jan1, 4), "01-01 01-11 01-21 01-31");
    CHECK_EQ(Recur(L"FREQ=DAILY;BYDAY=SA,SU", jan1, 4), "01-01 01-03 01-04 01-10");
    CHECK_EQ(Recur(L"FREQ=WEEKLY", jan1, 3), "01-01 01-08 01-15");
    // The start always comes out, though Thursday is not in BYDAY.
    CHECK_EQ(Recur(L"FREQ=WEEKLY;BYDAY=MO,WE;COUNT=4", jan1), "01-01 01-05 01-07 01-12");
    // Every other week counts in weeks from WKST, Monday unless given.
    CHECK_EQ(Recur(L"FREQ=WEEKLY;INTERVAL=2;BYDAY=TU,SU", jan1, 4),
             "01-01 01-04 01-13 01-18");
    CHECK_EQ(Recur(L"FREQ=WEEKLY;INTERVAL=2;BYDAY=TU,SU;WKST=SU", jan1, 4),
             "01-01 01-11 01-13 01-25");
    CHECK_EQ(Recur(L"FREQ=MONTHLY", Wall(2026, 1, 31), 4), "01-31 03-31 05-31 07-31");
    CHECK_EQ(Recur(L"FREQ=MONTHLY;BYDAY=-1FR", Wall(2026, 1, 30), 3),
             "01-30 02-27 03-27");
    CHECK_EQ(Recur(L"FREQ=MONTHLY;BYDAY=2TU", jan1, 3), "01-01 01-13 02-10");
    CHECK_EQ(Recur(L"FREQ=MONTHLY;BYMONTHDAY=1,-1", jan1, 4), "01-01 01-31 02-01 02-28");
    CHECK_EQ(Recur(L"FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=-1", Wall(2026, 1, 30),
                   3),
             "01-30 02-27 03-31");
    // Friday the 13th: BYDAY and BYMONTHDAY must both hold.
    CHECK_EQ(Recur(L"FREQ=MONTHLY;BYDAY=FR;BYMONTHDAY=13", jan1, 3), "01-01 02-13 03-13");
    CHECK_EQ(Recur(L"FREQ=YEARLY", Wall(2024, 2, 29), 3), "02-29 02-29 02-29");
    CHECK_EQ(Recur(L"FREQ=YEARLY;BYMONTH=3,11;BYDAY=2SU", jan1, 3), "01-01 03-08 11-08");
    CHECK_EQ(Recur(L"FREQ=YEARLY;BYDAY=20MO", jan1, 2), "01-01 05-18");
}


// RECURRENCE LIMIT TEST
// Checks what ends IcsRecur: COUNT, the callback returning false, and a
// period that starts after `limit`.
TEST(IcsRecur_Stops) {
    int64_t jan1 = Wall(2026, 1, 1, 9);
    CHECK_EQ(Recur(L"FREQ=DAILY;COUNT=1", jan1), "01-01");
    CHECK_EQ(Recur(L"FREQ=DAILY", jan1, 2), "01-01 01-02");
    // The limit is compared with a period's first midnight, not the instance.
    CHECK_EQ(Recur(L"FREQ=DAILY", jan1, 99, Wall(2026, 1, 3)), "01-01 01-02 01-03");
    CHECK_EQ(Recur(L"FREQ=MONTHLY", jan1, 99, Wall(2026, 3, 1) - 1), "01-01 02-01");
    // A rule that never matches again ends at the period cap, not in a hang.
    CHECK_EQ(Recur(L"FREQ=MONTHLY;BYMONTHDAY=31;BYMONTH=2", jan1, 99), "01-01");
}


// RECURRENCE SKIP TEST
// Checks that IcsRecur gives the same instances from `skipTo` on whether it
// jumps there or walks every period, over DAILY and WEEKLY rule shapes with
// and without COUNT, and the shapes that must not jump.
TEST(IcsRecur_SkipAheadMatchesFullWalk) {
    // Lists the instances at or after `skipTo`, up to 40 of them.
    auto list = [](IcsRule const& rule, int64_t start, int64_t limit,
                   int64_t skipTo, bool skip) {
        std::string days;
        int n = 0;
        IcsRecur(rule, start, limit, [&](int64_t wall) {
            if (wall < skipTo) return true;
            days += ShowTime(wall) + " ";
            return ++n < 40;
        }, skip ? skipTo : INT64_MIN);
        return days;
    };
    wchar_t const* shapes[] = {
        L"FREQ=DAILY", L"FREQ=DAILY;BYDAY=MO,WE,SU", L"FREQ=DAILY;BYMONTH=1,2,7",
        L"FREQ=DAILY;BYMONTHDAY=1,15,-1", L"FREQ=DAILY;BYDAY=TU;BYSETPOS=1",
        L"FREQ=WEEKLY", L"FREQ=WEEKLY;BYDAY=MO,TH", L"FREQ=WEEKLY;WKST=SU;BYDAY=SU,SA",
        L"FREQ=WEEKLY;BYDAY=MO,TU,WE;BYSETPOS=-1", L"FREQ=WEEKLY;BYMONTH=2,3",
        L"FREQ=WEEKLY;WKST=TH", L"FREQ=MONTHLY;BYDAY=1MO", L"FREQ=YEARLY"};
    int compared = 0;
    for (auto shape : shapes) {
        for (int interval : {1, 2, 3, 7, 10}) {
            for (int count : {0, 1, 5, 59, 60, 61, 400, 5000}) {
                std::wstring text = std::wstring(shape) + L";INTERVAL=" +
                                    std::to_wstring(interval);
                if (count) text += L";COUNT=" + std::to_wstring(count);
                IcsRule rule = IcsParseRule(text);
                // 2025-01-01 is a Wednesday, 2019-06-09 a Sunday.
                for (int64_t start : {Wall(2025, 1, 1, 9), Wall(2019, 6, 9, 23, 30)}) {
                    for (int64_t skipTo :
                         {Wall(2026, 2, 26), Wall(2026, 3, 1, 9), Wall(2026, 3, 2, 8, 59),
                          start - 86400, start, start + 1, start + 59 * 86400}) {
                        int64_t limit = skipTo + 120 * 86400;
                        CHECK_EQ(list(rule, start, limit, skipTo, true),
                                 list(rule, start, limit, skipTo, false));
                        compared++;
                    }
                }
            }
        }
    }
    CHECK_EQ(compared, 13 * 5 * 8 * 2 * 7);
    // A series older than the period cap is reached only by the jump.
    IcsRule daily = IcsParseRule(L"FREQ=DAILY");
    CHECK_EQ(list(daily, Wall(1601, 1, 1, 9), Wall(2026, 3, 3), Wall(2026, 3, 1), false), "");
    CHECK_EQ(list(daily, Wall(1601, 1, 1, 9), Wall(2026, 3, 3), Wall(2026, 3, 1), true),
             "2026-03-01T09:00:00 2026-03-02T09:00:00 2026-03-03T09:00:00 ");
}


// RECURRENCE BUDGET TEST
// Checks that IcsRecur stops when its budget runs out, each period and each
// instance taking one.
TEST(IcsRecur_StopsAtBudget) {
    int64_t budget = 10;
    int n = 0;
    IcsRecur(IcsParseRule(L"FREQ=DAILY"), Wall(2026, 1, 1), INT64_MAX / 2,
             [&](int64_t) { return ++n < 100; }, INT64_MIN, &budget);
    // The start, then 4 more days at 2 each, the start's own period taking 2.
    CHECK_EQ(n, 5);
    CHECK(budget < 0);
}


// CALENDAR MAKER
// Makes a calendar of `n` events, each with `lines` after its UID.
static std::wstring Calendar(int n, wchar_t const* lines) {
    std::wstring text = L"BEGIN:VCALENDAR\n";
    for (int i = 0; i < n; i++) {
        text += L"BEGIN:VEVENT\nUID:" + std::to_wstring(i) + L"\n" + lines +
                L"END:VEVENT\n";
    }
    return text + L"END:VCALENDAR\n";
}


// HOSTILE CALENDAR TEST
// Checks that thousands of series from 1601 expand in bounded time: daily
// ones jump to the window and all show, monthly ones run the budget out.
TEST(IcsEvents_AncientSeriesAreBounded) {
    int64_t from = Wall(2026, 1, 5), to = Wall(2026, 1, 7);
    bool cut = true;
    ULONGLONG began = GetTickCount64();
    auto events = IcsEvents(
        Calendar(5000, L"SUMMARY:d\nDTSTART:16010101T090000Z\nDURATION:PT1H\n"
                       L"RRULE:FREQ=DAILY\n"),
        from, to, nullptr, &cut);
    CHECK(GetTickCount64() - began < 10000);
    CHECK_EQ(events.size(), 10000u);
    CHECK(!cut);

    began = GetTickCount64();
    events = IcsEvents(
        Calendar(20000, L"SUMMARY:m\nDTSTART:16010105T090000Z\nDURATION:PT1H\n"
                       L"RRULE:FREQ=MONTHLY\n"),
        from, to, nullptr, &cut);
    CHECK(GetTickCount64() - began < 20000);
    CHECK(cut);
    CHECK(!events.empty() && events.size() < 20000);

    // A zone whose rule walks days from 1601 runs it out too.
    began = GetTickCount64();
    events = IcsEvents(
        L"BEGIN:VCALENDAR\nBEGIN:VTIMEZONE\nTZID:Z\nBEGIN:STANDARD\n"
        L"DTSTART:16010101T000000\nTZOFFSETFROM:+0000\nTZOFFSETTO:+0100\n"
        L"RRULE:FREQ=DAILY;BYMONTH=13\nEND:STANDARD\nEND:VTIMEZONE\n" +
            Calendar(8000, L"SUMMARY:z\nDTSTART;TZID=Z:20260105T090000\n").substr(16),
        from, to, nullptr, &cut);
    CHECK(GetTickCount64() - began < 20000);
    CHECK(cut);
    CHECK(events.size() < 8000);
}


// COUNTED SERIES TEST
// Checks that a COUNT still counts from DTSTART when the expansion jumps to
// the window: an old series that ran out gives nothing, and one that runs
// out inside the window ends there.
TEST(IcsEvents_CountStillCountsFromStart) {
    int64_t from = Wall(2026, 1, 5), to = Wall(2026, 1, 12);
    bool cut = true;
    CHECK(IcsEvents(Calendar(1, L"DTSTART:19000101T090000Z\nRRULE:FREQ=DAILY;COUNT=10\n"),
                    from, to, nullptr, &cut).empty());
    CHECK(!cut);
    CHECK(IcsEvents(Calendar(1, L"DTSTART:19000101T090000Z\n"
                                L"RRULE:FREQ=WEEKLY;COUNT=6000;BYDAY=MO,TU\n"),
                    from, to).empty());
    // 2026-01-07 is the 46028th day from 1900-01-01.
    auto events = IcsEvents(
        Calendar(1, L"DTSTART:19000101T090000Z\nRRULE:FREQ=DAILY;COUNT=46028\n"),
        from, to);
    CHECK_EQ(events.size(), 3u);
    if (events.size() == 3) CHECK_EQ(ShowTime(events[2].start), "2026-01-07T09:00:00");
    // Every other week from Thursday 2025-01-02: the 27th is 2026-01-01.
    events = IcsEvents(
        Calendar(1, L"DTSTART:20250102T090000Z\nRRULE:FREQ=WEEKLY;INTERVAL=2;COUNT=28\n"),
        Wall(2025, 12, 30), Wall(2026, 3, 1));
    CHECK_EQ(events.size(), 2u);
    if (events.size() == 2) CHECK_EQ(ShowTime(events[1].start), "2026-01-15T09:00:00");
}


// EVENT CAP TEST
// Checks that IcsEvents reads kIcsMaxEvents events and reports the rest as
// cut, and that an EXDATE and an override still apply past a jump.
TEST(IcsEvents_EventCapAndExceptions) {
    bool cut = false;
    auto events = IcsEvents(
        Calendar((int)kIcsMaxEvents + 10, L"SUMMARY:s\nDTSTART:20260105T090000Z\n"),
        Wall(2026, 1, 5), Wall(2026, 1, 7), nullptr, &cut);
    CHECK_EQ(events.size(), kIcsMaxEvents);
    CHECK(cut);

    events = IcsEvents(
        L"BEGIN:VCALENDAR\n"
        L"BEGIN:VEVENT\nUID:a\nSUMMARY:series\nDTSTART:20100104T090000Z\n"
        L"RRULE:FREQ=DAILY\nEXDATE:20260106T090000Z\nEND:VEVENT\n"
        L"BEGIN:VEVENT\nUID:a\nSUMMARY:moved\nRECURRENCE-ID:20260107T090000Z\n"
        L"DTSTART:20260107T150000Z\nEND:VEVENT\n"
        L"END:VCALENDAR\n",
        Wall(2026, 1, 5), Wall(2026, 1, 9), nullptr, &cut);
    CHECK(!cut);
    CHECK_EQ(events.size(), 3u);
    if (events.size() != 3) return;
    CHECK_EQ(ShowTime(events[0].start), "2026-01-05T09:00:00");
    CHECK_EQ(events[1].title, L"moved");
    CHECK_EQ(ShowTime(events[2].start), "2026-01-08T09:00:00");
}


// ICS EVENTS TEST
// Checks IcsEvents on a small calendar: the window, the calendar's name,
// cancelled events, all-day days in local time and the soonest-first order.
TEST(IcsEvents_WindowAndKinds) {
    std::wstring name;
    auto events = IcsEvents(
        L"BEGIN:VCALENDAR\n"
        L"X-WR-CALNAME:Work\\, mostly\n"
        L"BEGIN:VEVENT\nUID:1\nSUMMARY:Later\nLOCATION:Room 2\n"
        L"DTSTART:20260105T100000Z\nDTEND:20260105T110000Z\nEND:VEVENT\n"
        L"BEGIN:VEVENT\nUID:2\nSUMMARY:Sooner\n"
        L"DTSTART:20260105T080000Z\nDURATION:PT30M\nEND:VEVENT\n"
        L"BEGIN:VEVENT\nUID:3\nSUMMARY:Called off\nSTATUS:CANCELLED\n"
        L"DTSTART:20260105T090000Z\nEND:VEVENT\n"
        L"BEGIN:VEVENT\nUID:4\nSUMMARY:Last year\n"
        L"DTSTART:20250105T090000Z\nEND:VEVENT\n"
        L"BEGIN:VEVENT\nUID:5\nSUMMARY:Holiday\n"
        L"DTSTART;VALUE=DATE:20260106\nEND:VEVENT\n"
        L"BEGIN:VEVENT\nUID:6\nSUMMARY:Floating\n"
        L"DTSTART:20260105T200000\nEND:VEVENT\n"
        L"END:VCALENDAR\n",
        Wall(2026, 1, 5), Wall(2026, 1, 7), &name);
    CHECK_EQ(name, L"Work, mostly");
    CHECK_EQ(events.size(), 4u);
    if (events.size() != 4) return;
    CHECK_EQ(events[0].title, L"Sooner");
    CHECK_EQ(ShowTime(events[0].start), "2026-01-05T08:00:00");
    CHECK_EQ(ShowTime(events[0].end), "2026-01-05T08:30:00");
    // A floating time is local: 20:00 at UTC+10:30.
    CHECK_EQ(events[1].title, L"Floating");
    CHECK_EQ(ShowTime(events[1].start), "2026-01-05T09:30:00");
    CHECK_EQ(events[1].end, events[1].start);
    CHECK_EQ(events[2].title, L"Later");
    CHECK_EQ(events[2].location, L"Room 2");
    CHECK(!events[2].allDay);
    // An all-day event runs from local midnight to local midnight.
    CHECK_EQ(events[3].title, L"Holiday");
    CHECK(events[3].allDay);
    CHECK_EQ(ShowTime(events[3].start), "2026-01-05T13:30:00");
    CHECK_EQ(ShowTime(events[3].end), "2026-01-06T13:30:00");

    CHECK(IcsEvents(L"", 0, INT64_MAX / 2).empty());
    CHECK(IcsEvents(L"not a calendar", 0, INT64_MAX / 2).empty());
}


// UPCOMING EVENTS TEST
// Checks that UpcomingEvents drops ended and far-off events and caps the
// rest, soonest first.
TEST(UpcomingEvents_PicksSoonest) {
    int64_t now = Wall(2026, 1, 5, 12);
    std::vector<CalEvent> a = {{L"ended", L"", now - 7200, now - 3600},
                               {L"running", L"", now - 600, now + 600},
                               {L"next week", L"", now + 6 * 86400, now + 6 * 86400},
                               {L"too far", L"", now + 7 * 86400, now + 8 * 86400}};
    std::vector<CalEvent> b = {{L"soon", L"", now + 60, now + 120},
                               {L"instant past", L"", now - 1, now - 1}};
    auto picked = UpcomingEvents({&a, &b}, now, 2);
    CHECK_EQ(picked.size(), 2u);
    if (picked.size() != 2) return;
    CHECK_EQ(picked[0].title, L"running");
    CHECK_EQ(picked[1].title, L"soon");
    CHECK_EQ(UpcomingEvents({&a, &b}, now, SIZE_MAX).size(), 3u);
}
