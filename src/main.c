/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 */
/*
 * Net Speed Meter — a tiny always-on download/upload speed widget for Windows 10/11.
 *
 * - Floating, draggable widget (always on top, can sit on the taskbar)
 * - Tray icon with live speeds and session totals in its tooltip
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
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "resource.h"
#include "version.h"
#include "update.h"

#define APP_NAME     L"Net Speed Meter"
#define APP_VERSION  APP_VERSION_DISPLAY_W   /* what people see, e.g. "1.2" */
#define APP_AUTHOR   L"Sk Md Jannatul Naeem"
#define APP_KEY      L"Software\\NetSpeedMeter"
#define RUN_KEY      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define APPROVED_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run"
#define RUN_VALUE    L"NetSpeedMeter"
#define WND_CLASS    L"NetSpeedMeterWidget"
#define MUTEX_NAME   L"Local\\NetSpeedMeter.SingleInstance"

#define ARROW_DN     L"\x2193"
#define ARROW_UP     L"\x2191"

#define WM_TRAYICON  (WM_APP + 1)
#define WM_APP_SHOW  (WM_APP + 2)
#define WM_APP_UPDATE (WM_APP + 3)
#define WM_APP_DOWNLOAD (WM_APP + 4)
#define TIMER_SAMPLE 1
#define TIMER_GUARD  2
#define TIMER_UPDATE 3
#define TIMER_CLEANUP 4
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
    IDM_OPACITY_BASE = 200,           /* 200 + percent/10 */
    IDM_ADAPTER_AUTO = 300,
    IDM_ADAPTER_BASE = 301            /* 301 .. 301+MAX_MENU_IF */
};

/* ------------------------------------------------------------------------- */
/* Settings                                                                  */
/* ------------------------------------------------------------------------- */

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
} Settings;

static BOOL g_installerChoice;   /* set when the installer recorded the user's choices */
/* Automatic updates are on by default (installer users choose on the components page). */
static Settings g_s = { 0, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 100, 0, 1, L"", 1, L"" };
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

/* ------------------------------------------------------------------------- */
/* Globals for the window                                                    */
/* ------------------------------------------------------------------------- */

static HINSTANCE       g_inst;
static HWND            g_hwnd;
static HICON           g_iconSmall, g_iconLarge;
static NOTIFYICONDATAW g_nid;
static BOOL            g_trayAdded;
static BOOL            g_firstRun;
enum { BALLOON_INFO, BALLOON_AVAILABLE, BALLOON_UPDATED, BALLOON_FAILED };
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

/* layout (pixels at the current DPI) */
static UINT  g_dpi = 96;
static HFONT g_font;
static int   g_w, g_h, g_padX, g_padY, g_lineStep, g_lineH;
static int   g_arrowW, g_numW, g_unitW, g_gapA, g_gapU, g_rowW, g_colGap;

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
    SelectObject(hdc, old);
    ReleaseDC(NULL, hdc);

    g_lineH    = tm.tmHeight;
    g_lineStep = tm.tmHeight - tm.tmInternalLeading / 2;
    g_gapA     = S(5);
    g_gapU     = S(4);
    g_colGap   = S(12);
    g_padX     = S(9);
    g_rowW     = g_arrowW + g_gapA + g_numW + g_gapU + g_unitW;
    if (g_s.oneLine) {
        g_padY = S(4);
        g_w = 2 * g_padX + 2 * g_rowW + g_colGap;
        g_h = 2 * g_padY + g_lineH;
    } else {
        g_padY = S(2);
        g_w = 2 * g_padX + g_rowW;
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

/* Re-measure (size/DPI/layout change) while keeping the widget anchored to its nearest corner. */
static void Relayout(HWND hwnd)
{
    RECT old;
    GetWindowRect(hwnd, &old);
    ComputeLayout();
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

static void MoveToTaskbar(HWND hwnd)
{
    HWND tb = FindWindowW(L"Shell_TrayWnd", NULL);
    RECT tr;
    if (!tb || !GetWindowRect(tb, &tr)) {
        MessageBoxW(hwnd, L"Could not find the taskbar.", APP_NAME, MB_OK | MB_ICONWARNING);
        return;
    }
    int tbw = tr.right - tr.left, tbh = tr.bottom - tr.top, x, y;
    if (tbw >= tbh) {
        if (!g_s.oneLine && g_h > tbh) {         /* two rows don't fit: switch to one row */
            g_s.oneLine = 1;
            ComputeLayout();
            SetWindowPos(hwnd, NULL, 0, 0, g_w, g_h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
            ApplyRegion(hwnd);
        }
        int right = tr.right - S(250);           /* fallback: leave room for tray + clock */
        HWND tn = FindWindowExW(tb, NULL, L"TrayNotifyWnd", NULL);
        RECT nr;
        if (tn && GetWindowRect(tn, &nr) && nr.right > nr.left && nr.left > tr.left + tbw / 2)
            right = nr.left - S(8);
        x = right - g_w;
        y = tr.top + (tbh - g_h) / 2;
    } else {                                     /* vertical taskbar (Windows 10) */
        x = tr.left + (tbw - g_w) / 2;
        y = tr.bottom - S(220) - g_h;
    }
    g_s.topMost = 1;
    g_s.showWidget = 1;
    SetWindowPos(hwnd, HWND_TOPMOST, x, y, g_w, g_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd, NULL, FALSE);
    SavePosition(hwnd);
}

/* ------------------------------------------------------------------------- */
/* Visibility guard: full-screen apps and staying above the taskbar          */
/* ------------------------------------------------------------------------- */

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
    if (!covers) return FALSE;
    if (!IsZoomed(fg)) return TRUE;
    /* maximized window covering the screen (auto-hide taskbar): only if Windows says it's full screen */
    QUERY_USER_NOTIFICATION_STATE st;
    if (SHQueryUserNotificationState(&st) == S_OK)
        return st == QUNS_BUSY || st == QUNS_RUNNING_D3D_FULL_SCREEN || st == QUNS_PRESENTATION_MODE;
    return FALSE;
}

static BOOL TaskbarAboveUs(HWND hwnd)
{
    HWND h = hwnd;
    int guard = 0;
    while ((h = GetWindow(h, GW_HWNDPREV)) != NULL && guard++ < 400) {
        wchar_t cls[32] = { 0 };
        if (GetClassNameW(h, cls, 32) &&
            (!wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd")))
            return TRUE;
    }
    return FALSE;
}

static void GuardTick(HWND hwnd)
{
    BOOL want = g_s.showWidget;
    if (want && g_s.hideFullscreen &&
        FullscreenOnMonitor(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)))
        want = FALSE;

    BOOL vis = IsWindowVisible(hwnd);
    if (want && !vis) ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    else if (!want && vis) ShowWindow(hwnd, SW_HIDE);

    if (want && g_s.topMost &&
        (!(GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) || TaskbarAboveUs(hwnd)))
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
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
    fmtw(g_nid.szTip, ARRAYSIZE(g_nid.szTip),
         L"Download: %ls %ls\nUpload: %ls %ls\nThis session: " ARROW_DN L" %ls  " ARROW_UP L" %ls",
         dn, du, up, uu, td, tu);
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

static void TrayWelcome(void)
{
    ShowBalloon(BALLOON_INFO, L"Net Speed Meter is running",
                g_s.autoInstall && Update_IsConfigured()
                    ? L"Drag the widget anywhere. Right-click it, or this tray icon, for options. "
                      L"It keeps itself up to date automatically (you can change this under Updates)."
                    : L"Drag the widget anywhere. Right-click it, or this tray icon, for options.");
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
        L"\x2022  Drag the widget to move it (unless the position is locked).\n"
        L"\x2022  Right-click the widget or the tray icon for options.\n"
        L"\x2022  Left-click the tray icon to show or hide the widget.\n"
        L"\x2022  Hover over the tray icon to see totals for this session.\n\n"
        L"Updates: new versions install automatically (change this under Updates).\n\n"
        L"Privacy: speeds are read from this PC's own network counters. No personal data is "
        L"sent; the app contacts GitHub only for updates.\n\n"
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
    wchar_t text[300];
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
        else
            fmtw(text, ARRAYSIZE(text), L"Could not check for updates right now. Please check your internet connection, or try again later.");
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
            MessageBoxW(hwnd, text, APP_NAME, MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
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
        g_s.theme = (int)(cmd - IDM_THEME_AUTO); InvalidateRect(hwnd, NULL, FALSE); break;
    case IDM_TASKBAR:    MoveToTaskbar(hwnd); break;
    case IDM_RESETPOS:   g_s.showWidget = 1; ResetPosition(hwnd); GuardTick(hwnd); break;
    case IDM_RESETTOTALS: g_totalDown = g_totalUp = 0; TrayUpdate(); break;
    case IDM_ABOUT:      ShowAbout(hwnd); break;
    case IDM_UPDATE_INSTALL: StartUpdate(hwnd, TRUE); break;
    case IDM_UPDATE_CHECK:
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
    AddCheck(m, IDM_TOPMOST, L"Always on top", g_s.topMost);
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
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_TASKBAR, L"Move onto taskbar");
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
        SetTimer(hwnd, TIMER_GUARD, 250, NULL);
        return 0;

    case WM_TIMER:
        if (wp == TIMER_SAMPLE) {
            Sample();
            if (IsWindowVisible(hwnd)) InvalidateRect(hwnd, NULL, FALSE);
            if (!g_trayAdded) TrayAdd(hwnd);   /* tray not ready at logon? keep trying */
            TrayUpdate();
        } else if (wp == TIMER_GUARD) {
            GuardTick(hwnd);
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
        return 0;

    case WM_NCRBUTTONDOWN:          /* don't let Windows start its title-bar right-click handling */
        return 0;

    case WM_RBUTTONUP:
    case WM_NCRBUTTONUP:
    case WM_CONTEXTMENU:
        ShowMenu(hwnd);
        return 0;

    case WM_MOVING: {
        RECT *r = (RECT *)lp;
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
        SavePosition(hwnd);
        return 0;

    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        g_dpi = HIWORD(wp);
        ComputeLayout();
        SetWindowPos(hwnd, NULL, r->left, r->top, g_w, g_h, SWP_NOZORDER | SWP_NOACTIVATE);
        ApplyRegion(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_DISPLAYCHANGE:
        EnsureOnScreen(hwnd);
        return 0;

    case WM_SETTINGCHANGE:
        if (lp && !wcscmp((const wchar_t *)lp, L"ImmersiveColorSet")) {
            g_systemLight = ReadSystemLight();
            EnableDarkMenus();                 /* menus follow the new dark/light setting */
            InvalidateRect(hwnd, NULL, FALSE);
        } else if (wp == SPI_SETWORKAREA) {
            EnsureOnScreen(hwnd);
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
    SetLayeredWindowAttributes(g_hwnd, 0, (BYTE)(g_s.opacity * 255 / 100), LWA_ALPHA);

    Update_Init(g_hwnd, WM_APP_UPDATE, WM_APP_DOWNLOAD);
    ScheduleUpdateCheck(g_hwnd, UPDATE_FIRST_DELAY_MS);
    CleanupOldFiles();
    SetTimer(g_hwnd, TIMER_CLEANUP, 10000, NULL);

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
