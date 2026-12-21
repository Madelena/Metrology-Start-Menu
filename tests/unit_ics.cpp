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
