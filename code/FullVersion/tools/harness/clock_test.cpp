#include <cstdio>
#include "clock_time.h"
using namespace clk;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static Seconds S(int y, int mo, int d, int h, int mi, int s = 0) { DateTime t = { y, mo, d, h, mi, s }; return toSeconds(t); }
int main() {
    CHECK(S(2000, 1, 1, 0, 0) == 0);
    CHECK(weekday(S(2000, 1, 1, 12, 0)) == 6);            // Saturday
    CHECK(weekday(S(2026, 11, 15, 9, 0)) == 0);           // Sunday 15 Nov 2026
    CHECK(weekday(S(2028, 2, 29, 9, 0)) == 2);            // Tuesday, leap day
    for (Seconds s = 0; s < S(2099, 12, 31, 0, 0); s += 86400 * 37 + 3601) {
        DateTime t = fromSeconds(s);
        CHECK(toSeconds(t) == s && valid(t));
    }
    // 2026: BST from 01:00 GMT Sun 29 March to 01:00 GMT Sun 25 October
    CHECK(!ukSummerTime(S(2026, 3, 29, 0, 59, 59)));
    CHECK(ukSummerTime(S(2026, 3, 29, 1, 0, 0)));
    CHECK(ukSummerTime(S(2026, 10, 25, 0, 59, 59)));
    CHECK(!ukSummerTime(S(2026, 10, 25, 1, 0, 0)));
    // 2027: 28 March, 31 October
    CHECK(ukSummerTime(S(2027, 3, 28, 1, 0, 0)) && !ukSummerTime(S(2027, 3, 28, 0, 30, 0)));
    CHECK(ukSummerTime(S(2027, 10, 31, 0, 30, 0)) && !ukSummerTime(S(2027, 10, 31, 1, 0, 0)));
    CHECK(gmtToUk(S(2026, 7, 1, 6, 0)) == S(2026, 7, 1, 7, 0));
    CHECK(gmtToUk(S(2026, 12, 1, 6, 0)) == S(2026, 12, 1, 6, 0));
    CHECK(ukToGmt(S(2026, 7, 1, 7, 0)) == S(2026, 7, 1, 6, 0));
    CHECK(ukToGmt(S(2026, 12, 1, 7, 0)) == S(2026, 12, 1, 7, 0));
    DateTime p;
    CHECK(parse("2026-11-15 18:30:05", p) && p.hour == 18 && p.second == 5);
    CHECK(parse("2026-11-15 18:30", p) && p.minute == 30 && p.second == 0);
    CHECK(!parse("2026-02-30 10:00", p) && !parse("hello", p));
    DateTime c = compileTime("Nov 15 2026", "14:03:27");
    CHECK(c.year == 2026 && c.month == 11 && c.day == 15 && c.hour == 14 && c.second == 27);
    c = compileTime("Mar  3 2027", "01:02:03");
    CHECK(c.month == 3 && c.day == 3 && c.year == 2027);
    printf("clock tests: %d failures\n", fails);
    return fails ? 1 : 0;
}
