// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sk Md Jannatul Naeem
//
// Data usage per calendar day (bytes downloaded and uploaded), as the app
// keeps it in memory after reading Windows' own records (see sysusage.h).
// Plain C with no Windows calls, so the unit tests can run anywhere.

#pragma once
#include <stddef.h>
#include <stdint.h>

#define USAGE_KEEP_DAYS 64       /* days kept in memory (Windows answers for the last 60) */

typedef struct {
    int32_t  day;                /* local calendar date, as days since 1970-01-01 */
    uint64_t down, up;           /* bytes */
} UsageDay;

typedef struct {
    UsageDay d[USAGE_KEEP_DAYS]; /* oldest first, one entry per day */
    int      n;
} UsageLog;

/* Calendar helpers (proleptic Gregorian). */
int32_t Usage_DayFromYMD(int year, int month, int day);
void    Usage_YMDFromDay(int32_t day, int *year, int *month, int *mday);
int     Usage_Weekday(int32_t day);            /* 0 = Sunday ... 6 = Saturday */

void Usage_Clear(UsageLog *log);
/* Add bytes to a day. Days older than USAGE_KEEP_DAYS before the newest are dropped. */
void Usage_Add(UsageLog *log, int32_t day, uint64_t down, uint64_t up);
/* Replace a day's totals (adds the day if it is missing). */
void Usage_Set(UsageLog *log, int32_t day, uint64_t down, uint64_t up);
/* Totals for one day (0 if nothing was counted). */
void Usage_GetDay(const UsageLog *log, int32_t day, uint64_t *down, uint64_t *up);
/* Totals for the days first..last, both included. */
void Usage_Sum(const UsageLog *log, int32_t first, int32_t last, uint64_t *down, uint64_t *up);

/* ---- Data limits ---------------------------------------------------------- */

enum { LIMIT_NONE, LIMIT_DAILY, LIMIT_MONTHLY, LIMIT_PACK };

int Usage_DaysInMonth(int year, int month);

/* The period a data limit counts over, as day numbers: *start is its first day and
   *end the day after its last. Monthly limits restart on resetDay (1-31; in shorter
   months, on the last day). A pack runs packDays from packStart. Returns 1 while the
   period is running, 0 when a pack has ended (or has not started yet). */
int Usage_LimitPeriod(int kind, int resetDay, int32_t packStart, int packDays, int32_t today,
                      int32_t *start, int32_t *end);
