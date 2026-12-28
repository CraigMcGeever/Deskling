// clock_time.cpp - calendar maths and UK summer time
#include <stdio.h>
#include <string.h>
#include "clock_time.h"

namespace clk {

static const int64_t DAY = 86400;

// Days since 2000-01-01 (Howard Hinnant's days_from_civil, shifted)
static int64_t daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468 - 10957;     // 10957 = days from 1970 to 2000
}

static void civilFromDays(int64_t z, int &y, int &m, int &d) {
    z += 719468 + 10957;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1);
    m = (int)(mp < 10 ? mp + 3 : mp - 9);
    y = (int)(yoe + era * 400 + (m <= 2));
}

int daysInMonth(int y, int m) {
    static const int DAYS[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    return m == 2 && leap ? 29 : DAYS[(m - 1) % 12];
}

Seconds toSeconds(const DateTime &t) {
    return daysFromCivil(t.year, t.month, t.day) * DAY + t.hour * 3600 + t.minute * 60 + t.second;
}

DateTime fromSeconds(Seconds s) {
    int64_t days = s >= 0 ? s / DAY : (s - DAY + 1) / DAY;
    int64_t rem = s - days * DAY;
    DateTime t;
    civilFromDays(days, t.year, t.month, t.day);
    t.hour = (int)(rem / 3600);
    t.minute = (int)(rem / 60 % 60);
    t.second = (int)(rem % 60);
    return t;
}

int weekday(Seconds s) {
    int64_t days = s >= 0 ? s / DAY : (s - DAY + 1) / DAY;
    return (int)(((days + 6) % 7 + 7) % 7);          // 2000-01-01 was a Saturday
}

bool valid(const DateTime &t) {
    return t.year >= 2000 && t.year <= 2099 && t.month >= 1 && t.month <= 12 && t.day >= 1 &&
           t.day <= daysInMonth(t.year, t.month) && t.hour >= 0 && t.hour < 24 &&
           t.minute >= 0 && t.minute < 60 && t.second >= 0 && t.second < 60;
}

static Seconds lastSundayAt1(int year, int month) {
    DateTime t = { year, month, daysInMonth(year, month), 1, 0, 0 };
    Seconds s = toSeconds(t);
    return s - weekday(s) * DAY;
}

bool ukSummerTime(Seconds gmt) {
    int year = fromSeconds(gmt).year;
    return gmt >= lastSundayAt1(year, 3) && gmt < lastSundayAt1(year, 10);
}

Seconds gmtToUk(Seconds gmt) { return ukSummerTime(gmt) ? gmt + 3600 : gmt; }

Seconds ukToGmt(Seconds uk) {
    Seconds summer = uk - 3600;
    return ukSummerTime(summer) ? summer : uk;
}

bool parse(const char *text, DateTime &out) {
    DateTime t = {};
    int n = sscanf(text, "%d-%d-%d %d:%d:%d", &t.year, &t.month, &t.day, &t.hour, &t.minute, &t.second);
    if (n == 5) t.second = 0;
    else if (n != 6) return false;
    if (!valid(t)) return false;
    out = t;
    return true;
}

DateTime compileTime(const char *date, const char *time) {
    // date "Nov 15 2026", time "14:03:27"
    static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    DateTime t = { 2026, 1, 1, 0, 0, 0 };
    char mon[4] = { date[0], date[1], date[2], '\0' };
    const char *p = strstr(MONTHS, mon);
    t.month = p ? (int)(p - MONTHS) / 3 + 1 : 1;
    sscanf(date + 4, "%d %d", &t.day, &t.year);
    sscanf(time, "%d:%d:%d", &t.hour, &t.minute, &t.second);
    return t;
}

}  // namespace clk
