/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 */
/* Unit tests for the per-day data usage totals. Runs on any OS:
 *   cc -std=c11 -Isrc tests/test_usage.c src/usage.c -o test_usage && ./test_usage
 */
#include <stdio.h>
#include <string.h>
#include "usage.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static UsageLog a, b;

int main(void)
{
    int y, m, d;
    uint64_t dn, up;

    /* calendar */
    CHECK(Usage_DayFromYMD(1970, 1, 1) == 0);
    CHECK(Usage_DayFromYMD(2000, 3, 1) == 11017);
    CHECK(Usage_DayFromYMD(2026, 12, 10) == 20797);
    CHECK(Usage_DayFromYMD(2024, 3, 1) - Usage_DayFromYMD(2024, 2, 28) == 2);   /* leap year */
    CHECK(Usage_DayFromYMD(2100, 3, 1) - Usage_DayFromYMD(2100, 2, 28) == 1);   /* not a leap year */
    CHECK(Usage_Weekday(Usage_DayFromYMD(2026, 12, 10)) == 4);                  /* a Thursday */
    CHECK(Usage_Weekday(Usage_DayFromYMD(1969, 12, 28)) == 0);                  /* a Sunday */
    for (int32_t day = -800; day < 80000; day += 13) {                          /* round trip */
        Usage_YMDFromDay(day, &y, &m, &d);
        if (Usage_DayFromYMD(y, m, d) != day) { CHECK(!"round trip"); break; }
    }
    Usage_YMDFromDay(20797, &y, &m, &d);
    CHECK(y == 2026 && m == 12 && d == 10);

    /* adding and summing */
    int32_t today = Usage_DayFromYMD(2026, 12, 10);
    Usage_Add(&a, today, 100, 10);
    Usage_Add(&a, today, 50, 5);
    Usage_Add(&a, today - 1, 1000, 100);
    Usage_Add(&a, today - 6, 7, 0);
    Usage_Add(&a, today - 7, 99999, 99999);            /* outside "last 7 days" */
    CHECK(a.n == 4);
    CHECK(a.d[0].day == today - 7 && a.d[3].day == today);   /* kept in date order */
    Usage_GetDay(&a, today, &dn, &up);
    CHECK(dn == 150 && up == 15);
    Usage_GetDay(&a, today - 2, &dn, &up);
    CHECK(dn == 0 && up == 0);
    Usage_Sum(&a, today - 6, today, &dn, &up);
    CHECK(dn == 1157 && up == 115);
    Usage_Add(&a, today, UINT64_MAX, 0);          /* saturates, no wrap */
    Usage_GetDay(&a, today, &dn, &up);
    CHECK(dn == UINT64_MAX);

    /* old days are dropped; the newest day decides */
    Usage_Clear(&b);
    for (int i = 0; i < USAGE_KEEP_DAYS + 50; i++) Usage_Add(&b, 1000 + i, 1, 2);
    CHECK(b.n == USAGE_KEEP_DAYS);
    CHECK(b.d[0].day == 1000 + 50 && b.d[b.n - 1].day == 1000 + USAGE_KEEP_DAYS + 49);
    Usage_Add(&b, 1000, 5, 5);                         /* far older than the kept range */
    CHECK(b.n == USAGE_KEEP_DAYS && b.d[0].day == 1050);
    Usage_Add(&b, 1000 + USAGE_KEEP_DAYS + 49 + 30, 1, 1);  /* a jump ahead drops 30 old days */
    CHECK(b.d[0].day == 1080 && b.d[b.n - 1].day == 1000 + USAGE_KEEP_DAYS + 79);

    /* replacing a day's totals (today is re-read from Windows every minute) */
    Usage_Clear(&a);
    Usage_Set(&a, today, 10, 1);
    Usage_Set(&a, today, 25, 3);                       /* replaces, does not add */
    Usage_Set(&a, today - 3, 7, 7);                    /* a missing day is added in order */
    CHECK(a.n == 2 && a.d[0].day == today - 3 && a.d[1].day == today);
    Usage_GetDay(&a, today, &dn, &up);
    CHECK(dn == 25 && up == 3);
    Usage_Sum(&a, today - 6, today, &dn, &up);
    CHECK(dn == 32 && up == 10);

    /* data limit periods */
    int32_t st, en;
    CHECK(Usage_DaysInMonth(2024, 2) == 29 && Usage_DaysInMonth(2026, 2) == 28 && Usage_DaysInMonth(2100, 2) == 28);
    CHECK(Usage_DaysInMonth(2000, 2) == 29 && Usage_DaysInMonth(2026, 4) == 30 && Usage_DaysInMonth(2026, 12) == 31);
    CHECK(Usage_LimitPeriod(LIMIT_DAILY, 0, 0, 0, today, &st, &en) == 1 && st == today && en == today + 1);
    /* monthly, resetting on the 1st: 1 Dec .. 1 Jan */
    CHECK(Usage_LimitPeriod(LIMIT_MONTHLY, 1, 0, 0, today, &st, &en) == 1);
    CHECK(st == Usage_DayFromYMD(2026, 12, 1) && en == Usage_DayFromYMD(2027, 1, 1));
    /* resetting on the 15th, today the 10th: 15 Nov .. 15 Dec */
    Usage_LimitPeriod(LIMIT_MONTHLY, 15, 0, 0, today, &st, &en);
    CHECK(st == Usage_DayFromYMD(2026, 11, 15) && en == Usage_DayFromYMD(2026, 12, 15));
    /* on the reset day itself a new period starts */
    Usage_LimitPeriod(LIMIT_MONTHLY, 10, 0, 0, today, &st, &en);
    CHECK(st == today && en == Usage_DayFromYMD(2027, 1, 10));
    /* the 31st in short months: 31 Jan, 28 Feb, 31 Mar */
    Usage_LimitPeriod(LIMIT_MONTHLY, 31, 0, 0, Usage_DayFromYMD(2026, 2, 20), &st, &en);
    CHECK(st == Usage_DayFromYMD(2026, 1, 31) && en == Usage_DayFromYMD(2026, 2, 28));
    Usage_LimitPeriod(LIMIT_MONTHLY, 31, 0, 0, Usage_DayFromYMD(2026, 2, 28), &st, &en);
    CHECK(st == Usage_DayFromYMD(2026, 2, 28) && en == Usage_DayFromYMD(2026, 3, 31));
    /* January going back to December */
    Usage_LimitPeriod(LIMIT_MONTHLY, 20, 0, 0, Usage_DayFromYMD(2027, 1, 5), &st, &en);
    CHECK(st == Usage_DayFromYMD(2026, 12, 20) && en == Usage_DayFromYMD(2027, 1, 20));
    /* a 30-day pack bought 3 days ago, and one that has run out */
    CHECK(Usage_LimitPeriod(LIMIT_PACK, 0, today - 3, 30, today, &st, &en) == 1 && st == today - 3 && en == today + 27);
    CHECK(Usage_LimitPeriod(LIMIT_PACK, 0, today - 7, 7, today, &st, &en) == 0 && en == today);
    CHECK(Usage_LimitPeriod(LIMIT_PACK, 0, today - 6, 7, today, &st, &en) == 1);   /* last day */

    if (failures) {
        printf("%d test(s) failed\n", failures);
        return 1;
    }
    printf("all usage tests passed\n");
    return 0;
}
