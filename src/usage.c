// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sk Md Jannatul Naeem
//
// Data usage per day: byte totals and date arithmetic. See usage.h.

#include "usage.h"

#include <string.h>

/* ------------------------------------------------------------------------- */
/* Calendar                                                                  */
/* ------------------------------------------------------------------------- */

/* Days since 1970-01-01 for a civil date (H. Hinnant's public-domain algorithm). */
int32_t Usage_DayFromYMD(int year, int month, int day)
{
    int y = year - (month <= 2);
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153u * (unsigned)(month > 2 ? month - 3 : month + 9) + 2u) / 5u + (unsigned)day - 1u;
    unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return (int32_t)era * 146097 + (int32_t)doe - 719468;
}

void Usage_YMDFromDay(int32_t z, int *year, int *month, int *mday)
{
    z += 719468;
    int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    unsigned mp = (5u * doy + 2u) / 153u;
    unsigned d = doy - (153u * mp + 2u) / 5u + 1u;
    unsigned m = mp < 10u ? mp + 3u : mp - 9u;
    *year = (int)((int32_t)yoe + era * 400) + (m <= 2u);
    *month = (int)m;
    *mday = (int)d;
}

int Usage_Weekday(int32_t day)
{
    int w = (int)((day + 4) % 7);          /* 1970-01-01 was a Thursday */
    return w < 0 ? w + 7 : w;
}

/* ------------------------------------------------------------------------- */
/* History                                                                   */
/* ------------------------------------------------------------------------- */

void Usage_Clear(UsageLog *log)
{
    log->n = 0;
}

static uint64_t SatAdd(uint64_t a, uint64_t b)
{
    return a > UINT64_MAX - b ? UINT64_MAX : a + b;
}

static void DropOlderThan(UsageLog *log, int32_t firstKept)
{
    int drop = 0;
    while (drop < log->n && log->d[drop].day < firstKept) drop++;
    if (drop) {
        memmove(log->d, log->d + drop, (size_t)(log->n - drop) * sizeof(log->d[0]));
        log->n -= drop;
    }
}

void Usage_Add(UsageLog *log, int32_t day, uint64_t down, uint64_t up)
{
    /* the newest day is almost always the one being added, so search from the end */
    int i = log->n - 1;
    while (i >= 0 && log->d[i].day > day) i--;
    if (i >= 0 && log->d[i].day == day) {
        log->d[i].down = SatAdd(log->d[i].down, down);
        log->d[i].up   = SatAdd(log->d[i].up, up);
        return;
    }

    int32_t newest = log->n && log->d[log->n - 1].day > day ? log->d[log->n - 1].day : day;
    int32_t firstKept = newest - (USAGE_KEEP_DAYS - 1);
    if (day < firstKept) return;                      /* too old to keep */
    DropOlderThan(log, firstKept);

    int at = 0;                                       /* insert in date order */
    while (at < log->n && log->d[at].day < day) at++;
    if (log->n == USAGE_KEEP_DAYS) return;            /* cannot happen after DropOlderThan */
    memmove(log->d + at + 1, log->d + at, (size_t)(log->n - at) * sizeof(log->d[0]));
    log->d[at].day = day;
    log->d[at].down = down;
    log->d[at].up = up;
    log->n++;
}

void Usage_Set(UsageLog *log, int32_t day, uint64_t down, uint64_t up)
{
    for (int i = log->n - 1; i >= 0; i--)
        if (log->d[i].day == day) { log->d[i].down = down; log->d[i].up = up; return; }
    Usage_Add(log, day, down, up);
}

void Usage_GetDay(const UsageLog *log, int32_t day, uint64_t *down, uint64_t *up)
{
    Usage_Sum(log, day, day, down, up);
}

void Usage_Sum(const UsageLog *log, int32_t first, int32_t last, uint64_t *down, uint64_t *up)
{
    uint64_t d = 0, u = 0;
    for (int i = 0; i < log->n; i++) {
        if (log->d[i].day < first || log->d[i].day > last) continue;
        d = SatAdd(d, log->d[i].down);
        u = SatAdd(u, log->d[i].up);
    }
    *down = d;
    *up = u;
}
