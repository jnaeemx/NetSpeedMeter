/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 */
/* Unit tests for the data usage history. Runs on any OS:
 *   cc -std=c11 -Isrc tests/test_usage.c src/usage.c -o test_usage && ./test_usage
 */
#include <stdio.h>
#include <stdlib.h>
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

    /* CSV round trip */
    Usage_Clear(&a);
    Usage_Add(&a, today, 1234567890123ULL, 42);
    Usage_Add(&a, today - 31, 0, 7);
    Usage_Add(&a, Usage_DayFromYMD(2026, 3, 1), 18446744073709551615ULL, 1);
    char buf[512];
    size_t need = Usage_Format(&a, buf, sizeof(buf));
    CHECK(need < sizeof(buf) && strlen(buf) == need);
    CHECK(strstr(buf, "date,download_bytes,upload_bytes\r\n") != NULL);
    CHECK(strstr(buf, "2026-12-10,1234567890123,42\r\n") != NULL);
    CHECK(strstr(buf, "2026-03-01,18446744073709551615,1\r\n") != NULL);
    Usage_Clear(&b);
    CHECK(Usage_Parse(&b, buf, need) == 3);
    CHECK(b.n == 3 && memcmp(a.d, b.d, sizeof(a.d[0]) * 3) == 0);

    /* a small buffer is never overrun, and the needed length is reported */
    char small[16];
    memset(small, 'x', sizeof(small));
    CHECK(Usage_Format(&a, small, sizeof(small)) == need);
    CHECK(small[15] == 0 && strlen(small) == 15);

    /* bad lines are skipped */
    const char *messy =
        "date,download_bytes,upload_bytes\n"
        "2026-12-09,10,20\n"              /* fine, LF only */
        "2026-02-31,1,1\r\n"              /* no such date */
        "2026-12-08,99999999999999999999,1\r\n"   /* overflow */
        "2026-12-07,5\r\n"                /* missing column */
        "2026-12-06,5,6,7\r\n"            /* extra column */
        "garbage\r\n"
        "1969-12-31,1,1\r\n"              /* before 1970 */
        "2026-12-05, 1,1\r\n"             /* space */
        "2026-12-04,3,4";                 /* last line without a newline */
    Usage_Clear(&b);
    CHECK(Usage_Parse(&b, messy, strlen(messy)) == 2);
    Usage_GetDay(&b, Usage_DayFromYMD(2026, 12, 9), &dn, &up);
    CHECK(dn == 10 && up == 20);
    Usage_GetDay(&b, Usage_DayFromYMD(2026, 12, 4), &dn, &up);
    CHECK(dn == 3 && up == 4);
    CHECK(Usage_Parse(&b, "", 0) == 0);

    /* the largest history fits the buffer size the app uses */
    Usage_Clear(&b);
    for (int i = 0; i < USAGE_KEEP_DAYS; i++) Usage_Add(&b, today - i, UINT64_MAX, UINT64_MAX);
    char *big = malloc(32768);
    CHECK(big && Usage_Format(&b, big, 32768) < 32768);
    free(big);

    if (failures) {
        printf("%d test(s) failed\n", failures);
        return 1;
    }
    printf("all usage tests passed\n");
    return 0;
}
