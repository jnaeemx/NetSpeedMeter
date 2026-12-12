// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sk Md Jannatul Naeem
//
// Reads the data usage that Windows itself records for each network (the
// numbers behind Settings > Network & internet > Data usage), through the
// Windows Runtime API ConnectionProfile.GetNetworkUsageAsync. Nothing is
// stored or sent; the app only reads these totals to show them.

#pragma once
#include <windows.h>
#include <stdint.h>

#define SYS_DAYS     30      /* full history: the 30 days before today */
#define SYS_MAX_NETS 24

typedef struct {
    wchar_t  name[64];       /* network name, e.g. the Wi-Fi name */
    uint64_t down, up;       /* last 30 days, today included */
} SysNetTotal;

/* A data limit to measure: bytes used on one network (or all) from a day on. */
typedef struct {
    int      active;
    int32_t  startDay, endDay;  /* day numbers: first day, and the day after the last */
    wchar_t  net[64];        /* network name; empty = all networks */
} SysLimit;

typedef struct {
    HRESULT  hr;             /* S_OK, or why Windows' records could not be read */
    int      full;           /* history and networks filled in, not only today */
    int32_t  today;          /* day number (see usage.h) the numbers belong to */
    uint64_t todayDown, todayUp;
    int32_t  firstDay;       /* full: day number of dayDown[0] (today - SYS_DAYS) */
    uint64_t dayDown[SYS_DAYS], dayUp[SYS_DAYS];
    int      profiles;       /* networks Windows knows about */
    int      leftOut;        /* virtual adapters (VPN, WSL, Hyper-V) not counted, to avoid counting twice */
    int      failedStep;     /* where hr came from: 1 activation, 2 profile list, 3 profile interface,
                                4 usage request, 5 Windows' answer, 6 reading the answer */
    int      netCount;       /* full: networks with any use, most used first */
    SysNetTotal nets[SYS_MAX_NETS];
    SysLimit limit;          /* what was asked for */
    int      limitRead;      /* the limit's use below was read */
    uint64_t limitDown, limitUp;
} SysUsage;

/* Fills *out (zero it first; set out->limit to also measure a data limit). Blocking:
   call it on a worker thread after RoInitialize(RO_INIT_MULTITHREADED). Returns out->hr. */
HRESULT SysUsage_Query(SysUsage *out, int full);
