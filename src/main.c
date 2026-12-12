/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 */
/*
 * Net Speed Meter — a tiny always-on download/upload speed widget for Windows 10/11.
 *
 * - Floating, draggable widget (always on top, can sit on the taskbar)
 * - Tray icon with live speeds and session totals in its tooltip
 * - Optional data usage from Windows' own records (today, last 7 days) and a 30-day window
 * - Data limit for a data pack or plan: what's left on the widget, warnings at 80% and 100%
 * - Starts with Windows (toggle in the menu)
 * - Settings saved in HKCU\Software\NetSpeedMeter
 *
 * - Optional update check and one-click (or automatic) updates from this
 *   project's GitHub releases, with SHA-256 and version verification
 *
 * Build: see scripts/build.sh (MinGW-w64 on Linux, WSL or MSYS2).
 * Author: Sk Md Jannatul Naeem
 * License: MIT (see LICENSE).
 */
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif

#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <roapi.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "resource.h"
#include "version.h"
#include "update.h"
#include "usage.h"
#include "sysusage.h"
#include "taskbar.h"

#define APP_NAME     L"Net Speed Meter"
#define APP_VERSION  APP_VERSION_DISPLAY_W   /* what people see, e.g. "1.2" */
#define APP_AUTHOR   L"Sk Md Jannatul Naeem"
#define APP_KEY      L"Software\\NetSpeedMeter"
#define RUN_KEY      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define APPROVED_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run"
#define RUN_VALUE    L"NetSpeedMeter"
#define WND_CLASS    L"NetSpeedMeterWidget"
#define USAGE_CLASS  L"NetSpeedMeterUsage"
#define MUTEX_NAME   L"Local\\NetSpeedMeter.SingleInstance"

#define ARROW_DN     L"\x2193"
#define ARROW_UP     L"\x2191"

#define WM_TRAYICON  (WM_APP + 1)
#define WM_APP_SHOW  (WM_APP + 2)
#define WM_APP_UPDATE (WM_APP + 3)
#define WM_APP_DOWNLOAD (WM_APP + 4)
#define WM_APP_USAGE (WM_APP + 5)   /* lParam: SysUsage* from the worker thread (freed by the receiver) */
#define WM_APP_TASKBAR (WM_APP + 6) /* lParam: TaskbarItems* from taskbar.c (freed by the receiver) */
#define TIMER_SAMPLE 1
#define TIMER_GUARD  2
#define TIMER_UPDATE 3
#define TIMER_CLEANUP 4
#define TIMER_GUARD_FAST 5   /* every 15 ms for a moment after the foreground window changes */
#define USAGE_TODAY_MS  (60 * 1000)        /* re-read today's data usage from Windows */
#define USAGE_FULL_MS   (10 * 60 * 1000)   /* re-read the last 30 days and the networks */
#define UPDATE_FIRST_DELAY_MS   (60 * 1000)
#define UPDATE_INTERVAL_MS      (24 * 60 * 60 * 1000)
#define TRAY_ID      1
#define MAX_IF       128
#define MAX_MENU_IF  32

enum {
    IDM_SHOW = 100, IDM_TOPMOST, IDM_LOCK, IDM_FULLSCREEN, IDM_STARTUP,
    IDM_UNIT_BYTES, IDM_UNIT_BITS,
    IDM_SIZE_S, IDM_SIZE_M, IDM_SIZE_L,
    IDM_LAYOUT_2, IDM_LAYOUT_1,
    IDM_THEME_AUTO, IDM_THEME_DARK, IDM_THEME_LIGHT,
    IDM_TASKBAR, IDM_RESETPOS, IDM_RESETTOTALS, IDM_ABOUT, IDM_EXIT,
    IDM_UPDATE_INSTALL, IDM_UPDATE_CHECK, IDM_UPDATE_AUTO, IDM_UPDATE_AUTOINSTALL, IDM_WHATSNEW, IDM_WEBSITE,
    IDM_USAGE_SHOW, IDM_USAGE_STATS, IDM_USAGE_WINDOWS,
    IDM_USAGE_LIMIT = 150,           /* fixed: tests/windows_check.ps1 opens the dialog with it */
    IDM_TASKBAR_ON = 151,            /* fixed: the Windows check puts the widget on the taskbar with it */
    IDM_CHECK_NOW = 152,             /* fixed: the same as Updates > Check for updates, for the Windows check */
    IDM_OPACITY_BASE = 200,           /* 200 + percent/10 */
    IDM_ADAPTER_AUTO = 300,
    IDM_ADAPTER_BASE = 301            /* 301 .. 301+MAX_MENU_IF */
};

/* ------------------------------------------------------------------------- */
/* Settings                                                                  */
/* ------------------------------------------------------------------------- */

enum { DOCK_NONE, DOCK_TRAY, DOCK_START };
#define DOCK_GAP 6           /* usual distance from the tray, 96-DPI pixels */

typedef struct {
    int x, y, hasPos;
    int topMost, locked, showWidget, hideFullscreen;
    int bits;       /* 0 = bytes (KB/s), 1 = bits (Mbps) */
    int size;       /* 0 small, 1 medium, 2 large */
    int oneLine;    /* 0 = two rows, 1 = single row */
    int theme;      /* 0 auto, 1 dark, 2 light */
    int opacity;    /* 30..100 */
    ULONG64 adapter;/* 0 = all adapters, otherwise interface LUID */
    int autoUpdate; /* daily update check */
    wchar_t notifiedTag[64]; /* last release we showed a notification for */
    int autoInstall;         /* install updates found by the daily check without asking */
    wchar_t autoFailedTag[64]; /* release whose automatic install failed (not retried automatically) */
    int showUsage;           /* data usage (today, last 7 days) on the widget; off unless turned on */
    int limitKind;           /* LIMIT_NONE, _DAILY, _MONTHLY or _PACK (usage.h) */
    DWORD limitMB;           /* the limit, in MB (1024 x 1024 bytes) */
    int limitDay;            /* monthly: the day of the month it restarts */
    int limitStart, limitDays; /* pack: first day (day number) and how many days it lasts */
    wchar_t limitNet[64];    /* network it applies to; empty = all networks */
    int limitWarn;           /* warn at 80% and 100% */
    int limitAlertStart;     /* period (its first day) the warnings below were given for */
    int limitAlertLevel;     /* 0, 80 or 100: the last warning given in that period */
    int dock;                /* DOCK_NONE, or on the taskbar: DOCK_TRAY (next to the tray) or DOCK_START */
    int dockGap;             /* docked: distance from the tray (or the start of the taskbar), 96-DPI pixels */
} Settings;

static BOOL g_installerChoice;   /* set when the installer recorded the user's choices */
/* Automatic updates are on by default (installer users choose on the components page). */
static Settings g_s = { 0, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 100, 0, 1, L"", 1, L"", 0,
                        LIMIT_NONE, 0, 1, 0, 30, L"", 1, 0, 0, DOCK_NONE, DOCK_GAP };
#define SETTINGS_VERSION 2   /* 2 = v1.3: automatic updates on by default */
static DWORD g_settingsVersion;

static DWORD RegReadDword(HKEY k, const wchar_t *name, DWORD def)
{
    DWORD v = 0, sz = sizeof(v), type = 0;
    if (RegQueryValueExW(k, name, NULL, &type, (BYTE *)&v, &sz) == ERROR_SUCCESS && type == REG_DWORD)
        return v;
    return def;
}

static ULONG64 RegReadQword(HKEY k, const wchar_t *name, ULONG64 def)
{
    ULONG64 v = 0; DWORD sz = sizeof(v), type = 0;
    if (RegQueryValueExW(k, name, NULL, &type, (BYTE *)&v, &sz) == ERROR_SUCCESS && type == REG_QWORD)
        return v;
    return def;
}

static void RegWriteDword(HKEY k, const wchar_t *name, DWORD v)
{
    RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
}

static void RegReadString(HKEY k, const wchar_t *name, wchar_t *out, DWORD chars)
{
    DWORD type = 0, bytes = (chars - 1) * sizeof(wchar_t);
    out[0] = 0;
    if (RegQueryValueExW(k, name, NULL, &type, (BYTE *)out, &bytes) != ERROR_SUCCESS || type != REG_SZ)
        out[0] = 0;
    else
        out[bytes / sizeof(wchar_t)] = 0;
}

/* Returns FALSE on the very first run (no settings saved yet). */
static BOOL LoadSettings(void)
{
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, APP_KEY, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS)
        return FALSE;
    BOOL initialized = RegReadDword(k, L"Initialized", 0) != 0;
    g_s.hasPos         = (int)RegReadDword(k, L"HasPos", 0);
    g_s.x              = (int)RegReadDword(k, L"X", 0);
    g_s.y              = (int)RegReadDword(k, L"Y", 0);
    g_s.topMost        = (int)RegReadDword(k, L"TopMost", 1);
    g_s.locked         = (int)RegReadDword(k, L"Locked", 0);
    g_s.showWidget     = (int)RegReadDword(k, L"ShowWidget", 1);
    g_s.hideFullscreen = (int)RegReadDword(k, L"HideFullscreen", 1);
    g_s.bits           = (int)RegReadDword(k, L"Bits", 0);
    g_s.size           = (int)RegReadDword(k, L"Size", 1);
    g_s.oneLine        = (int)RegReadDword(k, L"OneLine", 0);
    g_s.theme          = (int)RegReadDword(k, L"Theme", 0);
    g_s.opacity        = (int)RegReadDword(k, L"Opacity", 100);
    g_s.adapter        = RegReadQword(k, L"Adapter", 0);
    g_s.autoUpdate     = (int)RegReadDword(k, L"AutoUpdate", 1);
    g_installerChoice  = RegReadDword(k, L"InstallerSetup", 0) != 0;
    RegReadString(k, L"UpdateNotified", g_s.notifiedTag, ARRAYSIZE(g_s.notifiedTag));
    g_s.autoInstall    = (int)RegReadDword(k, L"AutoInstall", 1);
    g_settingsVersion  = RegReadDword(k, L"SettingsVersion", 0);
    RegReadString(k, L"AutoInstallFailed", g_s.autoFailedTag, ARRAYSIZE(g_s.autoFailedTag));
    DWORD showUsage    = RegReadDword(k, L"ShowUsage", 2);
    if (showUsage == 2)  /* v1.4.0 had "count" and "show" switches */
        showUsage = RegReadDword(k, L"UsageTrack", 0) && RegReadDword(k, L"UsageShow", 1);
    g_s.showUsage      = showUsage != 0;
    g_s.limitKind      = (int)RegReadDword(k, L"LimitKind", LIMIT_NONE);
    g_s.limitMB        = RegReadDword(k, L"LimitMB", 0);
    g_s.limitDay       = (int)RegReadDword(k, L"LimitDay", 1);
    g_s.limitStart     = (int)RegReadDword(k, L"LimitStart", 0);
    g_s.limitDays      = (int)RegReadDword(k, L"LimitDays", 30);
    RegReadString(k, L"LimitNetwork", g_s.limitNet, ARRAYSIZE(g_s.limitNet));
    g_s.limitWarn      = RegReadDword(k, L"LimitWarn", 1) != 0;
    g_s.limitAlertStart = (int)RegReadDword(k, L"LimitAlertStart", 0);
    g_s.limitAlertLevel = (int)RegReadDword(k, L"LimitAlertLevel", 0);
    if (g_s.limitKind < LIMIT_NONE || g_s.limitKind > LIMIT_PACK || !g_s.limitMB) g_s.limitKind = LIMIT_NONE;
    if (g_s.limitDay < 1 || g_s.limitDay > 31) g_s.limitDay = 1;
    if (g_s.limitDays < 1 || g_s.limitDays > 60) g_s.limitDays = 30;
    g_s.dock           = (int)RegReadDword(k, L"Dock", DOCK_NONE);
    g_s.dockGap        = (int)RegReadDword(k, L"DockGap", DOCK_GAP);
    if (g_s.dock < DOCK_NONE || g_s.dock > DOCK_START) g_s.dock = DOCK_NONE;
    if (g_s.dockGap < 0 || g_s.dockGap > 8000) g_s.dockGap = DOCK_GAP;
    RegCloseKey(k);
    if (g_s.size < 0 || g_s.size > 2) g_s.size = 1;
    if (g_s.theme < 0 || g_s.theme > 2) g_s.theme = 0;
    if (g_s.opacity < 40 || g_s.opacity > 100) g_s.opacity = 100;   /* the menu offers 40-100 % */
    return initialized;
}

static void SaveSettings(void)
{
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, APP_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS)
        return;
    RegWriteDword(k, L"Initialized", 1);
    RegWriteDword(k, L"SettingsVersion", SETTINGS_VERSION);
    RegWriteDword(k, L"HasPos", (DWORD)g_s.hasPos);
    RegWriteDword(k, L"X", (DWORD)g_s.x);
    RegWriteDword(k, L"Y", (DWORD)g_s.y);
    RegWriteDword(k, L"TopMost", (DWORD)g_s.topMost);
    RegWriteDword(k, L"Locked", (DWORD)g_s.locked);
    RegWriteDword(k, L"ShowWidget", (DWORD)g_s.showWidget);
    RegWriteDword(k, L"HideFullscreen", (DWORD)g_s.hideFullscreen);
    RegWriteDword(k, L"Bits", (DWORD)g_s.bits);
    RegWriteDword(k, L"Size", (DWORD)g_s.size);
    RegWriteDword(k, L"OneLine", (DWORD)g_s.oneLine);
    RegWriteDword(k, L"Theme", (DWORD)g_s.theme);
    RegWriteDword(k, L"Opacity", (DWORD)g_s.opacity);
    RegSetValueExW(k, L"Adapter", 0, REG_QWORD, (const BYTE *)&g_s.adapter, sizeof(g_s.adapter));
    RegWriteDword(k, L"AutoUpdate", (DWORD)g_s.autoUpdate);
    RegSetValueExW(k, L"UpdateNotified", 0, REG_SZ, (const BYTE *)g_s.notifiedTag,
                   (DWORD)((wcslen(g_s.notifiedTag) + 1) * sizeof(wchar_t)));
    RegWriteDword(k, L"AutoInstall", (DWORD)g_s.autoInstall);
    RegSetValueExW(k, L"AutoInstallFailed", 0, REG_SZ, (const BYTE *)g_s.autoFailedTag,
                   (DWORD)((wcslen(g_s.autoFailedTag) + 1) * sizeof(wchar_t)));
    RegWriteDword(k, L"ShowUsage", (DWORD)g_s.showUsage);
    RegWriteDword(k, L"LimitKind", (DWORD)g_s.limitKind);
    RegWriteDword(k, L"LimitMB", g_s.limitMB);
    RegWriteDword(k, L"LimitDay", (DWORD)g_s.limitDay);
    RegWriteDword(k, L"LimitStart", (DWORD)g_s.limitStart);
    RegWriteDword(k, L"LimitDays", (DWORD)g_s.limitDays);
    RegSetValueExW(k, L"LimitNetwork", 0, REG_SZ, (const BYTE *)g_s.limitNet,
                   (DWORD)((wcslen(g_s.limitNet) + 1) * sizeof(wchar_t)));
    RegWriteDword(k, L"LimitWarn", (DWORD)g_s.limitWarn);
    RegWriteDword(k, L"LimitAlertStart", (DWORD)g_s.limitAlertStart);
    RegWriteDword(k, L"LimitAlertLevel", (DWORD)g_s.limitAlertLevel);
    RegWriteDword(k, L"Dock", (DWORD)g_s.dock);
    RegWriteDword(k, L"DockGap", (DWORD)g_s.dockGap);
    RegDeleteValueW(k, L"UsageTrack");
    RegDeleteValueW(k, L"UsageShow");
    RegCloseKey(k);
}

/* ------------------------------------------------------------------------- */
/* Start with Windows                                                        */
/* ------------------------------------------------------------------------- */

static void WriteRunValue(void)
{
    HKEY k;
    wchar_t path[MAX_PATH], cmd[MAX_PATH + 3];
    DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    cmd[0] = L'"';
    wcscpy(cmd + 1, path);
    wcscat(cmd, L"\"");
    if (RegCreateKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) == ERROR_SUCCESS) {
        RegSetValueExW(k, RUN_VALUE, 0, REG_SZ, (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
}

static BOOL RunValueExists(void)
{
    HKEY k; BOOL r = FALSE;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_QUERY_VALUE, &k) == ERROR_SUCCESS) {
        r = RegQueryValueExW(k, RUN_VALUE, NULL, NULL, NULL, NULL) == ERROR_SUCCESS;
        RegCloseKey(k);
    }
    return r;
}

/* Settings > Apps > Startup (and Task Manager) can switch an entry off without deleting it. */
static BOOL DisabledInStartupApps(void)
{
    HKEY k; BYTE data[16]; DWORD sz = sizeof(data); BOOL off = FALSE;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, APPROVED_KEY, 0, KEY_QUERY_VALUE, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExW(k, RUN_VALUE, NULL, NULL, data, &sz) == ERROR_SUCCESS && sz >= 1)
            off = (data[0] & 1) != 0;
        RegCloseKey(k);
    }
    return off;
}

static BOOL StartupEnabled(void) { return RunValueExists() && !DisabledInStartupApps(); }

static void SetStartup(BOOL on)
{
    HKEY k;
    if (on) {
        WriteRunValue();
    } else if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        RegDeleteValueW(k, RUN_VALUE);
        RegCloseKey(k);
    }
    /* clear any "disabled" flag so the menu choice is what counts */
    if (RegOpenKeyExW(HKEY_CURRENT_USER, APPROVED_KEY, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        RegDeleteValueW(k, RUN_VALUE);
        RegCloseKey(k);
    }
}

/* ------------------------------------------------------------------------- */
/* Network sampling                                                          */
/* ------------------------------------------------------------------------- */

typedef struct { ULONG64 luid, in, out; } IfSample;

static IfSample      g_prev[MAX_IF];
static int           g_prevCount;
static BOOL          g_havePrev;
static LARGE_INTEGER g_prevTime, g_freq;
static double        g_down, g_up;            /* bytes per second */
static ULONG64       g_totalDown, g_totalUp;  /* this session */

/* data usage, as read from Windows' own records (see sysusage.c) */
enum { USAGE_UNREAD, USAGE_READ, USAGE_UNAVAILABLE };
static UsageLog      g_usage;                   /* bytes per day, last 31 days */
static int           g_usageState;
static HRESULT       g_usageHr;                 /* why the records could not be read */
static int32_t       g_usageDay;                /* the day the history was read on */
static SysNetTotal   g_nets[SYS_MAX_NETS];      /* last 30 days by network */
static int           g_netCount;
static int           g_netsLeftOut;             /* virtual adapters not counted (VPN, WSL, Hyper-V) */
static volatile LONG g_usageBusy;               /* a worker thread is reading */
static BOOL          g_limitRead;               /* g_limitUsed is known for the current limit */
static ULONG64       g_limitUsed;               /* bytes used in the limit's current period */
static int32_t       g_limitReadStart;          /* the period g_limitUsed belongs to */
static DWORD         g_usageFullTick, g_usageTodayTick;

/* Today's local calendar date as a day number (see usage.h). */
static int32_t Today(void)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return Usage_DayFromYMD(st.wYear, st.wMonth, st.wDay);
}

static BOOL IsPhysical(const MIB_IF_ROW2 *r)
{
    return r->Type != IF_TYPE_SOFTWARE_LOOPBACK &&
           r->InterfaceAndOperStatusFlags.HardwareInterface &&
           !r->InterfaceAndOperStatusFlags.FilterInterface;
}

static BOOL IsUp(const MIB_IF_ROW2 *r) { return r->OperStatus == IfOperStatusUp; }

static void Sample(void)
{
    PMIB_IF_TABLE2 t = NULL;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double dt = (double)(now.QuadPart - g_prevTime.QuadPart) / (double)g_freq.QuadPart;
    if (g_havePrev && dt < 0.25) return;
    if (GetIfTable2(&t) != NO_ERROR || !t) return;

    BOOL selectedPresent = FALSE, anyPhysicalUp = FALSE;
    for (ULONG i = 0; i < t->NumEntries; i++) {
        const MIB_IF_ROW2 *r = &t->Table[i];
        if (g_s.adapter && r->InterfaceLuid.Value == g_s.adapter) selectedPresent = TRUE;
        if (IsPhysical(r) && IsUp(r)) anyPhysicalUp = TRUE;
    }

    IfSample cur[MAX_IF] = { { 0, 0, 0 } };
    int n = 0;
    for (ULONG i = 0; i < t->NumEntries && n < MAX_IF; i++) {
        const MIB_IF_ROW2 *r = &t->Table[i];
        BOOL take;
        if (selectedPresent)
            take = r->InterfaceLuid.Value == g_s.adapter;
        else if (anyPhysicalUp)
            take = IsPhysical(r) && IsUp(r);
        else /* no physical adapter reported (e.g. unusual drivers): count every real interface */
            take = IsUp(r) && r->Type != IF_TYPE_SOFTWARE_LOOPBACK && r->Type != IF_TYPE_TUNNEL &&
                   !r->InterfaceAndOperStatusFlags.FilterInterface;
        if (take) {
            cur[n].luid = r->InterfaceLuid.Value;
            cur[n].in   = r->InOctets;
            cur[n].out  = r->OutOctets;
            n++;
        }
    }
    FreeMibTable(t);

    /* per-interface deltas, so adapters connecting/disconnecting never cause spikes */
    ULONG64 dIn = 0, dOut = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < g_prevCount; j++) {
            if (g_prev[j].luid != cur[i].luid) continue;
            if (cur[i].in  >= g_prev[j].in)  dIn  += cur[i].in  - g_prev[j].in;
            if (cur[i].out >= g_prev[j].out) dOut += cur[i].out - g_prev[j].out;
            break;
        }
    }
    if (g_havePrev && dt > 0) {
        g_down = (double)dIn / dt;
        g_up   = (double)dOut / dt;
        g_totalDown += dIn;
        g_totalUp   += dOut;
    }
    memcpy(g_prev, cur, (size_t)n * sizeof(cur[0]));
    g_prevCount = n;
    g_prevTime  = now;
    g_havePrev  = TRUE;
}

/* ------------------------------------------------------------------------- */
/* Formatting                                                                */
/* ------------------------------------------------------------------------- */

static void fmtw(wchar_t *buf, size_t n, const wchar_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, n, fmt, ap);
    va_end(ap);
    buf[n - 1] = 0;
}

static void FormatRate(double bytesPerSec, wchar_t *num, size_t n, const wchar_t **unit)
{
    static const wchar_t *byteUnits[] = { L"KB/s", L"MB/s", L"GB/s", L"TB/s" };
    static const wchar_t *bitUnits[]  = { L"Kbps", L"Mbps", L"Gbps", L"Tbps" };
    double v;
    int i = 0;
    if (g_s.bits) {
        v = bytesPerSec * 8.0 / 1000.0;
        while (v >= 999.5 && i < 3) { v /= 1000.0; i++; }
        *unit = bitUnits[i];
    } else {
        v = bytesPerSec / 1024.0;
        while (v >= 999.5 && i < 3) { v /= 1024.0; i++; }
        *unit = byteUnits[i];
    }
    if (i == 0)
        fmtw(num, n, v < 99.95 ? L"%.1f" : L"%.0f", v);
    else
        fmtw(num, n, v < 9.995 ? L"%.2f" : v < 99.95 ? L"%.1f" : L"%.0f", v);
}

static void FormatBytes(ULONG64 b, wchar_t *out, size_t n)
{
    static const wchar_t *u[] = { L"B", L"KB", L"MB", L"GB", L"TB" };
    double v = (double)b;
    int i = 0;
    while (v >= 1024.0 && i < 4) { v /= 1024.0; i++; }
    if (i == 0) fmtw(out, n, L"%.0f %ls", v, u[i]);
    else        fmtw(out, n, L"%.1f %ls", v, u[i]);
}

/* A data amount for the widget and the statistics: number and unit kept apart,
   at most 3 significant digits ("512 KB", "9.87 MB", "45.6 GB", "1.02 TB"). */
static void FormatAmount(ULONG64 b, wchar_t *num, size_t n, const wchar_t **unit)
{
    static const wchar_t *u[] = { L"KB", L"MB", L"GB", L"TB" };
    double v = (double)b / 1024.0;
    int i = 0;
    while (v >= 999.5 && i < 3) { v /= 1024.0; i++; }
    *unit = u[i];
    if (i == 0) fmtw(num, n, L"%.0f", v);
    else        fmtw(num, n, v < 9.995 ? L"%.2f" : v < 99.95 ? L"%.1f" : L"%.0f", v);
}

static void FormatAmountText(ULONG64 b, wchar_t *out, size_t n)
{
    wchar_t num[32];
    const wchar_t *unit;
    FormatAmount(b, num, 32, &unit);
    fmtw(out, n, L"%ls %ls", num, unit);
}

/* ------------------------------------------------------------------------- */
/* Data usage: read from Windows on a worker thread                          */
/* ------------------------------------------------------------------------- */

static HWND g_hwnd;                    /* the widget window (declared again below) */

/* param: a SysUsage from RequestUsage with ->full and ->limit set; posted back when done. */
static DWORD WINAPI UsageThread(LPVOID param)
{
    SysUsage *r = (SysUsage *)param;
    if (r) {
        HRESULT ro = RoInitialize(RO_INIT_MULTITHREADED);
        SysUsage_Query(r, r->full);
        if (SUCCEEDED(ro)) RoUninitialize();
        if (!PostMessageW(g_hwnd, WM_APP_USAGE, 0, (LPARAM)r)) HeapFree(GetProcessHeap(), 0, r);
    }
    InterlockedExchange(&g_usageBusy, 0);
    return 0;
}

static BOOL LimitSet(void) { return g_s.limitKind != LIMIT_NONE && g_s.limitMB; }

/* The current period of the data limit; FALSE when a pack has run out. */
static BOOL LimitPeriod(int32_t *start, int32_t *end)
{
    return Usage_LimitPeriod(g_s.limitKind, g_s.limitDay, g_s.limitStart, g_s.limitDays, Today(), start, end) != 0;
}

static void RequestUsage(BOOL full)
{
    if (InterlockedCompareExchange(&g_usageBusy, 1, 0) != 0) return;   /* already reading */
    SysUsage *r = (SysUsage *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(SysUsage));
    if (!r) { InterlockedExchange(&g_usageBusy, 0); return; }
    r->full = full;
    if (LimitSet()) {
        r->limit.active = 1;
        LimitPeriod(&r->limit.startDay, &r->limit.endDay);
        lstrcpynW(r->limit.net, g_s.limitNet, ARRAYSIZE(r->limit.net));
    }
    HANDLE t = CreateThread(NULL, 0, UsageThread, r, 0, NULL);
    if (t) CloseHandle(t);
    else { HeapFree(GetProcessHeap(), 0, r); InterlockedExchange(&g_usageBusy, 0); }
}

/* What the widget, tooltip and window show about the data limit. */
typedef struct {
    BOOL     known;          /* the amount used is known for the current period */
    BOOL     running;        /* FALSE once a pack has run out */
    ULONG64  limit, used;
    int32_t  start, end;
    int      percent;        /* used, in percent of the limit (can pass 100) */
} LimitView;

static void GetLimitView(LimitView *v)
{
    ZeroMemory(v, sizeof(*v));
    if (!LimitSet()) return;
    v->running = LimitPeriod(&v->start, &v->end);
    v->limit = (ULONG64)g_s.limitMB * 1048576ULL;
    v->known = g_limitRead && g_limitReadStart == v->start && g_usageState == USAGE_READ;
    v->used = v->known ? g_limitUsed : 0;
    v->percent = v->limit ? (int)(v->used / (v->limit / 100 ? v->limit / 100 : 1)) : 0;
}

static const wchar_t *const kMonthsShort[] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun",
                                               L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec" };

/* "resets 1 Jan", "until 9 Jan", "ended 9 Jan" or "today" */
static void LimitWhen(const LimitView *v, wchar_t *out, size_t n)
{
    int y, m, d;
    if (g_s.limitKind == LIMIT_DAILY) { fmtw(out, n, L"today"); return; }
    if (g_s.limitKind == LIMIT_MONTHLY) {
        Usage_YMDFromDay(v->end, &y, &m, &d);
        fmtw(out, n, L"resets %d %ls", d, kMonthsShort[m - 1]);
        return;
    }
    Usage_YMDFromDay(v->end - 1, &y, &m, &d);              /* a pack's last day */
    fmtw(out, n, v->running ? L"until %d %ls" : L"ended %d %ls", d, kMonthsShort[m - 1]);
}

/* Green-blue while there is plenty left, amber from 80%, red once it is used up. */
static COLORREF LimitColor(const LimitView *v, BOOL dark)
{
    if (v->percent >= 100 || !v->running) return dark ? RGB(248, 113, 113) : RGB(220, 38, 38);
    if (v->percent >= 80) return dark ? RGB(251, 191, 36) : RGB(217, 119, 6);
    return dark ? RGB(79, 142, 240) : RGB(29, 95, 214);
}

/* v1.4.0 counted usage itself in this file; Windows' records replace it. */
static void DeleteOldUsageFile(void)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH + 16];
    DWORD n = ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\NetSpeedMeter", dir, MAX_PATH);
    if (!n || n > MAX_PATH || wcschr(dir, L'%')) return;
    fmtw(path, ARRAYSIZE(path), L"%ls\\usage.csv", dir);
    DeleteFileW(path);
    RemoveDirectoryW(dir);                 /* only if empty */
}

/* ------------------------------------------------------------------------- */
/* Globals for the window                                                    */
/* ------------------------------------------------------------------------- */

static HINSTANCE       g_inst;
static HWND            g_hwnd;
static HICON           g_iconSmall, g_iconLarge;
static NOTIFYICONDATAW g_nid;
static BOOL            g_trayAdded;
static BOOL            g_firstRun;
enum { BALLOON_INFO, BALLOON_AVAILABLE, BALLOON_UPDATED, BALLOON_FAILED, BALLOON_LIMIT };
static int             g_balloonKind;        /* what clicking the current tray notification does */
static BOOL            g_manualCheckPending; /* the user asked; show the result even if an automatic check answers */
static BOOL            g_updateManual;       /* the running download was started by the user */
static char            g_updatedFrom[32];    /* set after an update, for the "Updated" notice */
static BOOL            g_announceAutoUpdate; /* tell once that updates now install automatically */
static BOOL            g_progressActive;     /* the update progress window is open */
static BOOL            g_progressHaveResult;
static WPARAM          g_progressResult;
static BOOL            g_progressPortable;
static UINT            g_msgTaskbarCreated;
static BOOL            g_systemLight;
static ULONG64         g_menuLuids[MAX_MENU_IF];
static int             g_menuLuidCount;
static HWINEVENTHOOK   g_foregroundHook;

/* layout (pixels at the current DPI) */
static UINT  g_dpi = 96;
static HFONT g_font;
static int   g_w, g_h, g_padX, g_padY, g_lineStep, g_lineH;
static int   g_arrowW, g_numW, g_unitW, g_gapA, g_gapU, g_rowW, g_colGap;
static int   g_uLabelW, g_uUnitW, g_usageW, g_sepW;   /* data usage column (0 wide when off) */

static BOOL UsageOnWidget(void) { return g_s.showUsage; }

static int S(int v) { return MulDiv(v, (int)g_dpi, 96); }

static BOOL ReadSystemLight(void)
{
    HKEY k; BOOL light = FALSE;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_QUERY_VALUE, &k) == ERROR_SUCCESS) {
        light = RegReadDword(k, L"SystemUsesLightTheme", 0) != 0;
        RegCloseKey(k);
    }
    return light;
}

static BOOL IsDark(void)
{
    if (g_s.theme == 1) return TRUE;
    if (g_s.theme == 2) return FALSE;
    return !g_systemLight;
}

/* ------------------------------------------------------------------------- */
/* Layout and painting                                                       */
/* ------------------------------------------------------------------------- */

static void ComputeLayout(void)
{
    static const int sizeTenthsPt[] = { 90, 100, 120 };
    if (g_font) DeleteObject(g_font);
    g_font = CreateFontW(-MulDiv(sizeTenthsPt[g_s.size], (int)g_dpi, 720), 0, 0, 0, FW_SEMIBOLD,
                         FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

    HDC hdc = GetDC(NULL);
    HGDIOBJ old = SelectObject(hdc, g_font);
    TEXTMETRICW tm;
    SIZE sz;
    GetTextMetricsW(hdc, &tm);

    g_arrowW = 0;
    GetTextExtentPoint32W(hdc, ARROW_DN, 1, &sz); if (sz.cx > g_arrowW) g_arrowW = sz.cx;
    GetTextExtentPoint32W(hdc, ARROW_UP, 1, &sz); if (sz.cx > g_arrowW) g_arrowW = sz.cx;

    int digit = 0;
    for (wchar_t c = L'0'; c <= L'9'; c++) {
        GetTextExtentPoint32W(hdc, &c, 1, &sz);
        if (sz.cx > digit) digit = sz.cx;
    }
    GetTextExtentPoint32W(hdc, L".", 1, &sz);
    g_numW = digit * 3 + sz.cx;  /* widest value is like "99.9", "9.99" or "999" */

    static const wchar_t *units[] = { L"KB/s", L"MB/s", L"GB/s", L"TB/s", L"Kbps", L"Mbps", L"Gbps", L"Tbps" };
    g_unitW = 0;
    for (int i = 0; i < 8; i++) {
        GetTextExtentPoint32W(hdc, units[i], (int)wcslen(units[i]), &sz);
        if (sz.cx > g_unitW) g_unitW = sz.cx;
    }

    /* data usage column: "Today 1.25 GB" over "7 days 8.40 GB" (one row: today only) */
    static const wchar_t *amountUnits[] = { L"KB", L"MB", L"GB", L"TB" };
    g_uUnitW = 0;
    for (int i = 0; i < 4; i++) {
        GetTextExtentPoint32W(hdc, amountUnits[i], 2, &sz);
        if (sz.cx > g_uUnitW) g_uUnitW = sz.cx;
    }
    GetTextExtentPoint32W(hdc, L"Today", 5, &sz);
    g_uLabelW = sz.cx;
    if (!g_s.oneLine) {
        static const wchar_t *labels[] = { L"7 days", L"Left", L"Over", L"Ended" };
        for (int i = 0; i < 4; i++) {
            GetTextExtentPoint32W(hdc, labels[i], (int)wcslen(labels[i]), &sz);
            if (sz.cx > g_uLabelW) g_uLabelW = sz.cx;
        }
    }
    SelectObject(hdc, old);
    ReleaseDC(NULL, hdc);

    g_lineH    = tm.tmHeight;
    g_lineStep = tm.tmHeight - tm.tmInternalLeading / 2;
    g_gapA     = S(5);
    g_gapU     = S(4);
    g_colGap   = S(12);
    g_padX     = S(9);
    g_rowW     = g_arrowW + g_gapA + g_numW + g_gapU + g_unitW;
    g_sepW     = UsageOnWidget() ? S(9) * 2 + 1 : 0;                  /* gap, divider line, gap */
    g_usageW   = UsageOnWidget() ? g_uLabelW + S(6) + g_numW + g_gapU + g_uUnitW : 0;
    if (g_s.oneLine) {
        g_padY = S(4);
        g_w = 2 * g_padX + 2 * g_rowW + g_colGap + g_sepW + g_usageW;
        g_h = 2 * g_padY + g_lineH;
    } else {
        g_padY = S(2);
        g_w = 2 * g_padX + g_rowW + g_sepW + g_usageW;
        g_h = 2 * g_padY + g_lineStep + g_lineH;
    }
}

static void ApplyRegion(HWND hwnd)
{
    int r = S(10);
    SetWindowRgn(hwnd, CreateRoundRectRgn(0, 0, g_w + 1, g_h + 1, r, r), TRUE);
}

static void DrawRow(HDC dc, int x, int y, BOOL down, double rate, COLORREF arrowCol, COLORREF numCol, COLORREF unitCol)
{
    wchar_t num[32];
    const wchar_t *unit;
    SIZE sz;
    FormatRate(rate, num, 32, &unit);

    SetTextColor(dc, arrowCol);
    TextOutW(dc, x, y, down ? ARROW_DN : ARROW_UP, 1);

    int len = (int)wcslen(num);
    GetTextExtentPoint32W(dc, num, len, &sz);
    SetTextColor(dc, numCol);
    TextOutW(dc, x + g_arrowW + g_gapA + g_numW - sz.cx, y, num, len);

    SetTextColor(dc, unitCol);
    TextOutW(dc, x + g_arrowW + g_gapA + g_numW + g_gapU, y, unit, (int)wcslen(unit));
}

static void FillColor(HDC dc, const RECT *r, COLORREF c);

static void DrawUsageRow(HDC dc, int x, int y, const wchar_t *label, BOOL known, ULONG64 bytes,
                         COLORREF labelCol, COLORREF numCol, COLORREF unitCol)
{
    wchar_t num[32];
    const wchar_t *unit = L"";
    SIZE sz;
    if (known) FormatAmount(bytes, num, 32, &unit);
    else lstrcpyW(num, L"\x2013");     /* not read yet, or not available */

    SetTextColor(dc, labelCol);
    TextOutW(dc, x, y, label, (int)wcslen(label));

    int nx = x + g_uLabelW + S(6), len = (int)wcslen(num);
    GetTextExtentPoint32W(dc, num, len, &sz);
    SetTextColor(dc, numCol);
    TextOutW(dc, nx + g_numW - sz.cx, y, num, len);

    SetTextColor(dc, unitCol);
    TextOutW(dc, nx + g_numW + g_gapU, y, unit, (int)wcslen(unit));
}

static void Paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    BOOL dark = IsDark();
    COLORREF bg      = dark ? RGB(30, 31, 36)    : RGB(250, 250, 252);
    COLORREF border  = dark ? RGB(72, 74, 84)    : RGB(205, 207, 214);
    COLORREF numCol  = dark ? RGB(245, 245, 247) : RGB(24, 24, 27);
    COLORREF unitCol = dark ? RGB(170, 172, 182) : RGB(96, 98, 108);
    COLORREF downCol = dark ? RGB(74, 222, 128)  : RGB(22, 150, 70);
    COLORREF upCol   = dark ? RGB(251, 146, 60)  : RGB(224, 90, 10);

    HBRUSH bgBrush = CreateSolidBrush(bg);
    FillRect(mem, &rc, bgBrush);
    DeleteObject(bgBrush);

    HRGN rgn = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, S(10), S(10));
    HBRUSH borderBrush = CreateSolidBrush(border);
    FrameRgn(mem, rgn, borderBrush, 1, 1);
    DeleteObject(borderBrush);
    DeleteObject(rgn);

    HGDIOBJ oldFont = SelectObject(mem, g_font);
    SetBkMode(mem, TRANSPARENT);
    if (g_s.oneLine) {
        DrawRow(mem, g_padX, g_padY, TRUE, g_down, downCol, numCol, unitCol);
        DrawRow(mem, g_padX + g_rowW + g_colGap, g_padY, FALSE, g_up, upCol, numCol, unitCol);
    } else {
        DrawRow(mem, g_padX, g_padY, TRUE, g_down, downCol, numCol, unitCol);
        DrawRow(mem, g_padX, g_padY + g_lineStep, FALSE, g_up, upCol, numCol, unitCol);
    }
    if (UsageOnWidget()) {
        int32_t today = Today();
        ULONG64 d1, u1, d7, u7;
        Usage_GetDay(&g_usage, today, &d1, &u1);
        Usage_Sum(&g_usage, today - 6, today, &d7, &u7);
        LimitView lv;
        GetLimitView(&lv);
        int sepX = rc.right - g_padX - g_usageW - g_sepW / 2 - 1;
        RECT line = { sepX, S(6), sepX + 1, rc.bottom - S(6) };
        if (lv.known) {
            /* with a data limit the divider becomes a gauge that fills up as the data is used */
            int pct = lv.running ? (lv.percent > 100 ? 100 : lv.percent) : 100;
            line.left = sepX - S(1);
            line.right = line.left + S(3);
            FillColor(mem, &line, border);
            RECT fill = line;
            fill.top = line.bottom - (int)((LONG64)(line.bottom - line.top) * pct / 100);
            if (pct > 0 && fill.top > line.bottom - 1) fill.top = line.bottom - 1;
            FillColor(mem, &fill, LimitColor(&lv, dark));
        } else {
            FillColor(mem, &line, border);
        }
        BOOL read = g_usageState == USAGE_READ;
        int ux = rc.right - g_padX - g_usageW;
        DrawUsageRow(mem, ux, g_padY, L"Today", read, d1 + u1, unitCol, numCol, unitCol);
        if (!g_s.oneLine) {
            if (!LimitSet())
                DrawUsageRow(mem, ux, g_padY + g_lineStep, L"7 days", read, d7 + u7, unitCol, numCol, unitCol);
            else if (!lv.running)
                DrawUsageRow(mem, ux, g_padY + g_lineStep, L"Ended", FALSE, 0, unitCol, numCol, unitCol);
            else if (lv.used > lv.limit)
                DrawUsageRow(mem, ux, g_padY + g_lineStep, L"Over", lv.known, lv.used - lv.limit, unitCol, numCol, unitCol);
            else
                DrawUsageRow(mem, ux, g_padY + g_lineStep, L"Left", lv.known, lv.limit - lv.used, unitCol, numCol, unitCol);
        }
    }
    SelectObject(mem, oldFont);

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

/* ------------------------------------------------------------------------- */
/* Positioning                                                               */
/* ------------------------------------------------------------------------- */

static void SavePosition(HWND hwnd)
{
    RECT r;
    if (!GetWindowRect(hwnd, &r)) return;
    g_s.x = r.left;
    g_s.y = r.top;
    g_s.hasPos = 1;
    SaveSettings();
}

static void DefaultPosition(int *x, int *y)
{
    POINT origin = { 0, 0 };
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), &mi);
    *x = mi.rcWork.right - g_w - S(16);
    *y = mi.rcWork.bottom - g_h - S(16);
}

static BOOL PositionVisible(int x, int y)
{
    RECT r = { x, y, x + g_w, y + g_h };
    HMONITOR m = MonitorFromRect(&r, MONITOR_DEFAULTTONULL);
    if (!m) return FALSE;
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(m, &mi);
    RECT i;
    if (!IntersectRect(&i, &r, &mi.rcMonitor)) return FALSE;
    return (i.right - i.left) * 2 >= g_w && (i.bottom - i.top) * 2 >= g_h;
}

static void ResetPosition(HWND hwnd)
{
    int x, y;
    DefaultPosition(&x, &y);
    SetWindowPos(hwnd, NULL, x, y, g_w, g_h, SWP_NOZORDER | SWP_NOACTIVATE);
    SavePosition(hwnd);
}

static void EnsureOnScreen(HWND hwnd)
{
    RECT r;
    GetWindowRect(hwnd, &r);
    if (!PositionVisible(r.left, r.top)) ResetPosition(hwnd);
}

static void DockApply(HWND hwnd);

/* Re-measure (size/DPI/layout change) while keeping the widget anchored to its nearest corner
   (or, on the taskbar, in its place there). */
static void Relayout(HWND hwnd)
{
    RECT old;
    GetWindowRect(hwnd, &old);
    ComputeLayout();
    if (g_s.dock) {
        SetWindowPos(hwnd, NULL, 0, 0, g_w, g_h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        ApplyRegion(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        DockApply(hwnd);
        return;
    }
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(MonitorFromRect(&old, MONITOR_DEFAULTTONEAREST), &mi);
    int cx = (old.left + old.right) / 2, cy = (old.top + old.bottom) / 2;
    int x = cx > (mi.rcMonitor.left + mi.rcMonitor.right) / 2 ? old.right - g_w : old.left;
    int y = cy > (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2 ? old.bottom - g_h : old.top;
    if (x + g_w > mi.rcMonitor.right) x = mi.rcMonitor.right - g_w;
    if (y + g_h > mi.rcMonitor.bottom) y = mi.rcMonitor.bottom - g_h;
    if (x < mi.rcMonitor.left) x = mi.rcMonitor.left;
    if (y < mi.rcMonitor.top) y = mi.rcMonitor.top;
    SetWindowPos(hwnd, NULL, x, y, g_w, g_h, SWP_NOZORDER | SWP_NOACTIVATE);
    ApplyRegion(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);
    SavePosition(hwnd);
}

/* ------------------------------------------------------------------------- */
/* On the taskbar                                                            */
/* ------------------------------------------------------------------------- */
/* Docked, the widget keeps its place on the taskbar while the taskbar changes: it stays
   next to the tray as apps add and remove tray icons, moves out of the way (just above
   the taskbar) when app buttons need its space and comes back when they don't, and hides
   with a taskbar that auto-hides. The position is worked out again 10 times a second from
   cheap window positions; the list of buttons comes from taskbar.c when something moved. */

static BOOL          g_moving;            /* the user is dragging the widget */
static BOOL          g_dockHidden;        /* docked to a taskbar that is auto-hidden right now */
static BOOL          g_dockOnBar = TRUE;  /* there is room on the taskbar (else it sits beside it) */
static HWND          g_dockTb;            /* the taskbar, tray and task list seen last time ... */
static RECT          g_dockBar, g_dockTray, g_dockTasks;
static TaskbarItems *g_tbItems;           /* ... and the buttons on it, from taskbar.c */
static LONG          g_tbAsked;           /* number of the latest request for them */
static DWORD         g_tbAskedAt;         /* when (GetTickCount) */

static void AskTaskbarItems(HWND tb)
{
    g_tbAsked = Taskbar_Read(tb);
    g_tbAskedAt = GetTickCount();
}

/* Is the button list up to date for this taskbar (read after the last change)? */
static BOOL TaskbarItemsFresh(const TaskbarInfo *t)
{
    return g_tbItems && g_tbItems->hwnd == t->hwnd && SUCCEEDED(g_tbItems->hr) && g_tbItems->seq >= g_tbAsked;
}

/* The first button of the taskbar (not a tray icon) that the span [from, from + len) along
   the taskbar would cover, or NULL. */
static const RECT *ButtonInTheWay(const TaskbarInfo *t, int from, int len)
{
    for (int i = 0; i < g_tbItems->count; i++) {
        const RECT *b = &g_tbItems->items[i];
        RECT on;
        POINT c = { (b->left + b->right) / 2, (b->top + b->bottom) / 2 };
        if (!IntersectRect(&on, b, &t->bar) || (!IsRectEmpty(&t->tray) && PtInRect(&t->tray, c))) continue;
        int lo = t->vertical ? b->top : b->left, hi = t->vertical ? b->bottom : b->right;
        if (lo < from + len && hi > from) return b;
    }
    return NULL;
}

/* Where the widget goes on (or, without room, beside) this taskbar. Returns TRUE on it.
   Along the taskbar ("pos" is x, or y on a vertical one) it keeps its distance from the
   tray (or from the start); a button in the way, like the weather on a left-aligned
   Windows 11 taskbar, it slides past, as long as it stays in its own half. */
static BOOL DockPosition(const TaskbarInfo *t, int *px, int *py)
{
    BOOL vert = t->vertical, fromTray = g_s.dock != DOCK_START;
    int start = vert ? t->bar.top : t->bar.left, end = Taskbar_TrayStart(t);
    int mid = vert ? (t->bar.top + t->bar.bottom) / 2 : (t->bar.left + t->bar.right) / 2;
    int len = vert ? g_h : g_w, gap = S(g_s.dockGap);
    int across = vert ? t->bar.right - t->bar.left : t->bar.bottom - t->bar.top;
    int pos = fromTray ? end - gap - len : start + gap;
    if (pos + len > end) pos = end - len;
    if (pos < start) pos = start;

    BOOL fits = (vert ? g_w : g_h) <= across + S(2);
    if (fits && TaskbarItemsFresh(t)) {
        const RECT *b;
        for (int guard = 0; fits && guard < TASKBAR_MAX_ITEMS && (b = ButtonInTheWay(t, pos, len)) != NULL; guard++) {
            pos = fromTray ? (vert ? b->top : b->left) - S(DOCK_GAP) - len : (vert ? b->bottom : b->right) + S(DOCK_GAP);
            if (fromTray ? pos < mid : pos + len > mid) fits = FALSE;     /* no room in its half */
        }
        if (!fits) pos = fromTray ? end - gap - len : start + gap;     /* back to its spot, beside the taskbar */
        if (pos + len > end) pos = end - len;
        if (pos < start) pos = start;
    } else if (fits) {
        fits = g_dockOnBar;          /* until the buttons are read again, keep the last answer */
    }

    RECT w;
    if (!vert) {
        int y = t->bar.top + (t->bar.bottom - t->bar.top - g_h) / 2;
        if (!fits) y = t->farEnd ? t->bar.top - S(6) - g_h : t->bar.bottom + S(6);   /* above a bottom taskbar */
        SetRect(&w, pos, y, pos + g_w, y + g_h);
    } else {
        int x = t->bar.left + (t->bar.right - t->bar.left - g_w) / 2;
        if (!fits) x = t->farEnd ? t->bar.left - S(6) - g_w : t->bar.right + S(6);   /* beside a side taskbar */
        SetRect(&w, x, pos, x + g_w, pos + g_h);
    }
    if (w.right > t->mon.right) OffsetRect(&w, t->mon.right - w.right, 0);
    if (w.bottom > t->mon.bottom) OffsetRect(&w, 0, t->mon.bottom - w.bottom);
    if (w.left < t->mon.left) OffsetRect(&w, t->mon.left - w.left, 0);
    if (w.top < t->mon.top) OffsetRect(&w, 0, t->mon.top - w.top);
    *px = w.left;
    *py = w.top;
    return fits;
}

/* Puts a docked widget where it belongs now. Cheap: called 10 times a second. */
static void DockApply(HWND hwnd)
{
    if (!g_s.dock || g_moving) return;
    RECT wr;
    TaskbarInfo t;
    GetWindowRect(hwnd, &wr);
    if (!Taskbar_ForMonitor(MonitorFromRect(&wr, MONITOR_DEFAULTTONEAREST), &t)) {
        g_dockHidden = FALSE;        /* no taskbar there (Explorer restarting): stay put */
        return;
    }
    /* the task list window moves when app buttons are added or removed (centred taskbar) */
    RECT tasks = { 0 };
    HWND tl = FindWindowExW(t.hwnd, NULL, L"ReBarWindow32", NULL);
    if (tl) GetWindowRect(tl, &tasks);
    if (t.hwnd != g_dockTb || !EqualRect(&t.bar, &g_dockBar) || !EqualRect(&t.tray, &g_dockTray) ||
        !EqualRect(&tasks, &g_dockTasks)) {
        g_dockTb = t.hwnd;
        g_dockBar = t.bar;
        g_dockTray = t.tray;
        g_dockTasks = tasks;
        AskTaskbarItems(t.hwnd);
    }
    g_dockHidden = t.hidden;
    int x, y;
    g_dockOnBar = DockPosition(&t, &x, &y);
    ULONG_PTR state = g_dockOnBar ? 1 : 2;   /* for the Windows check */
    if ((ULONG_PTR)GetPropW(hwnd, L"NetSpeedMeter.Dock") != state) SetPropW(hwnd, L"NetSpeedMeter.Dock", (HANDLE)state);
    if (x != wr.left || y != wr.top) {
        SetWindowPos(hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        SavePosition(hwnd);
    }
}

/* Two rows taller than the taskbar: switch to one row, which fits. */
static void FitTaskbar(HWND hwnd, const TaskbarInfo *t)
{
    if (!t->vertical && !g_s.oneLine && g_h > t->bar.bottom - t->bar.top) {
        g_s.oneLine = 1;
        ComputeLayout();
        SetWindowPos(hwnd, NULL, 0, 0, g_w, g_h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
        ApplyRegion(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void StartDock(HWND hwnd, const TaskbarInfo *t, int mode, int gapPx)
{
    g_s.dock = mode;
    g_s.dockGap = MulDiv(gapPx < 0 ? 0 : gapPx, 96, (int)g_dpi);
    g_s.topMost = 1;                 /* the taskbar is always on top, so the widget must be too */
    FitTaskbar(hwnd, t);
    g_dockOnBar = TRUE;
    g_dockTb = NULL;                 /* read the buttons again */
    int x, y;
    DockPosition(t, &x, &y);
    SetWindowPos(hwnd, HWND_TOPMOST, x, y, g_w, g_h, SWP_NOACTIVATE);
    DockApply(hwnd);
    SavePosition(hwnd);
}

/* Dropped (or found at startup) with its middle on a taskbar: dock at that spot, keeping
   its distance from the tray, or from the start of the taskbar if it is in the first half. */
static BOOL DockWhereItIs(HWND hwnd)
{
    RECT r;
    TaskbarInfo t;
    GetWindowRect(hwnd, &r);
    POINT c = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
    if (!Taskbar_AtPoint(c, &t) || t.hidden) return FALSE;
    int end = Taskbar_TrayStart(&t);
    if (!t.vertical) {
        if (c.x > (t.bar.left + t.bar.right) / 2) StartDock(hwnd, &t, DOCK_TRAY, end - r.right);
        else StartDock(hwnd, &t, DOCK_START, r.left - t.bar.left);
    } else {
        if (c.y > (t.bar.top + t.bar.bottom) / 2) StartDock(hwnd, &t, DOCK_TRAY, end - r.bottom);
        else StartDock(hwnd, &t, DOCK_START, r.top - t.bar.top);
    }
    return TRUE;
}

/* While dragging over a taskbar: stay in its middle, never cover the tray, and snap to
   the usual spot next to it. */
static void DragOverTaskbar(RECT *r)
{
    TaskbarInfo t;
    POINT c = { (r->left + r->right) / 2, (r->top + r->bottom) / 2 };
    if (!Taskbar_AtPoint(c, &t) || t.hidden) return;
    int w = r->right - r->left, h = r->bottom - r->top, end = Taskbar_TrayStart(&t);
    if (!t.vertical) {
        int right = r->right;
        if (right > end || abs(end - S(DOCK_GAP) - right) < S(14)) right = end - S(DOCK_GAP);
        if (right - w < t.bar.left) right = t.bar.left + w;
        int top = t.bar.top + (t.bar.bottom - t.bar.top - h) / 2;
        SetRect(r, right - w, top, right, top + h);
    } else {
        int bottom = r->bottom;
        if (bottom > end || abs(end - S(DOCK_GAP) - bottom) < S(14)) bottom = end - S(DOCK_GAP);
        if (bottom - h < t.bar.top) bottom = t.bar.top + h;
        int left = t.bar.left + (t.bar.right - t.bar.left - w) / 2;
        SetRect(r, left, bottom - h, left + w, bottom);
    }
}

/* Menu > Move onto taskbar: next to the tray of the main taskbar. */
static void MoveToTaskbar(HWND hwnd)
{
    TaskbarInfo t;
    HWND p = FindWindowW(L"Shell_TrayWnd", NULL);
    if (!p || !Taskbar_ForMonitor(MonitorFromWindow(p, MONITOR_DEFAULTTONEAREST), &t)) {
        MessageBoxW(hwnd, L"Could not find the taskbar.", APP_NAME, MB_OK | MB_ICONWARNING);
        return;
    }
    StartDock(hwnd, &t, DOCK_TRAY, S(DOCK_GAP));
    g_s.showWidget = 1;
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    InvalidateRect(hwnd, NULL, FALSE);
}

/* Menu > Move off the taskbar: back to the corner above it. */
static void MoveOffTaskbar(HWND hwnd)
{
    g_s.dock = DOCK_NONE;
    g_dockHidden = FALSE;
    RemovePropW(hwnd, L"NetSpeedMeter.Dock");
    ResetPosition(hwnd);
}

/* ------------------------------------------------------------------------- */
/* Visibility guard: full-screen apps and staying above the taskbar          */
/* ------------------------------------------------------------------------- */

/* Windows' own screens: the Start menu, search, notifications and quick settings are
   full-screen (mostly see-through) windows, but they are not full-screen apps, and
   the widget on the taskbar must stay visible while they are open. */
static BOOL IsShellWindow(HWND w)
{
    static const wchar_t *hosts[] = {
        L"explorer.exe", L"StartMenuExperienceHost.exe", L"SearchHost.exe", L"SearchApp.exe",
        L"SearchUI.exe", L"ShellExperienceHost.exe", L"ShellHost.exe", L"TextInputHost.exe",
        L"Widgets.exe", L"LockApp.exe"
    };
    static const wchar_t *classes[] = {     /* the same screens, recognised by their window class */
        L"Windows.UI.Core.CoreWindow", L"XamlExplorerHostIslandWindow", L"TopLevelWindowForOverflowXamlIsland",
        L"Shell_InputSwitchTopLevelWindow", L"ControlCenterWindow", L"NotifyIconOverflowWindow"
    };
    wchar_t cls[64] = { 0 };
    GetClassNameW(w, cls, 64);
    for (size_t i = 0; i < ARRAYSIZE(classes); i++)
        if (!wcscmp(cls, classes[i])) return TRUE;

    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    if (!p) return FALSE;
    wchar_t path[MAX_PATH];
    DWORD n = MAX_PATH;
    BOOL ok = QueryFullProcessImageNameW(p, 0, path, &n);
    CloseHandle(p);
    if (!ok) return FALSE;
    const wchar_t *name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    for (size_t i = 0; i < ARRAYSIZE(hosts); i++)
        if (!_wcsicmp(name, hosts[i])) return TRUE;
    return FALSE;
}

static BOOL FullscreenOnMonitor(HMONITOR mon)
{
    HWND fg = GetForegroundWindow();
    if (!fg || fg == g_hwnd || !IsWindowVisible(fg)) return FALSE;
    wchar_t cls[64] = { 0 };
    GetClassNameW(fg, cls, 64);
    if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") ||
        !wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd"))
        return FALSE;
    if (MonitorFromWindow(fg, MONITOR_DEFAULTTONULL) != mon) return FALSE;
    RECT r;
    if (!GetWindowRect(fg, &r)) return FALSE;
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(mon, &mi);
    BOOL covers = r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top &&
                  r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom;
    if (!covers || IsShellWindow(fg)) return FALSE;
    if (!IsZoomed(fg)) return TRUE;
    /* maximized window covering the screen (auto-hide taskbar): only if Windows says it's full screen */
    QUERY_USER_NOTIFICATION_STATE st;
    if (SHQueryUserNotificationState(&st) == S_OK)
        return st == QUNS_BUSY || st == QUNS_RUNNING_D3D_FULL_SCREEN || st == QUNS_PRESENTATION_MODE;
    return FALSE;
}

/* The taskbar window above the widget in the z-order, if any. Clicking the taskbar
   (or a tray icon) brings it to the front, over a widget that sits on it. */
static HWND TaskbarAboveUs(HWND hwnd)
{
    HWND h = hwnd;
    int guard = 0;
    while ((h = GetWindow(h, GW_HWNDPREV)) != NULL && guard++ < 400) {
        wchar_t cls[32] = { 0 };
        if (GetClassNameW(h, cls, 32) &&
            (!wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd")))
            return h;
    }
    return NULL;
}

static void GuardTick(HWND hwnd)
{
    BOOL want = g_s.showWidget && !(g_s.dock && g_dockHidden);
    if (want && g_s.hideFullscreen &&
        FullscreenOnMonitor(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)))
        want = FALSE;

    BOOL vis = IsWindowVisible(hwnd);
    if (want && !vis) ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    else if (!want && vis) ShowWindow(hwnd, SW_HIDE);

    if (want && (g_s.topMost || g_s.dock)) {
        HWND tb = TaskbarAboveUs(hwnd);
        HWND after = NULL;
        if (tb) {
            /* go just above the taskbar: menus and flyouts that opened over it stay on top */
            after = GetWindow(tb, GW_HWNDPREV);
            if (!after || after == hwnd) after = HWND_TOPMOST;
        } else if (!(GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST)) {
            after = HWND_TOPMOST;
        }
        if (after)
            SetWindowPos(hwnd, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
}

/* Called by Windows right after another window comes to the front (a click on the
   taskbar or a tray icon, a game going full screen). Checking only on the timer left
   the widget hidden behind the taskbar for up to a quarter of a second: a blink. */
static DWORD g_fastGuardUntil;

static void CALLBACK ForegroundChanged(HWINEVENTHOOK hook, DWORD event, HWND hwnd, LONG idObject,
                                       LONG idChild, DWORD thread, DWORD time)
{
    (void)hook; (void)event; (void)hwnd; (void)idObject; (void)idChild; (void)thread; (void)time;
    if (!g_hwnd) return;
    GuardTick(g_hwnd);
    /* A clicked taskbar can raise itself again a little later (Windows 11 does as the click
       ends), with no further event: check often for a moment instead of every 100 ms. */
    g_fastGuardUntil = GetTickCount() + 800;
    SetTimer(g_hwnd, TIMER_GUARD_FAST, 15, NULL);
}

/* ------------------------------------------------------------------------- */
/* Tray icon                                                                 */
/* ------------------------------------------------------------------------- */

static void TrayAdd(HWND hwnd)
{
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = TRAY_ID;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_iconSmall;
    lstrcpynW(g_nid.szTip, APP_NAME, ARRAYSIZE(g_nid.szTip));
    g_trayAdded = Shell_NotifyIconW(NIM_ADD, &g_nid);
    if (g_trayAdded) {
        g_nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
    }
}

static void TrayUpdate(void)
{
    if (!g_trayAdded) return;
    wchar_t dn[32], up[32], td[32], tu[32];
    const wchar_t *du, *uu;
    FormatRate(g_down, dn, 32, &du);
    FormatRate(g_up, up, 32, &uu);
    FormatBytes(g_totalDown, td, 32);
    FormatBytes(g_totalUp, tu, 32);
    LimitView lv;
    GetLimitView(&lv);
    if ((g_s.showUsage && g_usageState == USAGE_READ) || lv.known) {
        wchar_t day[32], week[32], line[64];
        int32_t today = Today();
        ULONG64 d1, u1, d7, u7;
        Usage_GetDay(&g_usage, today, &d1, &u1);
        Usage_Sum(&g_usage, today - 6, today, &d7, &u7);
        FormatAmountText(d1 + u1, day, 32);
        FormatAmountText(d7 + u7, week, 32);
        if (lv.known) {                    /* the data limit replaces the 7 days (the tip holds 127 characters) */
            wchar_t a[32], b[32];
            FormatAmountText(lv.used > lv.limit ? lv.used - lv.limit : lv.limit - lv.used, a, 32);
            FormatAmountText(lv.limit, b, 32);
            if (!lv.running) fmtw(line, ARRAYSIZE(line), L"Data pack of %ls has ended", b);
            else fmtw(line, ARRAYSIZE(line), lv.used > lv.limit ? L"Over by %ls (limit %ls)" : L"Left: %ls of %ls", a, b);
        } else {
            fmtw(line, ARRAYSIZE(line), L"Last 7 days: %ls", week);
        }
        fmtw(g_nid.szTip, ARRAYSIZE(g_nid.szTip),
             L"Download: %ls %ls\nUpload: %ls %ls\nThis session: " ARROW_DN L" %ls  " ARROW_UP L" %ls\n"
             L"Today: %ls   %ls",
             dn, du, up, uu, td, tu, day, line);
    } else {
        fmtw(g_nid.szTip, ARRAYSIZE(g_nid.szTip),
             L"Download: %ls %ls\nUpload: %ls %ls\nThis session: " ARROW_DN L" %ls  " ARROW_UP L" %ls",
             dn, du, up, uu, td, tu);
    }
    g_nid.uFlags = NIF_TIP | NIF_SHOWTIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

static void ShowBalloon(int kind, const wchar_t *title, const wchar_t *text)
{
    if (!g_trayAdded) return;
    g_nid.uFlags = NIF_INFO;
    lstrcpynW(g_nid.szInfoTitle, title, ARRAYSIZE(g_nid.szInfoTitle));
    lstrcpynW(g_nid.szInfo, text, ARRAYSIZE(g_nid.szInfo));
    g_nid.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
    g_nid.hBalloonIcon = g_iconLarge;
    g_balloonKind = kind;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

/* Warn once at 80% and once when the limit is used up, in each period. */
static void CheckLimitAlerts(void)
{
    LimitView v;
    GetLimitView(&v);
    if (!v.known || !v.running || !g_s.limitWarn) return;
    if (g_s.limitAlertStart != v.start) {          /* a new day, month or pack */
        g_s.limitAlertStart = v.start;
        g_s.limitAlertLevel = 0;
        SaveSettings();
    }
    int level = v.percent >= 100 ? 100 : v.percent >= 80 ? 80 : 0;
    if (level <= g_s.limitAlertLevel) return;
    g_s.limitAlertLevel = level;
    SaveSettings();

    wchar_t used[32], limit[32], left[32], when[32], where[96] = L"", text[256];
    FormatAmountText(v.used, used, 32);
    FormatAmountText(v.limit, limit, 32);
    FormatAmountText(v.used < v.limit ? v.limit - v.used : 0, left, 32);
    LimitWhen(&v, when, 32);
    if (g_s.limitNet[0]) fmtw(where, ARRAYSIZE(where), L" on %ls", g_s.limitNet);
    if (level == 100) {
        fmtw(text, ARRAYSIZE(text), L"%ls of %ls used%ls (%ls). Click to see your data usage.",
             used, limit, where, when);
        ShowBalloon(BALLOON_LIMIT, L"You've used your whole data limit", text);
    } else {
        fmtw(text, ARRAYSIZE(text), L"%ls of %ls used%ls. %ls left (%ls).", used, limit, where, left, when);
        ShowBalloon(BALLOON_LIMIT, L"80% of your data limit is used", text);
    }
}

static void TrayWelcome(void)
{
    ShowBalloon(BALLOON_INFO, L"Net Speed Meter is running",
                g_s.autoInstall && Update_IsConfigured()
                    ? L"Drag the widget anywhere. Right-click it, or this tray icon, for options. "
                      L"It keeps itself up to date automatically (you can change this under Updates)."
                    : L"Drag the widget anywhere. Right-click it, or this tray icon, for options.");
}

static BOOL UsageWindowOpen(void);

/* Re-read Windows' records while someone can see them: today every minute,
   the 30-day history every 10 minutes and whenever the date changes. */
static void UsageTick(void)
{
    if (!g_s.showUsage && !UsageWindowOpen() && !LimitSet()) return;
    DWORD now = GetTickCount();
    if (g_usageState == USAGE_UNREAD && !g_usageFullTick) g_usageFullTick = now - USAGE_FULL_MS;
    if (now - g_usageFullTick >= USAGE_FULL_MS || (g_usageState == USAGE_READ && g_usageDay != Today())) {
        g_usageFullTick = g_usageTodayTick = now;
        RequestUsage(TRUE);
    } else if (g_usageState != USAGE_UNAVAILABLE && now - g_usageTodayTick >= USAGE_TODAY_MS) {
        g_usageTodayTick = now;
        RequestUsage(FALSE);
    }
}

/* Read everything again now (the widget or window just started showing it). */
static void RefreshUsageSoon(void)
{
    g_usageFullTick = GetTickCount() - USAGE_FULL_MS;
    UsageTick();
}

/* ------------------------------------------------------------------------- */
/* Data usage statistics window                                              */
/* ------------------------------------------------------------------------- */

#define CHART_DAYS 30
#define USAGE_WND_W 700     /* client size at 96 DPI */
#define USAGE_WND_H 516

static HWND  g_uWnd;
static UINT  g_uDpi = 96;
static int   g_uSel = CHART_DAYS - 1;      /* highlighted bar: 0 = oldest day, CHART_DAYS - 1 = today */
static HFONT g_uFontTitle, g_uFontBig, g_uFontBold, g_uFontSmall;
static RECT  g_uPlot;                      /* the bar area, remembered for mouse hit tests */

static int US(int v) { return MulDiv(v, (int)g_uDpi, 96); }

static HFONT UsageFont(int tenthsPt, int weight)
{
    return CreateFontW(-MulDiv(tenthsPt, (int)g_uDpi, 720), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

static void UsageFonts(BOOL create)
{
    HFONT *all[] = { &g_uFontTitle, &g_uFontBig, &g_uFontBold, &g_uFontSmall };
    for (int i = 0; i < 4; i++)
        if (*all[i]) { DeleteObject(*all[i]); *all[i] = NULL; }
    if (!create) return;
    g_uFontTitle = UsageFont(150, FW_SEMIBOLD);
    g_uFontBig   = UsageFont(160, FW_SEMIBOLD);
    g_uFontBold  = UsageFont(100, FW_SEMIBOLD);
    g_uFontSmall = UsageFont(90, FW_NORMAL);
}

static void UsageTitleBar(HWND hwnd)
{
    BOOL dark = IsDark();
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
}

static void FillColor(HDC dc, const RECT *r, COLORREF c)
{
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, r, b);
    DeleteObject(b);
}

/* Draws text and returns its width. align is TA_LEFT, TA_RIGHT or TA_CENTER. */
static int DrawTextAt(HDC dc, HFONT f, COLORREF c, int x, int y, const wchar_t *s, UINT align)
{
    SIZE sz = { 0, 0 };
    int len = (int)wcslen(s);
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetTextAlign(dc, align | TA_TOP | TA_NOUPDATECP);
    TextOutW(dc, x, y, s, len);
    GetTextExtentPoint32W(dc, s, len, &sz);
    return sz.cx;
}

static void RoundBox(HDC dc, const RECT *r, int radius, COLORREF fill, COLORREF edge)
{
    HBRUSH b = CreateSolidBrush(fill);
    HPEN p = CreatePen(PS_SOLID, 1, edge);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, r->left, r->top, r->right, r->bottom, radius * 2, radius * 2);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(p);
}

/* A bar with rounded top corners and a square foot on the baseline. */
static void DrawBar(HDC dc, const RECT *r, int radius, COLORREF c)
{
    int w = r->right - r->left, h = r->bottom - r->top;
    if (radius * 2 > w) radius = w / 2;
    if (radius > h) radius = h;
    HBRUSH b = CreateSolidBrush(c);
    if (radius > 0) {
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN));
        RoundRect(dc, r->left, r->top, r->right + 1, r->bottom + 1, radius * 2, radius * 2);
        SelectObject(dc, ob);
        SelectObject(dc, op);
        RECT foot = { r->left, r->top + radius, r->right, r->bottom };
        FillRect(dc, &foot, b);
    } else {
        FillRect(dc, r, b);
    }
    DeleteObject(b);
}

/* Axis for the tallest bar: a round step (1, 2, 2.5 or 5 x 10^n) in a unit that suits it. */
static void NiceScale(ULONG64 maxBytes, double *top, double *step, double *unitBytes, const wchar_t **unit)
{
    static const wchar_t *u[] = { L"KB", L"MB", L"GB", L"TB" };
    double ub = 1024.0, v = (double)maxBytes / ub;
    int i = 0;
    while (v >= 1000.0 && i < 3) { v /= 1024.0; ub *= 1024.0; i++; }
    double rough = v / 4.0, mag = 1.0;
    if (rough < 0.01) rough = 0.01;
    while (mag * 10.0 <= rough) mag *= 10.0;           /* power of ten at or below rough */
    while (mag > rough) mag /= 10.0;
    double r = rough / mag;
    double st = (r <= 1.0 ? 1.0 : r <= 2.0 ? 2.0 : r <= 2.5 ? 2.5 : r <= 5.0 ? 5.0 : 10.0) * mag;
    double q = v / st;
    ULONG64 n = (ULONG64)q;                            /* round up to whole steps */
    if ((double)n < q - 1e-9) n++;
    if (n < 1) n = 1;
    *step = st * ub;
    *top = (double)n * st * ub;
    *unitBytes = ub;
    *unit = u[i];
}

static BOOL Whole(double v)
{
    double r = (double)(ULONG64)(v + 0.5);
    return v - r < 1e-6 && r - v < 1e-6;
}

static void ScaleLabel(double v, const wchar_t *unit, wchar_t *out, size_t n)
{
    if (v <= 0)             fmtw(out, n, L"0");
    else if (Whole(v))      fmtw(out, n, L"%.0f %ls", v, unit);
    else if (Whole(v * 10)) fmtw(out, n, L"%.1f %ls", v, unit);
    else                    fmtw(out, n, L"%.2f %ls", v, unit);
}

static const wchar_t *const kMonths[] = { L"January", L"February", L"March", L"April", L"May", L"June",
                                          L"July", L"August", L"September", L"October", L"November", L"December" };
static const wchar_t *const kDays[] = { L"Sunday", L"Monday", L"Tuesday", L"Wednesday",
                                        L"Thursday", L"Friday", L"Saturday" };

static void UsagePaint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    HDC dc = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(dc, bmp);
    HGDIOBJ oldFont = SelectObject(dc, g_uFontSmall);

    BOOL dark = IsDark();
    COLORREF bg      = dark ? RGB(30, 31, 36)    : RGB(250, 250, 252);
    COLORREF card    = dark ? RGB(40, 42, 49)    : RGB(255, 255, 255);
    COLORREF edge    = dark ? RGB(62, 64, 74)    : RGB(222, 224, 230);
    COLORREF ink     = dark ? RGB(245, 245, 247) : RGB(24, 24, 27);
    COLORREF muted   = dark ? RGB(170, 172, 182) : RGB(96, 98, 108);
    COLORREF grid    = dark ? RGB(50, 52, 60)    : RGB(232, 233, 238);
    COLORREF band    = dark ? RGB(45, 48, 58)    : RGB(234, 239, 250);
    COLORREF barCol  = dark ? RGB(79, 142, 240)  : RGB(29, 95, 214);    /* checked against both surfaces */
    COLORREF downCol = dark ? RGB(74, 222, 128)  : RGB(22, 150, 70);
    COLORREF upCol   = dark ? RGB(251, 146, 60)  : RGB(224, 90, 10);

    FillColor(dc, &rc, bg);
    SetBkMode(dc, TRANSPARENT);

    int pad = US(24), y = US(18);
    int32_t today = Today();
    int ty, tm, td;
    Usage_YMDFromDay(today, &ty, &tm, &td);

    DrawTextAt(dc, g_uFontTitle, ink, pad, y, L"Data usage", TA_LEFT);
    y += US(32);
    if (g_usageState == USAGE_READ)
        DrawTextAt(dc, g_uFontSmall, muted, pad, y,
                   L"From Windows' own data usage records for this PC, the same ones Windows Settings shows.",
                   TA_LEFT);
    else if (g_usageState == USAGE_UNREAD)
        DrawTextAt(dc, g_uFontSmall, muted, pad, y, L"Reading Windows' data usage records\x2026", TA_LEFT);
    else {
        wchar_t why[160];
        HRESULT h = g_usageHr;
        if (h == E_NOTIMPL || h == REGDB_E_CLASSNOTREG || h == HRESULT_FROM_WIN32(ERROR_SERVICE_DISABLED) ||
            h == HRESULT_FROM_WIN32(ERROR_SERVICE_DOES_NOT_EXIST))
            fmtw(why, ARRAYSIZE(why), L"Windows isn't keeping data usage records on this PC "
                 L"(its Data Usage service is off or missing).");
        else
            fmtw(why, ARRAYSIZE(why), L"Windows' data usage records can't be read on this PC (error 0x%08lX).",
                 (unsigned long)h);
        DrawTextAt(dc, g_uFontSmall, ink, pad, y, why, TA_LEFT);
    }

    /* summary cards */
    y += US(30);
    static const wchar_t *names[] = { L"Today", L"Last 7 days", L"Last 30 days", L"This month" };
    int32_t from[4] = { today, today - 6, today - (CHART_DAYS - 1), today - (td - 1) };
    int gap = US(12), cw = (rc.right - 2 * pad - 3 * gap) / 4, ch = US(86);
    LimitView lv;
    GetLimitView(&lv);
    for (int i = 0; i < 4; i++) {
        RECT c = { pad + i * (cw + gap), y, pad + i * (cw + gap) + cw, y + ch };
        RoundBox(dc, &c, US(8), card, edge);
        if (i == 3 && LimitSet()) {
            /* the data limit: what's left (or over), and how much of it is used; the card is narrow,
               so the big line holds only the amount */
            wchar_t when[32], label[48], big[32], small[48], b[32];
            LimitWhen(&lv, when, 32);
            BOOL over = lv.known && lv.used > lv.limit;
            if (!lv.running) fmtw(label, ARRAYSIZE(label), L"Pack %ls", when);           /* ended 9 Jan */
            else if (g_s.limitKind == LIMIT_DAILY) fmtw(label, ARRAYSIZE(label), over ? L"Over today" : L"Left today");
            else fmtw(label, ARRAYSIZE(label), over ? L"Over, %ls" : L"Left, %ls", when);
            FormatAmountText(lv.limit, b, 32);
            if (!lv.known) {
                lstrcpyW(big, L"\x2013");
                fmtw(small, ARRAYSIZE(small), g_usageState == USAGE_UNREAD ? L"Reading\x2026" : L"Limit %ls", b);
            } else if (!lv.running) {
                FormatAmountText(lv.used, big, 32);
                fmtw(small, ARRAYSIZE(small), L"used of %ls", b);
            } else {
                FormatAmountText(over ? lv.used - lv.limit : lv.limit - lv.used, big, 32);
                fmtw(small, ARRAYSIZE(small), L"%d%% of %ls used", lv.percent, b);
            }
            int x = c.left + US(14);
            DrawTextAt(dc, g_uFontSmall, muted, x, c.top + US(10), label, TA_LEFT);
            DrawTextAt(dc, g_uFontBig, ink, x, c.top + US(28), big, TA_LEFT);
            DrawTextAt(dc, g_uFontSmall, muted, x, c.top + US(56), small, TA_LEFT);
            RECT track = { x, c.bottom - US(12), c.right - US(14), c.bottom - US(8) };
            FillColor(dc, &track, grid);
            if (lv.known) {
                int pct = lv.running ? (lv.percent > 100 ? 100 : lv.percent) : 100;
                RECT fill = track;
                fill.right = track.left + (int)((LONG64)(track.right - track.left) * pct / 100);
                if (pct > 0 && fill.right == fill.left) fill.right++;
                FillColor(dc, &fill, LimitColor(&lv, dark));
            }
            continue;
        }
        ULONG64 dn, up;
        wchar_t total[32], a[32], b[32];
        Usage_Sum(&g_usage, from[i], today, &dn, &up);
        FormatAmountText(dn + up, total, 32);
        FormatAmountText(dn, a, 32);
        FormatAmountText(up, b, 32);
        int x = c.left + US(14);
        DrawTextAt(dc, g_uFontSmall, muted, x, c.top + US(10), names[i], TA_LEFT);
        DrawTextAt(dc, g_uFontBig, ink, x, c.top + US(28), total, TA_LEFT);
        int sy = c.top + US(60);
        x += DrawTextAt(dc, g_uFontSmall, downCol, x, sy, ARROW_DN L" ", TA_LEFT);
        x += DrawTextAt(dc, g_uFontSmall, muted, x, sy, a, TA_LEFT) + US(10);
        x += DrawTextAt(dc, g_uFontSmall, upCol, x, sy, ARROW_UP L" ", TA_LEFT);
        DrawTextAt(dc, g_uFontSmall, muted, x, sy, b, TA_LEFT);
    }

    /* daily totals for the last 30 days: one series, so no legend; details for the chosen day below */
    y += ch + US(26);
    DrawTextAt(dc, g_uFontBold, ink, pad, y, L"Daily total, last 30 days", TA_LEFT);
    y += US(30);
    RECT plot = { pad + US(58), y, rc.right - pad, y + US(170) };
    g_uPlot = plot;
    ULONG64 tot[CHART_DAYS], maxv = 0;
    for (int i = 0; i < CHART_DAYS; i++) {
        ULONG64 dn, up;
        Usage_GetDay(&g_usage, today - (CHART_DAYS - 1) + i, &dn, &up);
        tot[i] = dn + up;
        if (tot[i] > maxv) maxv = tot[i];
    }
    double slot = (double)(plot.right - plot.left) / CHART_DAYS;
    if (g_uSel >= 0 && g_uSel < CHART_DAYS) {
        RECT sb = { plot.left + (int)(g_uSel * slot), plot.top - US(6),
                    plot.left + (int)((g_uSel + 1) * slot), plot.bottom + US(22) };
        FillColor(dc, &sb, band);
    }
    if (maxv > 0) {
        double top, step, ub;
        const wchar_t *unit;
        NiceScale(maxv, &top, &step, &ub, &unit);
        int ticks = (int)(top / step + 0.5);
        for (int k = 0; k <= ticks; k++) {
            int gy = plot.bottom - (int)((plot.bottom - plot.top) * (k * step / top) + 0.5);
            RECT gl = { plot.left, gy, plot.right, gy + 1 };
            FillColor(dc, &gl, k == 0 ? edge : grid);
            wchar_t lab[32];
            ScaleLabel(k * step / ub, unit, lab, 32);
            DrawTextAt(dc, g_uFontSmall, muted, plot.left - US(10), gy - US(8), lab, TA_RIGHT);
        }
        int bw = (int)(slot * 0.62);
        if (bw > US(24)) bw = US(24);
        if (bw < 2) bw = 2;
        for (int i = 0; i < CHART_DAYS; i++) {
            if (!tot[i]) continue;
            int h = (int)((plot.bottom - plot.top) * ((double)tot[i] / top) + 0.5);
            if (h < US(2)) h = US(2);
            int cx = plot.left + (int)(slot * i + slot / 2);
            RECT b = { cx - bw / 2, plot.bottom - h, cx - bw / 2 + bw, plot.bottom };
            DrawBar(dc, &b, US(4), barCol);
        }
    } else {
        RECT gl = { plot.left, plot.bottom, plot.right, plot.bottom + 1 };
        FillColor(dc, &gl, edge);
        DrawTextAt(dc, g_uFontSmall, muted, (plot.left + plot.right) / 2, (plot.top + plot.bottom) / 2 - US(8),
                   g_usageState == USAGE_READ   ? L"No data used in the last 30 days."
                   : g_usageState == USAGE_UNREAD ? L"Reading\x2026" : L"Nothing to show.", TA_CENTER);
    }
    for (int i = 1; i < CHART_DAYS; i += 7) {                /* a date every week, ending with today */
        wchar_t lab[24];
        int yy, mm, dd;
        Usage_YMDFromDay(today - (CHART_DAYS - 1) + i, &yy, &mm, &dd);
        if (i == CHART_DAYS - 1)                         /* last label ends at the plot's edge */
            DrawTextAt(dc, g_uFontSmall, muted, plot.right, plot.bottom + US(5), L"Today", TA_RIGHT);
        else {
            fmtw(lab, 24, L"%d %.3ls", dd, kMonths[mm - 1]);
            DrawTextAt(dc, g_uFontSmall, muted, plot.left + (int)(slot * i + slot / 2), plot.bottom + US(5), lab, TA_CENTER);
        }
    }

    /* the chosen day, in words */
    if (g_uSel >= 0 && g_uSel < CHART_DAYS) {
        int32_t day = today - (CHART_DAYS - 1) + g_uSel;
        int yy, mm, dd;
        ULONG64 dn, up;
        wchar_t when[64], total[32], a[32], b[32];
        Usage_YMDFromDay(day, &yy, &mm, &dd);
        Usage_GetDay(&g_usage, day, &dn, &up);
        if (day == today)          fmtw(when, 64, L"Today, %d %ls:", dd, kMonths[mm - 1]);
        else if (day == today - 1) fmtw(when, 64, L"Yesterday, %d %ls:", dd, kMonths[mm - 1]);
        else                       fmtw(when, 64, L"%ls %d %ls:", kDays[Usage_Weekday(day)], dd, kMonths[mm - 1]);
        FormatAmountText(dn + up, total, 32);
        FormatAmountText(dn, a, 32);
        FormatAmountText(up, b, 32);
        int x = pad, dy = plot.bottom + US(36);
        x += DrawTextAt(dc, g_uFontBold, ink, x, dy, when, TA_LEFT) + US(8);
        x += DrawTextAt(dc, g_uFontBold, ink, x, dy, total, TA_LEFT) + US(14);
        x += DrawTextAt(dc, g_uFontSmall, downCol, x, dy + US(1), ARROW_DN L" ", TA_LEFT);
        x += DrawTextAt(dc, g_uFontSmall, muted, x, dy + US(1), a, TA_LEFT) + US(10);
        x += DrawTextAt(dc, g_uFontSmall, upCol, x, dy + US(1), ARROW_UP L" ", TA_LEFT);
        DrawTextAt(dc, g_uFontSmall, muted, x, dy + US(1), b, TA_LEFT);
        DrawTextAt(dc, g_uFontSmall, muted, rc.right - pad, dy + US(1),
                   L"Point at a bar, or use \x2190 \x2192", TA_RIGHT);
    }

    /* which networks the data went through, like the list in Windows Settings */
    if (g_usageState == USAGE_READ) {
        int ny = plot.bottom + US(74);
        RECT sep = { pad, ny - US(12), rc.right - pad, ny - US(11) };
        FillColor(dc, &sep, grid);
        int x = pad + DrawTextAt(dc, g_uFontSmall, muted, pad, ny, L"Networks, last 30 days:", TA_LEFT) + US(12);
        int rightEdge = rc.right - pad;
        if (!g_netCount) DrawTextAt(dc, g_uFontSmall, muted, x, ny, L"none used", TA_LEFT);
        if (g_netsLeftOut) {        /* explained at the right end of the row */
            wchar_t note[64];
            fmtw(note, ARRAYSIZE(note), g_netsLeftOut == 1 ? L"1 virtual adapter not counted twice"
                                                          : L"%d virtual adapters not counted twice", g_netsLeftOut);
            SIZE ns = { 0, 0 };
            SelectObject(dc, g_uFontSmall);
            GetTextExtentPoint32W(dc, note, (int)wcslen(note), &ns);
            DrawTextAt(dc, g_uFontSmall, muted, rc.right - pad, ny, note, TA_RIGHT);
            rightEdge = rc.right - pad - ns.cx - US(18);
        }
        for (int i = 0; i < g_netCount; i++) {
            wchar_t nm[40], amt[32], more[24];
            SIZE a1 = { 0, 0 }, a2 = { 0, 0 }, a3 = { 0, 0 };
            lstrcpynW(nm, g_nets[i].name, 28);
            if (wcslen(g_nets[i].name) > 27) lstrcatW(nm, L"\x2026");
            FormatAmountText(g_nets[i].down + g_nets[i].up, amt, 32);
            fmtw(more, ARRAYSIZE(more), L"+%d more", g_netCount - i);
            SelectObject(dc, g_uFontBold);
            GetTextExtentPoint32W(dc, nm, (int)wcslen(nm), &a1);
            SelectObject(dc, g_uFontSmall);
            GetTextExtentPoint32W(dc, amt, (int)wcslen(amt), &a2);
            GetTextExtentPoint32W(dc, more, (int)wcslen(more), &a3);
            int need = a1.cx + US(6) + a2.cx + (i + 1 < g_netCount ? US(18) + a3.cx : 0);
            if (x + need > rightEdge) {
                DrawTextAt(dc, g_uFontSmall, muted, x, ny, more, TA_LEFT);
                break;
            }
            x += DrawTextAt(dc, g_uFontBold, ink, x, ny - US(1), nm, TA_LEFT) + US(6);
            x += DrawTextAt(dc, g_uFontSmall, muted, x, ny, amt, TA_LEFT) + US(18);
        }
    }

    SelectObject(dc, oldFont);
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
    EndPaint(hwnd, &ps);
}

static void UsageSize(HWND hwnd)
{
    DWORD style = (DWORD)GetWindowLongW(hwnd, GWL_STYLE);
    RECT r = { 0, 0, US(USAGE_WND_W), US(USAGE_WND_H) };
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, g_uDpi);
    int w = r.right - r.left, h = r.bottom - r.top;
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
    int x = (mi.rcWork.left + mi.rcWork.right - w) / 2, y = (mi.rcWork.top + mi.rcWork.bottom - h) / 2;
    SetWindowPos(hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

static LRESULT CALLBACK UsageProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g_uDpi = GetDpiForWindow(hwnd);
        if (!g_uDpi) g_uDpi = 96;
        UsageFonts(TRUE);
        UsageTitleBar(hwnd);
        UsageSize(hwnd);
        return 0;

    case WM_DPICHANGED: {
        const RECT *r = (const RECT *)lp;
        g_uDpi = HIWORD(wp);
        UsageFonts(TRUE);
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_PAINT:
        UsagePaint(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_MOUSEMOVE: {
        int x = (int)(short)LOWORD(lp), y = (int)(short)HIWORD(lp);
        if (x >= g_uPlot.left && x < g_uPlot.right && y >= g_uPlot.top - US(10) && y < g_uPlot.bottom + US(24)) {
            int sel = (x - g_uPlot.left) * CHART_DAYS / (g_uPlot.right - g_uPlot.left);
            if (sel != g_uSel) { g_uSel = sel; InvalidateRect(hwnd, NULL, FALSE); }
        }
        return 0;
    }

    case WM_KEYDOWN: {
        int sel = g_uSel;
        if (wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
        if (wp == VK_LEFT) sel--;
        else if (wp == VK_RIGHT) sel++;
        else if (wp == VK_HOME) sel = 0;
        else if (wp == VK_END) sel = CHART_DAYS - 1;
        else break;
        if (sel < 0) sel = 0;
        if (sel > CHART_DAYS - 1) sel = CHART_DAYS - 1;
        if (sel != g_uSel) { g_uSel = sel; InvalidateRect(hwnd, NULL, FALSE); }
        return 0;
    }

    case WM_DESTROY:
        UsageFonts(FALSE);
        g_uWnd = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void OpenUsageWindow(void)
{
    if (g_uWnd) {
        if (IsIconic(g_uWnd)) ShowWindow(g_uWnd, SW_RESTORE);
        SetForegroundWindow(g_uWnd);
        return;
    }
    static BOOL registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = UsageProc;
        wc.hInstance = g_inst;
        wc.hIcon = g_iconLarge;
        wc.hIconSm = g_iconSmall;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = USAGE_CLASS;
        registered = RegisterClassExW(&wc) != 0;
        if (!registered) return;
    }
    g_uSel = CHART_DAYS - 1;
    RefreshUsageSoon();
    g_uWnd = CreateWindowExW(0, USAGE_CLASS, L"Data usage - " APP_NAME,
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, 200, 200, NULL, NULL, g_inst, NULL);
    if (!g_uWnd) return;
    ShowWindow(g_uWnd, SW_SHOW);
    SetForegroundWindow(g_uWnd);
}

static BOOL UsageWindowOpen(void) { return g_uWnd != NULL; }

/* Repaint the statistics window (and its title bar after a theme change) if it is open. */
static void RefreshUsageWindow(BOOL themeChanged)
{
    if (!g_uWnd) return;
    if (themeChanged) UsageTitleBar(g_uWnd);
    InvalidateRect(g_uWnd, NULL, FALSE);
}

/* ------------------------------------------------------------------------- */
/* Menu                                                                      */
/* ------------------------------------------------------------------------- */

static void AddCheck(HMENU m, UINT id, const wchar_t *text, BOOL checked)
{
    AppendMenuW(m, MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED), id, text);
}

static HMENU BuildAdapterMenu(void)
{
    HMENU m = CreatePopupMenu();
    PMIB_IF_TABLE2 t = NULL;
    BOOL selectedListed = FALSE;
    UINT selectedId = IDM_ADAPTER_AUTO;
    AppendMenuW(m, MF_STRING, IDM_ADAPTER_AUTO, L"All adapters (automatic)");
    g_menuLuidCount = 0;
    if (GetIfTable2(&t) == NO_ERROR && t) {
        BOOL sep = FALSE;
        for (ULONG i = 0; i < t->NumEntries && g_menuLuidCount < MAX_MENU_IF; i++) {
            const MIB_IF_ROW2 *r = &t->Table[i];
            if (!IsPhysical(r)) continue;
            if (!sep) { AppendMenuW(m, MF_SEPARATOR, 0, NULL); sep = TRUE; }
            wchar_t desc[48], label[200];
            lstrcpynW(desc, r->Description, ARRAYSIZE(desc));
            fmtw(label, ARRAYSIZE(label), L"%ls  (%ls)%ls", r->Alias, desc,
                 IsUp(r) ? L"" : L"  \x2014 not connected");
            UINT id = IDM_ADAPTER_BASE + (UINT)g_menuLuidCount;
            g_menuLuids[g_menuLuidCount++] = r->InterfaceLuid.Value;
            AppendMenuW(m, MF_STRING, id, label);
            if (g_s.adapter && r->InterfaceLuid.Value == g_s.adapter) { selectedListed = TRUE; selectedId = id; }
        }
        FreeMibTable(t);
    }
    if (!selectedListed) selectedId = IDM_ADAPTER_AUTO;
    CheckMenuRadioItem(m, IDM_ADAPTER_AUTO, IDM_ADAPTER_BASE + MAX_MENU_IF, selectedId, MF_BYCOMMAND);
    return m;
}

static void ShowAbout(HWND hwnd)
{
    MSGBOXPARAMSW p = { sizeof(p) };
    p.hwndOwner = hwnd;
    p.hInstance = g_inst;
    p.lpszCaption = APP_NAME;
    p.lpszIcon = MAKEINTRESOURCEW(IDI_APP);
    p.dwStyle = MB_OK | MB_USERICON | MB_TOPMOST;
    p.lpszText =
        APP_NAME L" " APP_VERSION L"\n"
        L"Developed by " APP_AUTHOR L"\n\n"
        L"Shows your live download (" ARROW_DN L") and upload (" ARROW_UP L") speed.\n\n"
        L"\x2022  Drag the widget to move it (unless the position is locked). On the taskbar it stays "
        L"next to the tray icons and steps aside when app buttons need the room.\n"
        L"\x2022  Right-click the widget or the tray icon for options.\n"
        L"\x2022  Left-click the tray icon to show or hide the widget.\n"
        L"\x2022  Hover over the tray icon to see totals for this session.\n"
        L"\x2022  Double-click the widget for data usage in the last 30 days, from Windows' own "
        L"records. To see today and the last 7 days on the widget: menu \x203A Data usage.\n"
        L"\x2022  On a data plan or pack? Menu \x203A Data usage \x203A Data limit shows what's left "
        L"and warns you at 80% and when it runs out.\n\n"
        L"Updates: new versions install automatically (change this under Updates).\n\n"
        L"Privacy: speeds and data usage are read from this PC's own network counters and records, "
        L"and are not saved or sent anywhere. No personal data is sent; the app contacts GitHub "
        L"only for updates.\n\n"
        L"Copyright \x00A9 2026 " APP_AUTHOR L". Free and open source (MIT License).\n"
        L"Includes open-source parts from mingw-w64 and GCC; see THIRD-PARTY-NOTICES.txt.";
    MessageBoxIndirectW(&p);
}

/* The installer records where it installed the app; any other location is a portable copy. */
static BOOL IsInstalledCopy(void)
{
    wchar_t exe[MAX_PATH], dir[MAX_PATH] = L"";
    HKEY k;
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return FALSE;
    wchar_t *slash = wcsrchr(exe, L'\\');
    if (!slash) return FALSE;
    *slash = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, APP_KEY, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return FALSE;
    RegReadString(k, L"InstallDir", dir, MAX_PATH);
    RegCloseKey(k);
    size_t len = wcslen(dir);
    while (len > 0 && dir[len - 1] == L'\\') dir[--len] = 0;
    return dir[0] && lstrcmpiW(dir, exe) == 0;
}

static void ExePathWithSuffix(wchar_t *out, size_t n, const wchar_t *suffix)
{
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    fmtw(out, n, L"%ls%ls", exe, suffix);
}

static void RecordUpdateFrom(void)
{
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, APP_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) == ERROR_SUCCESS) {
        const wchar_t *v = APP_VERSION_W;
        RegSetValueExW(k, L"UpdatedFrom", 0, REG_SZ, (const BYTE *)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
}

static void OnDownloadResult(HWND hwnd, WPARAM result, BOOL portable);

/* Progress window for an update the user started: closes itself when the download is done. */
static HRESULT CALLBACK ProgressCallback(HWND dlg, UINT msg, WPARAM wp, LPARAM lp, LONG_PTR ref)
{
    static BOOL marquee;
    (void)lp; (void)ref;
    switch (msg) {
    case TDN_CREATED:
        marquee = TRUE;
        SendMessageW(dlg, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 30);
        break;
    case TDN_TIMER:
        if (g_progressHaveResult) {
            SendMessageW(dlg, TDM_CLICK_BUTTON, IDCANCEL, 0);          /* done: close the window */
        } else {
            DWORD done, total;
            Update_GetProgress(&done, &total);
            if (total > 0) {
                if (marquee) {
                    SendMessageW(dlg, TDM_SET_MARQUEE_PROGRESS_BAR, FALSE, 0);
                    SendMessageW(dlg, TDM_SET_PROGRESS_BAR_RANGE, 0, MAKELPARAM(0, 100));
                    marquee = FALSE;
                }
                SendMessageW(dlg, TDM_SET_PROGRESS_BAR_POS, (WPARAM)MulDiv((int)done, 100, (int)total), 0);
            }
        }
        break;
    case TDN_BUTTON_CLICKED:
        if (wp == IDCANCEL && !g_progressHaveResult) Update_CancelDownload();
        break;
    }
    return S_OK;
}

typedef HRESULT (WINAPI *TaskDialogIndirect_t)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);

static TaskDialogIndirect_t GetTaskDialog(void)
{
    HMODULE cc = GetModuleHandleW(L"comctl32.dll");
    return cc ? (TaskDialogIndirect_t)(void *)GetProcAddress(cc, "TaskDialogIndirect") : NULL;
}

/* Downloads, checks and installs the newer version found by the last check.
   manual = TRUE: the user asked (progress window); FALSE: automatic (tray notification). */
static void StartUpdate(HWND hwnd, BOOL manual)
{
    wchar_t dest[MAX_PATH] = L"", title[128];
    BOOL portable = !IsInstalledCopy();
    if (!Update_HasNewer()) return;
    if (Update_IsDownloading()) {
        if (manual)
            MessageBoxW(hwnd, L"Net Speed Meter is already downloading the update. It restarts by itself when it's done.",
                        APP_NAME, MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
        return;
    }
    if (portable) ExePathWithSuffix(dest, ARRAYSIZE(dest), L".new");
    g_updateManual = manual;
    if (!Update_DownloadAsync(portable, dest)) {
        OnDownloadResult(hwnd, UPDATE_FAIL_DOWNLOAD, portable);
        return;
    }
    fmtw(title, ARRAYSIZE(title), L"Updating to Net Speed Meter %ls", Update_LatestDisplay());

    TaskDialogIndirect_t td = manual ? GetTaskDialog() : NULL;
    if (td) {
        TASKDIALOGCONFIG c;
        ZeroMemory(&c, sizeof(c));
        c.cbSize = sizeof(c);
        c.hwndParent = hwnd;
        c.hInstance = g_inst;
        c.dwFlags = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_ALLOW_DIALOG_CANCELLATION;
        c.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        c.pszWindowTitle = APP_NAME;
        c.pszMainIcon = MAKEINTRESOURCEW(IDI_APP);
        c.pszMainInstruction = title;
        c.pszContent = L"Downloading the new version from GitHub. It is checked for integrity, then installed, "
                       L"and Net Speed Meter restarts by itself. Your settings are kept.";
        c.pfCallback = ProgressCallback;
        g_progressActive = TRUE;
        g_progressHaveResult = FALSE;
        td(&c, NULL, NULL, NULL);                 /* returns when the download is done or cancelled */
        g_progressActive = FALSE;
        if (g_progressHaveResult) OnDownloadResult(hwnd, g_progressResult, g_progressPortable);
        /* cancelled: the download stops; its result arrives later and is ignored */
    } else {
        ShowBalloon(BALLOON_INFO, title, L"Downloading the new version. Net Speed Meter restarts by itself in a moment.");
    }
}

/* After a failed update the user started: "Try again" or the download page. Returns TRUE for "Try again". */
static BOOL AskRetry(HWND hwnd, const wchar_t *why)
{
    wchar_t title[128];
    fmtw(title, ARRAYSIZE(title), L"Net Speed Meter couldn't update to %ls", Update_LatestDisplay());
    TaskDialogIndirect_t td = GetTaskDialog();
    if (td) {
        TASKDIALOG_BUTTON buttons[] = { { 100, L"Try again" }, { 101, L"Open the download page" } };
        TASKDIALOGCONFIG c;
        int pressed = 0;
        ZeroMemory(&c, sizeof(c));
        c.cbSize = sizeof(c);
        c.hwndParent = hwnd;
        c.hInstance = g_inst;
        c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
        c.dwCommonButtons = TDCBF_CLOSE_BUTTON;
        c.pszWindowTitle = APP_NAME;
        c.pszMainIcon = TD_WARNING_ICON;
        c.pszMainInstruction = title;
        c.pszContent = why;
        c.cButtons = ARRAYSIZE(buttons);
        c.pButtons = buttons;
        c.nDefaultButton = 100;
        if (SUCCEEDED(td(&c, &pressed, NULL, NULL))) {
            if (pressed == 101) Update_OpenReleasePage();
            return pressed == 100;
        }
    }
    wchar_t msg[500];
    fmtw(msg, ARRAYSIZE(msg), L"%ls.\n\n%ls\n\nTry again?", title, why);
    return MessageBoxW(hwnd, msg, APP_NAME, MB_RETRYCANCEL | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND) == IDRETRY;
}

/* Portable copy: put the verified NetSpeedMeter.exe.new in place of the running exe and restart. */
static BOOL SwapPortableExe(void)
{
    wchar_t exe[MAX_PATH], old[MAX_PATH + 8], fresh[MAX_PATH + 8], cmd[MAX_PATH + 32];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    ExePathWithSuffix(old, ARRAYSIZE(old), L".old");
    ExePathWithSuffix(fresh, ARRAYSIZE(fresh), L".new");

    DeleteFileW(old);
    if (!MoveFileExW(exe, old, MOVEFILE_REPLACE_EXISTING)) return FALSE;      /* a running exe can be renamed */
    if (!MoveFileExW(fresh, exe, MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(old, exe, MOVEFILE_REPLACE_EXISTING);
        return FALSE;
    }
    RecordUpdateFrom();
    fmtw(cmd, ARRAYSIZE(cmd), L"\"%ls\" --after-update", exe);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        MoveFileExW(exe, fresh, MOVEFILE_REPLACE_EXISTING);                     /* roll back */
        MoveFileExW(old, exe, MOVEFILE_REPLACE_EXISTING);
        return FALSE;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return TRUE;
}

static void OnDownloadResult(HWND hwnd, WPARAM result, BOOL portable)
{
    if (result == UPDATE_READY) {
        if (portable) {
            if (SwapPortableExe()) { DestroyWindow(hwnd); return; }   /* the new copy takes over */
            result = UPDATE_FAIL_WRITE;
        } else {
            RecordUpdateFrom();
            /* The installer closes this copy, installs, and starts the new version (silent mode). */
            if ((INT_PTR)ShellExecuteW(NULL, L"open", Update_DownloadedFile(), L"/S", NULL, SW_SHOWNORMAL) > 32)
                return;
            result = UPDATE_FAIL_WRITE;
        }
    }

    /* failed or cancelled */
    if (portable) {
        wchar_t fresh[MAX_PATH + 8];
        ExePathWithSuffix(fresh, ARRAYSIZE(fresh), L".new");
        DeleteFileW(fresh);
    }
    if (result == UPDATE_CANCELLED) return;
    const wchar_t *why =
        result == UPDATE_FAIL_VERIFY ? L"The downloaded file did not pass the integrity check, so it was not installed. Nothing on your PC was changed." :
        result == UPDATE_FAIL_WRITE  ? L"The update could not be saved or started on this PC. If the app is in a protected folder, move it to a folder of your own, or use the installer." :
                                       L"The update could not be downloaded. Please check your internet connection.";
    if (g_updateManual) {
        if (AskRetry(hwnd, why)) StartUpdate(hwnd, TRUE);
    } else {
        lstrcpynW(g_s.autoFailedTag, Update_LatestTag(), ARRAYSIZE(g_s.autoFailedTag));  /* don't retry automatically */
        SaveSettings();
        ShowBalloon(BALLOON_FAILED, L"Net Speed Meter couldn't update itself", L"Click here to try again.");
    }
}

static void OnUpdateResult(HWND hwnd, WPARAM result, BOOL manual)
{
    wchar_t text[700];
    SetPropW(hwnd, L"NetSpeedMeter.UpdateCheck", (HANDLE)(ULONG_PTR)(result + 1));   /* for the Windows check */
    if (result == UPDATE_NEWER) {
        if (manual) {
            StartUpdate(hwnd, TRUE);                    /* "Check for updates now" updates right away */
        } else if (g_s.autoInstall && wcscmp(g_s.autoFailedTag, Update_LatestTag()) != 0) {
            StartUpdate(hwnd, FALSE);
        } else if (wcscmp(g_s.notifiedTag, Update_LatestTag()) != 0) {
            wchar_t title[128], body[200];
            lstrcpynW(g_s.notifiedTag, Update_LatestTag(), ARRAYSIZE(g_s.notifiedTag));
            SaveSettings();
            fmtw(title, ARRAYSIZE(title), L"Net Speed Meter %ls is available", Update_LatestDisplay());
            fmtw(body, ARRAYSIZE(body), L"You have version %ls. Click here to update.", APP_VERSION);
            ShowBalloon(BALLOON_AVAILABLE, title, body);          /* tell once per new version */
        }
    } else if (manual) {
        if (result == UPDATE_NONE)
            fmtw(text, ARRAYSIZE(text), L"You have the latest version (%ls).", APP_VERSION);
        if (result == UPDATE_NONE) {
            MSGBOXPARAMSW p = { sizeof(p) };               /* good news: show the app's own logo */
            p.hwndOwner = hwnd;
            p.hInstance = g_inst;
            p.lpszCaption = APP_NAME;
            p.lpszText = text;
            p.lpszIcon = MAKEINTRESOURCEW(IDI_APP);
            p.dwStyle = MB_OK | MB_USERICON | MB_TOPMOST | MB_SETFOREGROUND;
            MessageBoxIndirectW(&p);
        } else {
            /* say why, so it can be put right, and offer the download page, which always works */
            DWORD status = 0, error = 0;
            wchar_t why[300];
            Update_CheckProblem(&status, &error);
            if (status == 403 || status == 429)
                fmtw(why, ARRAYSIZE(why), L"GitHub is limiting update checks from your internet connection (error %lu). "
                     L"This happens on shared connections, such as mobile data, and usually clears within an hour.", status);
            else if (status >= 400)
                fmtw(why, ARRAYSIZE(why), L"GitHub answered with error %lu. Please try again later.", status);
            else if (status)
                fmtw(why, ARRAYSIZE(why), L"GitHub's answer could not be read (%lu). Please try again later.", status);
            else
                fmtw(why, ARRAYSIZE(why), L"GitHub could not be reached (Windows error %lu). Check that you're online, "
                     L"and that no firewall, VPN or proxy blocks github.com.", error);
            fmtw(text, ARRAYSIZE(text), L"Could not check for updates right now.\n\n%ls\n\n"
                 L"You can also download the latest version from the website. Open the download page?", why);
            if (MessageBoxW(hwnd, text, APP_NAME, MB_YESNO | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND) == IDYES)
                Update_OpenDownloadPage();
        }
    }
}

/* After an update: say so once, and remove leftovers of a portable update. */
static void AfterStartup(void)
{
    HKEY k;
    wchar_t from[32] = L"";
    if (RegOpenKeyExW(HKEY_CURRENT_USER, APP_KEY, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        RegReadString(k, L"UpdatedFrom", from, ARRAYSIZE(from));
        RegDeleteValueW(k, L"UpdatedFrom");
        RegCloseKey(k);
    }
    if (from[0]) {
        WideCharToMultiByte(CP_UTF8, 0, from, -1, g_updatedFrom, sizeof(g_updatedFrom), NULL, NULL);
        if (Update_CompareVersions(APP_VERSION_STR, g_updatedFrom) > 0) {
            wchar_t title[128];
            fmtw(title, ARRAYSIZE(title), L"Updated to Net Speed Meter %ls", APP_VERSION);
            ShowBalloon(BALLOON_UPDATED, title, g_announceAutoUpdate
                ? L"From now on, new versions install automatically (you can change this under Updates). Click here to see what's new."
                : L"Click here to see what's new.");
            g_announceAutoUpdate = FALSE;
        }
    }
    if (g_announceAutoUpdate && Update_IsConfigured())
        ShowBalloon(BALLOON_INFO, L"Net Speed Meter now updates itself",
                    L"New versions install automatically. You can change this under Updates.");
}

static void CleanupOldFiles(void)
{
    wchar_t path[MAX_PATH + 8];
    ExePathWithSuffix(path, ARRAYSIZE(path), L".old");
    DeleteFileW(path);
    ExePathWithSuffix(path, ARRAYSIZE(path), L".new");
    DeleteFileW(path);
}

static void ScheduleUpdateCheck(HWND hwnd, UINT delayMs)
{
    KillTimer(hwnd, TIMER_UPDATE);
    if (g_s.autoUpdate && Update_IsConfigured())
        SetTimer(hwnd, TIMER_UPDATE, delayMs, NULL);
}

/* ------------------------------------------------------------------------- */
/* Data limit dialog                                                         */
/* ------------------------------------------------------------------------- */

static HWND g_limitDlg;                                 /* the dialog while it is open */

static void DayToSystemTime(int32_t day, SYSTEMTIME *st)
{
    int y, m, d;
    Usage_YMDFromDay(day, &y, &m, &d);
    ZeroMemory(st, sizeof(*st));
    st->wYear = (WORD)y;
    st->wMonth = (WORD)m;
    st->wDay = (WORD)d;
}

/* Only the boxes that belong to the chosen kind of limit can be typed in. */
static void LimitDlgEnable(HWND dlg)
{
    BOOL monthly = IsDlgButtonChecked(dlg, IDC_LIMIT_MONTHLY) == BST_CHECKED;
    BOOL pack = IsDlgButtonChecked(dlg, IDC_LIMIT_PACK) == BST_CHECKED;
    EnableWindow(GetDlgItem(dlg, IDC_LIMIT_DAY), monthly);
    EnableWindow(GetDlgItem(dlg, IDC_LIMIT_DAYS), pack);
    EnableWindow(GetDlgItem(dlg, IDC_LIMIT_START), pack);
}

static BOOL LimitDlgError(HWND dlg, int focus, const wchar_t *msg)
{
    SetDlgItemTextW(dlg, IDC_LIMIT_ERROR, msg);
    HWND c = GetDlgItem(dlg, focus);
    SetFocus(c);
    SendMessageW(c, EM_SETSEL, 0, -1);
    MessageBeep(MB_ICONWARNING);
    return FALSE;
}

/* Checks the boxes and saves the limit; FALSE (with a message in the dialog) if something is off. */
static BOOL LimitDlgSave(HWND dlg)
{
    wchar_t text[32], *end = NULL;
    GetDlgItemTextW(dlg, IDC_LIMIT_AMOUNT, text, ARRAYSIZE(text));
    for (wchar_t *c = text; *c; c++) if (*c == L',') *c = L'.';   /* "1,5" means 1.5 */
    double amount = wcstod(text, &end);
    while (end && (*end == L' ' || *end == L'\t')) end++;
    if (!text[0] || !end || *end || amount <= 0)
        return LimitDlgError(dlg, IDC_LIMIT_AMOUNT, L"Enter the limit as a number, for example 10 or 1.5.");
    BOOL gb = SendDlgItemMessageW(dlg, IDC_LIMIT_UNIT, CB_GETCURSEL, 0, 0) == 0;
    double mb = gb ? amount * 1024.0 : amount;
    if (mb < 1 || mb > 4000000000.0)
        return LimitDlgError(dlg, IDC_LIMIT_AMOUNT, L"Enter a limit between 1 MB and about 3,800 TB.");

    int kind = IsDlgButtonChecked(dlg, IDC_LIMIT_DAILY) == BST_CHECKED ? LIMIT_DAILY
             : IsDlgButtonChecked(dlg, IDC_LIMIT_PACK) == BST_CHECKED  ? LIMIT_PACK : LIMIT_MONTHLY;
    BOOL ok = FALSE;
    int day = g_s.limitDay, days = g_s.limitDays, start = g_s.limitStart;
    int32_t today = Today();
    if (kind == LIMIT_MONTHLY) {
        day = (int)GetDlgItemInt(dlg, IDC_LIMIT_DAY, &ok, FALSE);
        if (!ok || day < 1 || day > 31)
            return LimitDlgError(dlg, IDC_LIMIT_DAY, L"Enter the day of the month your data restarts on, from 1 to 31.");
    } else if (kind == LIMIT_PACK) {
        days = (int)GetDlgItemInt(dlg, IDC_LIMIT_DAYS, &ok, FALSE);
        if (!ok || days < 1 || days > 60)
            return LimitDlgError(dlg, IDC_LIMIT_DAYS, L"Enter how many days the pack lasts, from 1 to 60.");
        SYSTEMTIME st = { 0 };
        if (SendDlgItemMessageW(dlg, IDC_LIMIT_START, DTM_GETSYSTEMTIME, 0, (LPARAM)&st) != GDT_VALID)
            return LimitDlgError(dlg, IDC_LIMIT_START, L"Choose the day you got the pack.");
        start = Usage_DayFromYMD(st.wYear, st.wMonth, st.wDay);
        if (start > today || start < today - 59)       /* Windows answers for the last 60 days */
            return LimitDlgError(dlg, IDC_LIMIT_START, L"Choose a start day in the last 60 days.");
    }

    wchar_t net[64] = L"";
    LRESULT sel = SendDlgItemMessageW(dlg, IDC_LIMIT_NET, CB_GETCURSEL, 0, 0);
    if (sel > 0 && SendDlgItemMessageW(dlg, IDC_LIMIT_NET, CB_GETLBTEXTLEN, (WPARAM)sel, 0) < 64)
        SendDlgItemMessageW(dlg, IDC_LIMIT_NET, CB_GETLBTEXT, (WPARAM)sel, (LPARAM)net);

    DWORD newMB = (DWORD)(mb + 0.5);
    BOOL changed = kind != g_s.limitKind || newMB != g_s.limitMB || day != g_s.limitDay ||
                   days != g_s.limitDays || start != g_s.limitStart || wcscmp(net, g_s.limitNet);
    g_s.limitKind = kind;
    g_s.limitMB = newMB;
    g_s.limitDay = day;
    g_s.limitDays = days;
    g_s.limitStart = start;
    lstrcpynW(g_s.limitNet, net, ARRAYSIZE(g_s.limitNet));
    g_s.limitWarn = IsDlgButtonChecked(dlg, IDC_LIMIT_WARN) == BST_CHECKED;
    if (changed) {                                    /* warnings start over for a new limit */
        g_s.limitAlertStart = 0;
        g_s.limitAlertLevel = 0;
        g_limitRead = FALSE;
    }
    SaveSettings();
    return TRUE;
}

static INT_PTR CALLBACK LimitDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG: {
        g_limitDlg = dlg;
        SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);
        SendMessageW(dlg, WM_SETICON, ICON_BIG, (LPARAM)g_iconLarge);

        /* the limit: in GB when it is 1 GB or more */
        DWORD mb = LimitSet() ? g_s.limitMB : 10 * 1024;
        wchar_t text[32];
        SendDlgItemMessageW(dlg, IDC_LIMIT_UNIT, CB_ADDSTRING, 0, (LPARAM)L"GB");
        SendDlgItemMessageW(dlg, IDC_LIMIT_UNIT, CB_ADDSTRING, 0, (LPARAM)L"MB");
        if (mb >= 1024) {
            fmtw(text, ARRAYSIZE(text), L"%.2f", mb / 1024.0);
            size_t n = wcslen(text);                  /* 10.00 -> 10, 1.50 -> 1.5 */
            while (n && text[n - 1] == L'0') text[--n] = 0;
            if (n && text[n - 1] == L'.') text[--n] = 0;
            SendDlgItemMessageW(dlg, IDC_LIMIT_UNIT, CB_SETCURSEL, 0, 0);
        } else {
            fmtw(text, ARRAYSIZE(text), L"%lu", (unsigned long)mb);
            SendDlgItemMessageW(dlg, IDC_LIMIT_UNIT, CB_SETCURSEL, 1, 0);
        }
        SetDlgItemTextW(dlg, IDC_LIMIT_AMOUNT, text);

        /* networks used lately, so a phone's hotspot can be picked */
        HWND net = GetDlgItem(dlg, IDC_LIMIT_NET);
        SendMessageW(net, CB_ADDSTRING, 0, (LPARAM)L"All networks");
        for (int i = 0; i < g_netCount; i++) SendMessageW(net, CB_ADDSTRING, 0, (LPARAM)g_nets[i].name);
        LRESULT sel = 0;
        if (g_s.limitNet[0]) {
            sel = SendMessageW(net, CB_FINDSTRINGEXACT, 0, (LPARAM)g_s.limitNet);
            if (sel == CB_ERR) sel = SendMessageW(net, CB_ADDSTRING, 0, (LPARAM)g_s.limitNet);
        }
        SendMessageW(net, CB_SETCURSEL, (WPARAM)(sel == CB_ERR ? 0 : sel), 0);

        int kind = LimitSet() ? g_s.limitKind : LIMIT_MONTHLY;
        CheckRadioButton(dlg, IDC_LIMIT_DAILY, IDC_LIMIT_PACK,
                         kind == LIMIT_DAILY ? IDC_LIMIT_DAILY : kind == LIMIT_PACK ? IDC_LIMIT_PACK : IDC_LIMIT_MONTHLY);
        SetDlgItemInt(dlg, IDC_LIMIT_DAY, (UINT)g_s.limitDay, FALSE);
        SetDlgItemInt(dlg, IDC_LIMIT_DAYS, (UINT)g_s.limitDays, FALSE);
        SendDlgItemMessageW(dlg, IDC_LIMIT_DAY, EM_LIMITTEXT, 2, 0);
        SendDlgItemMessageW(dlg, IDC_LIMIT_DAYS, EM_LIMITTEXT, 2, 0);

        /* a pack can have started up to 59 days ago */
        int32_t today = Today();
        SYSTEMTIME range[2], st;
        DayToSystemTime(today - 59, &range[0]);
        DayToSystemTime(today, &range[1]);
        SendDlgItemMessageW(dlg, IDC_LIMIT_START, DTM_SETRANGE, GDTR_MIN | GDTR_MAX, (LPARAM)range);
        int32_t start = g_s.limitKind == LIMIT_PACK && g_s.limitStart >= today - 59 && g_s.limitStart <= today
                      ? g_s.limitStart : today;
        DayToSystemTime(start, &st);
        SendDlgItemMessageW(dlg, IDC_LIMIT_START, DTM_SETSYSTEMTIME, GDT_VALID, (LPARAM)&st);

        CheckDlgButton(dlg, IDC_LIMIT_WARN, g_s.limitWarn ? BST_CHECKED : BST_UNCHECKED);
        EnableWindow(GetDlgItem(dlg, IDC_LIMIT_REMOVE), LimitSet());
        LimitDlgEnable(dlg);
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_LIMIT_DAILY: case IDC_LIMIT_MONTHLY: case IDC_LIMIT_PACK:
            if (HIWORD(wp) == BN_CLICKED) LimitDlgEnable(dlg);
            return TRUE;
        case IDOK:
            if (LimitDlgSave(dlg)) EndDialog(dlg, IDOK);
            return TRUE;
        case IDC_LIMIT_REMOVE:
            g_s.limitKind = LIMIT_NONE;
            g_s.limitAlertStart = g_s.limitAlertLevel = 0;
            g_limitRead = FALSE;
            SaveSettings();
            EndDialog(dlg, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void EditDataLimit(HWND hwnd)
{
    if (g_limitDlg) { SetForegroundWindow(g_limitDlg); return; }   /* one at a time */
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_DATE_CLASSES };
    InitCommonControlsEx(&icc);
    RefreshUsageSoon();                                 /* fresh network names for the list */
    INT_PTR r = DialogBoxParamW(g_inst, MAKEINTRESOURCEW(IDD_LIMIT), hwnd, LimitDlgProc, 0);
    g_limitDlg = NULL;
    if (r == IDOK) {
        Relayout(hwnd);
        RefreshUsageSoon();
        InvalidateRect(hwnd, NULL, FALSE);
        TrayUpdate();
        RefreshUsageWindow(FALSE);
    }
}

static void OnCommand(HWND hwnd, UINT cmd)
{
    switch (cmd) {
    case IDM_SHOW:       g_s.showWidget = !g_s.showWidget; GuardTick(hwnd); break;
    case IDM_TOPMOST:
        g_s.topMost = !g_s.topMost;
        SetWindowPos(hwnd, g_s.topMost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        break;
    case IDM_LOCK:       g_s.locked = !g_s.locked; break;
    case IDM_FULLSCREEN: g_s.hideFullscreen = !g_s.hideFullscreen; GuardTick(hwnd); break;
    case IDM_STARTUP:    SetStartup(!StartupEnabled()); break;
    case IDM_UNIT_BYTES: g_s.bits = 0; InvalidateRect(hwnd, NULL, FALSE); TrayUpdate(); break;
    case IDM_UNIT_BITS:  g_s.bits = 1; InvalidateRect(hwnd, NULL, FALSE); TrayUpdate(); break;
    case IDM_SIZE_S: case IDM_SIZE_M: case IDM_SIZE_L:
        g_s.size = (int)(cmd - IDM_SIZE_S); Relayout(hwnd); break;
    case IDM_LAYOUT_2:   g_s.oneLine = 0; Relayout(hwnd); break;
    case IDM_LAYOUT_1:   g_s.oneLine = 1; Relayout(hwnd); break;
    case IDM_THEME_AUTO: case IDM_THEME_DARK: case IDM_THEME_LIGHT:
        g_s.theme = (int)(cmd - IDM_THEME_AUTO); InvalidateRect(hwnd, NULL, FALSE); RefreshUsageWindow(TRUE); break;
    case IDM_USAGE_SHOW:
        g_s.showUsage = !g_s.showUsage;
        Relayout(hwnd);
        if (g_s.showUsage) RefreshUsageSoon();
        TrayUpdate();
        break;
    case IDM_USAGE_STATS:   OpenUsageWindow(); break;
    case IDM_USAGE_LIMIT:   EditDataLimit(hwnd); break;
    case IDM_USAGE_WINDOWS: ShellExecuteW(NULL, L"open", L"ms-settings:datausage", NULL, NULL, SW_SHOWNORMAL); break;
    case IDM_TASKBAR:    if (g_s.dock) MoveOffTaskbar(hwnd); else MoveToTaskbar(hwnd); break;
    case IDM_TASKBAR_ON: MoveToTaskbar(hwnd); break;
    case IDM_RESETPOS:   g_s.showWidget = 1; MoveOffTaskbar(hwnd); GuardTick(hwnd); break;
    case IDM_RESETTOTALS: g_totalDown = g_totalUp = 0; TrayUpdate(); break;
    case IDM_ABOUT:      ShowAbout(hwnd); break;
    case IDM_UPDATE_INSTALL: StartUpdate(hwnd, TRUE); break;
    case IDM_UPDATE_CHECK:
    case IDM_CHECK_NOW:
        g_manualCheckPending = TRUE;   /* if a check is already running, its result is shown */
        Update_CheckAsync(TRUE);
        break;
    case IDM_UPDATE_AUTO:
        g_s.autoUpdate = !g_s.autoUpdate;
        ScheduleUpdateCheck(hwnd, 5000);
        break;
    case IDM_UPDATE_AUTOINSTALL:
        g_s.autoInstall = !g_s.autoInstall;
        g_s.autoFailedTag[0] = 0;
        if (g_s.autoInstall && !g_s.autoUpdate) {      /* installing automatically needs the daily check */
            g_s.autoUpdate = 1;
            ScheduleUpdateCheck(hwnd, 5000);
        }
        break;
    case IDM_WHATSNEW:   Update_OpenReleaseNotes(APP_VERSION_STR); break;
    case IDM_WEBSITE:    Update_OpenProjectPage(); break;
    case IDM_EXIT:       DestroyWindow(hwnd); return;
    default:
        if (cmd >= IDM_OPACITY_BASE + 4 && cmd <= IDM_OPACITY_BASE + 10) {
            g_s.opacity = (int)(cmd - IDM_OPACITY_BASE) * 10;
            SetLayeredWindowAttributes(hwnd, 0, (BYTE)(g_s.opacity * 255 / 100), LWA_ALPHA);
        } else if (cmd == IDM_ADAPTER_AUTO) {
            g_s.adapter = 0;
        } else if (cmd >= IDM_ADAPTER_BASE && cmd < IDM_ADAPTER_BASE + (UINT)g_menuLuidCount) {
            g_s.adapter = g_menuLuids[cmd - IDM_ADAPTER_BASE];
        }
        break;
    }
    SaveSettings();
}

static void ShowMenu(HWND hwnd)
{
    if (g_limitDlg) { SetForegroundWindow(g_limitDlg); return; }   /* finish the Data limit dialog first */
    POINT pt;
    GetCursorPos(&pt);

    HMENU m = CreatePopupMenu();
    if (Update_IsDownloading()) {
        AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"\x2B06  Downloading update\x2026");
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    } else if (Update_HasNewer()) {
        wchar_t label[96];
        fmtw(label, ARRAYSIZE(label), L"\x2B06  Update to version %ls now", Update_LatestDisplay());
        AppendMenuW(m, MF_STRING, IDM_UPDATE_INSTALL, label);
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    }
    AddCheck(m, IDM_SHOW, L"Show widget", g_s.showWidget);
    AddCheck(m, IDM_TOPMOST, L"Always on top", g_s.topMost || g_s.dock);
    if (g_s.dock) EnableMenuItem(m, IDM_TOPMOST, MF_BYCOMMAND | MF_GRAYED);   /* on the taskbar it must be */
    AddCheck(m, IDM_LOCK, L"Lock position", g_s.locked);
    AddCheck(m, IDM_FULLSCREEN, L"Hide during full-screen apps", g_s.hideFullscreen);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);

    HMENU mu = CreatePopupMenu();
    AppendMenuW(mu, MF_STRING, IDM_UNIT_BYTES, L"Bytes  (KB/s, MB/s)");
    AppendMenuW(mu, MF_STRING, IDM_UNIT_BITS, L"Bits  (Kbps, Mbps)");
    CheckMenuRadioItem(mu, IDM_UNIT_BYTES, IDM_UNIT_BITS, g_s.bits ? IDM_UNIT_BITS : IDM_UNIT_BYTES, MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)mu, L"Units");

    HMENU ms = CreatePopupMenu();
    AppendMenuW(ms, MF_STRING, IDM_SIZE_S, L"Small");
    AppendMenuW(ms, MF_STRING, IDM_SIZE_M, L"Medium");
    AppendMenuW(ms, MF_STRING, IDM_SIZE_L, L"Large");
    CheckMenuRadioItem(ms, IDM_SIZE_S, IDM_SIZE_L, IDM_SIZE_S + (UINT)g_s.size, MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)ms, L"Text size");

    HMENU ml = CreatePopupMenu();
    AppendMenuW(ml, MF_STRING, IDM_LAYOUT_2, L"Two rows");
    AppendMenuW(ml, MF_STRING, IDM_LAYOUT_1, L"One row");
    CheckMenuRadioItem(ml, IDM_LAYOUT_2, IDM_LAYOUT_1, g_s.oneLine ? IDM_LAYOUT_1 : IDM_LAYOUT_2, MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)ml, L"Layout");

    HMENU mt = CreatePopupMenu();
    AppendMenuW(mt, MF_STRING, IDM_THEME_AUTO, L"Match Windows");
    AppendMenuW(mt, MF_STRING, IDM_THEME_DARK, L"Dark");
    AppendMenuW(mt, MF_STRING, IDM_THEME_LIGHT, L"Light");
    CheckMenuRadioItem(mt, IDM_THEME_AUTO, IDM_THEME_LIGHT, IDM_THEME_AUTO + (UINT)g_s.theme, MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)mt, L"Theme");

    HMENU mo = CreatePopupMenu();
    for (int p = 100; p >= 40; p -= 10) {
        wchar_t label[8];
        fmtw(label, 8, L"%d%%", p);
        AppendMenuW(mo, MF_STRING, IDM_OPACITY_BASE + (UINT)(p / 10), label);
    }
    CheckMenuRadioItem(mo, IDM_OPACITY_BASE + 4, IDM_OPACITY_BASE + 10,
                       IDM_OPACITY_BASE + (UINT)((g_s.opacity + 5) / 10), MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)mo, L"Opacity");

    AppendMenuW(m, MF_POPUP, (UINT_PTR)BuildAdapterMenu(), L"Network adapter");

    HMENU md = CreatePopupMenu();
    AddCheck(md, IDM_USAGE_SHOW, L"Show today and last 7 days on the widget", g_s.showUsage);
    AppendMenuW(md, MF_SEPARATOR, 0, NULL);
    AppendMenuW(md, MF_STRING, IDM_USAGE_STATS, L"Last 30 days\x2026\tDouble-click");
    AppendMenuW(md, MF_STRING | (LimitSet() ? MF_CHECKED : 0), IDM_USAGE_LIMIT, L"Data limit\x2026");
    AppendMenuW(md, MF_STRING, IDM_USAGE_WINDOWS, L"Windows data usage settings");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)md, L"Data usage");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_TASKBAR, g_s.dock ? L"Move off the taskbar" : L"Move onto taskbar");
    AppendMenuW(m, MF_STRING, IDM_RESETPOS, L"Reset position");
    AppendMenuW(m, MF_STRING, IDM_RESETTOTALS, L"Reset session totals");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AddCheck(m, IDM_STARTUP, L"Start with Windows", StartupEnabled());
    if (Update_IsConfigured()) {
        HMENU mh = CreatePopupMenu();
        wchar_t whatsNew[64];
        AppendMenuW(mh, MF_STRING, IDM_UPDATE_CHECK, L"Check for updates now");
        AddCheck(mh, IDM_UPDATE_AUTO, L"Check automatically (once a day)", g_s.autoUpdate);
        AddCheck(mh, IDM_UPDATE_AUTOINSTALL, L"Install updates automatically", g_s.autoInstall);
        AppendMenuW(mh, MF_SEPARATOR, 0, NULL);
        fmtw(whatsNew, ARRAYSIZE(whatsNew), L"What's new in version %ls", APP_VERSION);
        AppendMenuW(mh, MF_STRING, IDM_WHATSNEW, whatsNew);
        AppendMenuW(mh, MF_STRING, IDM_WEBSITE, L"Project website (source code)");
        AppendMenuW(m, MF_POPUP, (UINT_PTR)mh, L"Updates");
    }
    AppendMenuW(m, MF_STRING, IDM_ABOUT, L"About");
    AppendMenuW(m, MF_STRING, IDM_EXIT, L"Exit");

    /* the menu only closes on an outside click if our window is in the foreground,
       so lift WS_EX_NOACTIVATE while it is open */
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex & ~(LONG_PTR)WS_EX_NOACTIVATE);
    SetForegroundWindow(hwnd);
    UINT cmd = (UINT)TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, GetWindowLongPtrW(hwnd, GWL_EXSTYLE) | WS_EX_NOACTIVATE);
    DestroyMenu(m);
    if (cmd) OnCommand(hwnd, cmd);
}

/* Let pop-up menus follow the Windows dark/light setting (Windows 10 1903+). */
static void EnableDarkMenus(void)
{
    typedef LONG (WINAPI *RtlGetVersion_t)(PRTL_OSVERSIONINFOW);
    typedef int  (WINAPI *SetPreferredAppMode_t)(int);
    typedef void (WINAPI *FlushMenuThemes_t)(void);
    RTL_OSVERSIONINFOW vi = { sizeof(vi) };
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    RtlGetVersion_t rgv = ntdll ? (RtlGetVersion_t)(void *)GetProcAddress(ntdll, "RtlGetVersion") : NULL;
    if (!rgv || rgv(&vi) != 0 || vi.dwMajorVersion < 10 || vi.dwBuildNumber < 18362) return;
    HMODULE ux = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!ux) return;
    SetPreferredAppMode_t setMode = (SetPreferredAppMode_t)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(135));
    FlushMenuThemes_t flush = (FlushMenuThemes_t)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(136));
    if (setMode) setMode(1 /* AllowDark: follow system */);
    if (flush) flush();
}

/* ------------------------------------------------------------------------- */
/* Window procedure                                                          */
/* ------------------------------------------------------------------------- */

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        SetTimer(hwnd, TIMER_SAMPLE, 1000, NULL);
        SetTimer(hwnd, TIMER_GUARD, 100, NULL);   /* backstop for the foreground hook */
        return 0;

    case WM_TIMER:
        if (wp == TIMER_SAMPLE) {
            Sample();
            if (IsWindowVisible(hwnd)) InvalidateRect(hwnd, NULL, FALSE);
            if (!g_trayAdded) TrayAdd(hwnd);   /* tray not ready at logon? keep trying */
            TrayUpdate();
            RefreshUsageWindow(FALSE);
            UsageTick();
            /* on the taskbar: read its buttons every few seconds as well (a new app button on a
               left-aligned taskbar moves no window that DockApply watches) */
            if (g_s.dock && g_dockTb && IsWindowVisible(hwnd) && GetTickCount() - g_tbAskedAt > 3000)
                AskTaskbarItems(g_dockTb);
        } else if (wp == TIMER_GUARD) {
            DockApply(hwnd);
            GuardTick(hwnd);
        } else if (wp == TIMER_GUARD_FAST) {
            GuardTick(hwnd);
            if ((LONG)(GetTickCount() - g_fastGuardUntil) >= 0) KillTimer(hwnd, TIMER_GUARD_FAST);
        } else if (wp == TIMER_UPDATE) {
            Update_CheckAsync(FALSE);
            ScheduleUpdateCheck(hwnd, UPDATE_INTERVAL_MS);
        } else if (wp == TIMER_CLEANUP) {
            KillTimer(hwnd, TIMER_CLEANUP);
            CleanupOldFiles();                 /* second try, once the previous copy has fully exited */
        }
        return 0;

    case WM_PAINT:
        Paint(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_NCHITTEST:
        return g_s.locked ? HTCLIENT : HTCAPTION;

    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_NCLBUTTONDBLCLK:
    case WM_LBUTTONDBLCLK:
        OpenUsageWindow();                     /* double-click: data usage, last 30 days */
        return 0;

    case WM_NCRBUTTONDOWN:          /* don't let Windows start its title-bar right-click handling */
        return 0;

    case WM_RBUTTONUP:
    case WM_NCRBUTTONUP:
    case WM_CONTEXTMENU:
        ShowMenu(hwnd);
        return 0;

    case WM_ENTERSIZEMOVE:
        g_moving = TRUE;
        return 0;

    case WM_MOVING: {
        RECT *r = (RECT *)lp;
        POINT mid = { (r->left + r->right) / 2, (r->top + r->bottom) / 2 };
        TaskbarInfo over;
        if (Taskbar_AtPoint(mid, &over) && !over.hidden) {   /* over a taskbar: line up on it */
            DragOverTaskbar(r);
            return TRUE;
        }
        MONITORINFO mi = { sizeof(mi) };
        GetMonitorInfoW(MonitorFromRect(r, MONITOR_DEFAULTTONEAREST), &mi);
        int snap = S(10), w = r->right - r->left, h = r->bottom - r->top;
        const RECT *areas[2] = { &mi.rcWork, &mi.rcMonitor };
        for (int i = 0; i < 2; i++) {
            const RECT *a = areas[i];
            if (abs(r->left - a->left) < snap)     { r->left = a->left;     r->right = r->left + w; }
            if (abs(r->right - a->right) < snap)   { r->right = a->right;   r->left = r->right - w; }
            if (abs(r->top - a->top) < snap)       { r->top = a->top;       r->bottom = r->top + h; }
            if (abs(r->bottom - a->bottom) < snap) { r->bottom = a->bottom; r->top = r->bottom - h; }
        }
        return TRUE;
    }

    case WM_EXITSIZEMOVE:
        g_moving = FALSE;
        if (!DockWhereItIs(hwnd)) {          /* dropped on a taskbar: stay there; elsewhere: free */
            g_s.dock = DOCK_NONE;
            g_dockHidden = FALSE;
            RemovePropW(hwnd, L"NetSpeedMeter.Dock");
            SavePosition(hwnd);
        }
        return 0;

    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        g_dpi = HIWORD(wp);
        ComputeLayout();
        SetWindowPos(hwnd, NULL, r->left, r->top, g_w, g_h, SWP_NOZORDER | SWP_NOACTIVATE);
        ApplyRegion(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        DockApply(hwnd);
        return 0;
    }

    case WM_DISPLAYCHANGE:
        if (g_s.dock) DockApply(hwnd); else EnsureOnScreen(hwnd);
        return 0;

    case WM_SETTINGCHANGE:
        if (lp && !wcscmp((const wchar_t *)lp, L"ImmersiveColorSet")) {
            g_systemLight = ReadSystemLight();
            EnableDarkMenus();                 /* menus follow the new dark/light setting */
            InvalidateRect(hwnd, NULL, FALSE);
            RefreshUsageWindow(TRUE);
        } else if (wp == SPI_SETWORKAREA) {   /* the taskbar moved, resized or changed auto-hide */
            if (g_s.dock) DockApply(hwnd); else EnsureOnScreen(hwnd);
        }
        return 0;

    case WM_TRAYICON:
        switch (LOWORD(lp)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            g_s.showWidget = !g_s.showWidget;
            if (g_s.showWidget) EnsureOnScreen(hwnd);
            GuardTick(hwnd);
            SaveSettings();
            break;
        case WM_CONTEXTMENU:
            ShowMenu(hwnd);
            break;
        case NIN_BALLOONUSERCLICK:
            if (g_balloonKind == BALLOON_AVAILABLE || g_balloonKind == BALLOON_FAILED) StartUpdate(hwnd, TRUE);
            else if (g_balloonKind == BALLOON_UPDATED) Update_OpenReleaseNotes(APP_VERSION_STR);
            else if (g_balloonKind == BALLOON_LIMIT) OpenUsageWindow();
            break;
        }
        return 0;

    case WM_APP_DOWNLOAD:
        if (g_progressActive) {                /* the progress window closes and handles it */
            g_progressResult = wp;
            g_progressPortable = lp != 0;
            g_progressHaveResult = TRUE;
        } else {
            OnDownloadResult(hwnd, wp, lp != 0);
        }
        return 0;

    case WM_APP_UPDATE: {
        BOOL manual = lp != 0 || g_manualCheckPending;
        g_manualCheckPending = FALSE;
        OnUpdateResult(hwnd, wp, manual);
        return 0;
    }

    case WM_APP_SHOW:
        g_s.showWidget = 1;
        EnsureOnScreen(hwnd);
        GuardTick(hwnd);
        SaveSettings();
        return 0;

    case WM_COMMAND:
        if (!lp) OnCommand(hwnd, LOWORD(wp));   /* a menu command (lParam is 0, not a control) */
        return 0;

    case WM_APP_TASKBAR: {                 /* the buttons on the taskbar, from taskbar.c */
        TaskbarItems *items = (TaskbarItems *)lp;
        if (!items) return 0;
        if (g_tbItems) HeapFree(GetProcessHeap(), 0, g_tbItems);
        g_tbItems = items;
        ULONG_PTR seen = SUCCEEDED(items->hr) ? (ULONG_PTR)items->count + 1 : 0;   /* for the Windows check */
        if ((ULONG_PTR)GetPropW(hwnd, L"NetSpeedMeter.TaskbarItems") != seen)
            SetPropW(hwnd, L"NetSpeedMeter.TaskbarItems", (HANDLE)seen);
        DockApply(hwnd);
        return 0;
    }

    case WM_APP_USAGE: {
        SysUsage *r = (SysUsage *)lp;
        g_usageHr = r->hr;
        if (SUCCEEDED(r->hr)) {
            if (r->full) {
                Usage_Clear(&g_usage);
                for (int i = 0; i < SYS_DAYS; i++) Usage_Add(&g_usage, r->firstDay + i, r->dayDown[i], r->dayUp[i]);
                memcpy(g_nets, r->nets, sizeof(g_nets));
                g_netCount = r->netCount;
                g_netsLeftOut = r->leftOut;
                g_usageDay = r->today;
            }
            Usage_Set(&g_usage, r->today, r->todayDown, r->todayUp);
            g_usageState = USAGE_READ;
            if (r->limit.active && r->limitRead) {
                g_limitUsed = r->limitDown + r->limitUp;
                g_limitReadStart = r->limit.startDay;
                g_limitRead = TRUE;
            }
        } else if (r->full || g_usageState != USAGE_READ) {
            g_usageState = USAGE_UNAVAILABLE;           /* keep earlier numbers if only today failed */
        }
        /* for the automated Windows check (tests/windows_check.ps1): result and network count */
        SetPropW(hwnd, L"NetSpeedMeter.UsageResult", (HANDLE)(ULONG_PTR)(ULONG)r->hr);
        SetPropW(hwnd, L"NetSpeedMeter.UsageProfiles", (HANDLE)(ULONG_PTR)(ULONG)(r->profiles + 1));
        SetPropW(hwnd, L"NetSpeedMeter.UsageToday", (HANDLE)(ULONG_PTR)(r->todayDown + r->todayUp));
        SetPropW(hwnd, L"NetSpeedMeter.UsageStep", (HANDLE)(ULONG_PTR)(ULONG)r->failedStep);
        SetPropW(hwnd, L"NetSpeedMeter.UsageLeftOut", (HANDLE)(ULONG_PTR)(ULONG)(r->leftOut + 1));
        HeapFree(GetProcessHeap(), 0, r);
        if (IsWindowVisible(hwnd)) InvalidateRect(hwnd, NULL, FALSE);
        TrayUpdate();
        RefreshUsageWindow(FALSE);
        CheckLimitAlerts();
        return 0;
    }

    case WM_ENDSESSION:
        if (wp) {
            SaveSettings();
            if (lp & ENDSESSION_CLOSEAPP)      /* an installer/updater asked us to close */
                DestroyWindow(hwnd);
        }
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_SAMPLE);
        KillTimer(hwnd, TIMER_GUARD);
        KillTimer(hwnd, TIMER_GUARD_FAST);
        if (g_foregroundHook) { UnhookWinEvent(g_foregroundHook); g_foregroundHook = NULL; }
        if (g_uWnd) DestroyWindow(g_uWnd);
        RemovePropW(hwnd, L"NetSpeedMeter.UsageResult");
        RemovePropW(hwnd, L"NetSpeedMeter.UsageProfiles");
        RemovePropW(hwnd, L"NetSpeedMeter.UsageToday");
        RemovePropW(hwnd, L"NetSpeedMeter.UsageStep");
        RemovePropW(hwnd, L"NetSpeedMeter.UsageLeftOut");
        RemovePropW(hwnd, L"NetSpeedMeter.Dock");
        RemovePropW(hwnd, L"NetSpeedMeter.TaskbarItems");
        RemovePropW(hwnd, L"NetSpeedMeter.UpdateCheck");
        if (g_trayAdded) {
            g_nid.uFlags = 0;
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
        }
        SaveSettings();
        PostQuitMessage(0);
        return 0;

    default:
        if (msg == g_msgTaskbarCreated && g_msgTaskbarCreated) {   /* Explorer restarted */
            TrayAdd(hwnd);
            g_dockTb = NULL;                   /* a new taskbar: read its buttons again */
            DockApply(hwnd);
            return 0;
        }
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ------------------------------------------------------------------------- */
/* Entry point                                                               */
/* ------------------------------------------------------------------------- */

static HICON LoadAppIcon(int metric)
{
    HICON icon = NULL;
    if (FAILED(LoadIconMetric(g_inst, MAKEINTRESOURCEW(IDI_APP), metric, &icon)) || !icon) {
        int cx = GetSystemMetrics(metric == LIM_SMALL ? SM_CXSMICON : SM_CXICON);
        icon = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, cx, cx, LR_DEFAULTCOLOR);
    }
    return icon;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmdLine, int nShow)
{
    (void)hPrev; (void)nShow;
    g_inst = hInst;
    BOOL afterUpdate = cmdLine && wcsstr(cmdLine, L"--after-update") != NULL;

    HANDLE mutex = CreateMutexW(NULL, TRUE, MUTEX_NAME);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (afterUpdate && mutex) {
            /* started by the previous version during an update: wait until it has closed */
            DWORD w = WaitForSingleObject(mutex, 20000);
            if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) return 0;
        } else {
            HWND other = FindWindowW(WND_CLASS, NULL);
            if (other) PostMessageW(other, WM_APP_SHOW, 0, 0);
            return 0;
        }
    }

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    EnableDarkMenus();

    QueryPerformanceFrequency(&g_freq);
    g_firstRun = !LoadSettings();
    g_systemLight = ReadSystemLight();
    DeleteOldUsageFile();

    /* v1.3: automatic updates become the default. Keep an explicit "no" from the installer. */
    if (g_settingsVersion < 2) {
        if (!g_installerChoice || g_s.autoUpdate) {
            g_announceAutoUpdate = !g_firstRun && !(g_s.autoUpdate && g_s.autoInstall);
            g_s.autoUpdate = 1;
            g_s.autoInstall = 1;
        }
        g_s.autoFailedTag[0] = 0;
    }

    if (g_firstRun && !g_installerChoice) {
        SetStartup(TRUE);                 /* portable copy: run always, start with Windows by default */
    } else if (RunValueExists()) {
        WriteRunValue();                  /* keep the path right if the .exe was moved */
    }

    g_iconSmall = LoadAppIcon(LIM_SMALL);
    g_iconLarge = LoadAppIcon(LIM_LARGE);
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = g_iconLarge;
    wc.hIconSm = g_iconSmall;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = WND_CLASS;
    wc.style = CS_DBLCLKS;
    RegisterClassExW(&wc);

    DWORD ex = WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | (g_s.topMost ? WS_EX_TOPMOST : 0);
    g_hwnd = CreateWindowExW(ex, WND_CLASS, APP_NAME, WS_POPUP,
                             g_s.hasPos ? g_s.x : 0, g_s.hasPos ? g_s.y : 0, 10, 10,
                             NULL, NULL, hInst, NULL);
    if (!g_hwnd) return 1;

    g_dpi = GetDpiForWindow(g_hwnd);
    if (!g_dpi) g_dpi = 96;
    ComputeLayout();

    int x = g_s.x, y = g_s.y;
    if (!g_s.hasPos || !PositionVisible(x, y)) DefaultPosition(&x, &y);
    SetWindowPos(g_hwnd, NULL, x, y, g_w, g_h, SWP_NOZORDER | SWP_NOACTIVATE);
    ApplyRegion(g_hwnd);
    Taskbar_StartReader(g_hwnd, WM_APP_TASKBAR);
    if (g_s.dock) DockApply(g_hwnd);       /* (at logon the taskbar may come later: the timer places it then) */
    else DockWhereItIs(g_hwnd);            /* left on a taskbar by an older version, which didn't keep it there */
    SetLayeredWindowAttributes(g_hwnd, 0, (BYTE)(g_s.opacity * 255 / 100), LWA_ALPHA);

    Update_Init(g_hwnd, WM_APP_UPDATE, WM_APP_DOWNLOAD);
    ScheduleUpdateCheck(g_hwnd, UPDATE_FIRST_DELAY_MS);
    CleanupOldFiles();
    SetTimer(g_hwnd, TIMER_CLEANUP, 10000, NULL);

    g_foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, ForegroundChanged,
                                       0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    Sample();                              /* baseline for the first reading */
    TrayAdd(g_hwnd);
    if (g_s.showWidget) ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
    SavePosition(g_hwnd);
    if (g_firstRun) TrayWelcome();
    AfterStartup();

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    if (g_font) DeleteObject(g_font);
    if (mutex) CloseHandle(mutex);
    return 0;
}
