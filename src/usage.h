// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sk Md Jannatul Naeem
//
// Data usage history: how many bytes were downloaded and uploaded on each
// calendar day while the app was running. Plain C with no Windows calls, so
// the unit tests can run anywhere. The app saves the history as a small CSV
// file on this PC; nothing is sent anywhere.

#pragma once
#include <stddef.h>
#include <stdint.h>

#define USAGE_KEEP_DAYS 400      /* history kept: a little over a year */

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
/* Totals for one day (0 if nothing was counted). */
void Usage_GetDay(const UsageLog *log, int32_t day, uint64_t *down, uint64_t *up);
/* Totals for the days first..last, both included. */
void Usage_Sum(const UsageLog *log, int32_t first, int32_t last, uint64_t *down, uint64_t *up);

/* The history as CSV text ("date,download_bytes,upload_bytes"). Writes at most
   cap bytes including the final NUL and returns the full length (like snprintf). */
size_t Usage_Format(const UsageLog *log, char *buf, size_t cap);
/* Read CSV text written by Usage_Format; bad lines are skipped. Returns the days read. */
int Usage_Parse(UsageLog *log, const char *text, size_t len);
