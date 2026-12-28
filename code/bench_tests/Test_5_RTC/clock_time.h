// clock_time.h - calendar maths and UK summer time
// ---------------------------------------------------------------------
// Times are whole seconds since 2000-01-01 00:00:00, the DS3231's own
// epoch. No Arduino dependencies.
//
// The DS3231 knows nothing about summer time. With UK_SUMMER_TIME on
// (config.h) the RTC holds GMT all year and the device adds the hour
// itself between the last Sunday of March and the last Sunday of
// October, so the alarm and the 07:00 / 23:00 events never drift.
// ---------------------------------------------------------------------
#pragma once
#include <stdint.h>

namespace clk {

typedef int64_t Seconds;

struct DateTime {
    int year;      // 2000..2099
    int month;     // 1..12
    int day;       // 1..31
    int hour;      // 0..23
    int minute;
    int second;
};

Seconds  toSeconds(const DateTime &t);
DateTime fromSeconds(Seconds s);
int      weekday(Seconds s);              // 0 = Sunday
bool     valid(const DateTime &t);
int      daysInMonth(int year, int month);   // month 1..12

// UK clock changes, at 01:00 GMT on the last Sundays of March and October
bool    ukSummerTime(Seconds gmt);
Seconds gmtToUk(Seconds gmt);
Seconds ukToGmt(Seconds uk);               // the repeated hour in October reads as summer time

// "2026-11-15 18:30:00" or "2026-11-15 18:30"; returns false if malformed
bool parse(const char *text, DateTime &out);

// The compiler's __DATE__ and __TIME__ (the PC's local time at upload)
DateTime compileTime(const char *date, const char *time);

}  // namespace clk
