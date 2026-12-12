// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sk Md Jannatul Naeem
//
// Windows' own data usage records, read through the Windows Runtime from plain C.
// See sysusage.h. The interfaces are used through their vtables, in the order the
// Windows SDK declares them (Windows.Networking.Connectivity, UniversalApiContract 1.0).

#ifndef UNICODE
#define UNICODE
#endif
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <roapi.h>
#include <winstring.h>
#include <wchar.h>
#include "sysusage.h"
#include "usage.h"

/* ---- just enough of the Windows Runtime ABI ------------------------------ */

typedef struct { INT64 UniversalTime; } RtDateTime;   /* 100 ns ticks since 1601 UTC, like FILETIME */
typedef struct { INT32 Roaming, Shared; } RtUsageStates; /* TriStates; 0 = DoNotCare */
enum { PER_MINUTE = 0, PER_HOUR = 1, PER_DAY = 2, TOTAL = 3 };            /* DataUsageGranularity */
enum { ASYNC_STARTED = 0, ASYNC_COMPLETED = 1 };                        /* AsyncStatus */

typedef struct { void **vtbl; } RtObj;
#define VTBL(o) (((RtObj *)(o))->vtbl)

typedef HRESULT (STDMETHODCALLTYPE *QueryInterface_t)(void *, REFIID, void **);
typedef ULONG   (STDMETHODCALLTYPE *Release_t)(void *);
/* INetworkInformationStatics: [6] GetConnectionProfiles */
typedef HRESULT (STDMETHODCALLTYPE *GetConnectionProfiles_t)(void *, void **);
/* IVectorView<T>: [6] GetAt, [7] get_Size */
typedef HRESULT (STDMETHODCALLTYPE *GetAt_t)(void *, UINT32, void **);
typedef HRESULT (STDMETHODCALLTYPE *GetSize_t)(void *, UINT32 *);
/* IConnectionProfile: [6] get_ProfileName, [11] get_NetworkAdapter */
typedef HRESULT (STDMETHODCALLTYPE *GetProfileName_t)(void *, HSTRING *);
typedef HRESULT (STDMETHODCALLTYPE *GetNetworkAdapter_t)(void *, void **);
/* IConnectionProfile2: [6] get_IsWwanConnectionProfile, [7] get_IsWlanConnectionProfile */
typedef HRESULT (STDMETHODCALLTYPE *GetFlag_t)(void *, BYTE *);
/* INetworkAdapter: [10] get_NetworkAdapterId */
typedef HRESULT (STDMETHODCALLTYPE *GetAdapterId_t)(void *, GUID *);
/* IConnectionProfile2: [13] GetNetworkUsageAsync */
typedef HRESULT (STDMETHODCALLTYPE *GetNetworkUsageAsync_t)(void *, RtDateTime, RtDateTime, INT32,
                                                            RtUsageStates, void **);
/* IAsyncOperation<T>: [8] GetResults */
typedef HRESULT (STDMETHODCALLTYPE *GetResults_t)(void *, void **);
/* IAsyncInfo: [7] get_Status, [8] get_ErrorCode */
typedef HRESULT (STDMETHODCALLTYPE *GetStatus_t)(void *, INT32 *);
typedef HRESULT (STDMETHODCALLTYPE *GetErrorCode_t)(void *, HRESULT *);
typedef HRESULT (STDMETHODCALLTYPE *Cancel_t)(void *);
/* INetworkUsage: [6] get_BytesSent, [7] get_BytesReceived */
typedef HRESULT (STDMETHODCALLTYPE *GetBytes_t)(void *, UINT64 *);

static const IID IID_INetworkInformationStatics =
    { 0x5074f851, 0x950d, 0x4165, { 0x9c, 0x15, 0x36, 0x56, 0x19, 0x48, 0x1e, 0xea } };
static const IID IID_IConnectionProfile2 =
    { 0xe2045145, 0x4c9f, 0x400c, { 0x91, 0x50, 0x7e, 0xc7, 0xd6, 0xe2, 0x88, 0x8a } };
static const IID IID_IAsyncInfo_ =
    { 0x00000036, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

static void RtRelease(void *o)
{
    if (o) ((Release_t)VTBL(o)[2])(o);
}

/* Waits for an IAsyncOperation to finish (we are on a worker thread). */
static HRESULT WaitFor(void *op)
{
    void *info = NULL;
    HRESULT hr = ((QueryInterface_t)VTBL(op)[0])(op, &IID_IAsyncInfo_, &info);
    if (FAILED(hr)) return hr;
    INT32 status = ASYNC_STARTED;
    for (DWORD waited = 0; ; waited += 10) {
        hr = ((GetStatus_t)VTBL(info)[7])(info, &status);
        if (FAILED(hr) || status != ASYNC_STARTED) break;
        if (waited >= 15000) {
            ((Cancel_t)VTBL(info)[9])(info);
            hr = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
            break;
        }
        Sleep(10);
    }
    if (SUCCEEDED(hr) && status != ASYNC_COMPLETED) {
        HRESULT err = S_OK;
        ((GetErrorCode_t)VTBL(info)[8])(info, &err);
        hr = FAILED(err) ? err : E_ABORT;
    }
    RtRelease(info);
    return hr;
}

static int     g_callsOk;      /* per query: calls that worked, and the first failure */
static HRESULT g_firstErr;
static int     g_firstErrStep;
static int     g_step;

/* One GetNetworkUsageAsync call. Fills up to max buckets; *count gets the number of buckets. */
static HRESULT Usage(void *profile2, INT64 start, INT64 end, INT32 granularity,
                     uint64_t *down, uint64_t *up, UINT32 max, UINT32 *count)
{
    RtDateTime s = { start }, e = { end };
    RtUsageStates any = { 0, 0 };
    void *op = NULL, *list = NULL;
    *count = 0;
    g_step = 4;
    HRESULT hr = ((GetNetworkUsageAsync_t)VTBL(profile2)[13])(profile2, s, e, granularity, any, &op);
    if (SUCCEEDED(hr)) { g_step = 5; hr = WaitFor(op); }
    if (SUCCEEDED(hr)) { g_step = 6; hr = ((GetResults_t)VTBL(op)[8])(op, &list); }
    if (SUCCEEDED(hr) && list) {
        UINT32 n = 0;
        hr = ((GetSize_t)VTBL(list)[7])(list, &n);
        for (UINT32 i = 0; SUCCEEDED(hr) && i < n; i++) {
            void *u = NULL;
            UINT64 sent = 0, received = 0;
            hr = ((GetAt_t)VTBL(list)[6])(list, i, &u);
            if (SUCCEEDED(hr)) hr = ((GetBytes_t)VTBL(u)[6])(u, &sent);
            if (SUCCEEDED(hr)) hr = ((GetBytes_t)VTBL(u)[7])(u, &received);
            RtRelease(u);
            if (SUCCEEDED(hr) && i < max) { down[i] = received; up[i] = sent; }
        }
        if (SUCCEEDED(hr)) *count = n;
    }
    RtRelease(list);
    RtRelease(op);
    if (SUCCEEDED(hr)) g_callsOk++;
    else if (SUCCEEDED(g_firstErr)) { g_firstErr = hr; g_firstErrStep = g_step; }
    return hr;
}

/* Start of a local calendar day, as UTC ticks. */
static BOOL LocalMidnight(int32_t day, INT64 *ticks)
{
    int y, m, d;
    SYSTEMTIME local = { 0 }, utc;
    FILETIME ft;
    Usage_YMDFromDay(day, &y, &m, &d);
    local.wYear = (WORD)y;
    local.wMonth = (WORD)m;
    local.wDay = (WORD)d;
    if (!TzSpecificLocalTimeToSystemTime(NULL, &local, &utc)) {
        local.wHour = 1;                   /* midnight skipped by a clock change: the day starts at 1:00 */
        if (!TzSpecificLocalTimeToSystemTime(NULL, &local, &utc)) return FALSE;
    }
    if (!SystemTimeToFileTime(&utc, &ft)) return FALSE;
    *ticks = (INT64)(((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime);
    return TRUE;
}

static void AddNet(SysUsage *out, const wchar_t *name, uint64_t down, uint64_t up)
{
    if (!down && !up) return;
    for (int i = 0; i < out->netCount; i++)
        if (!wcscmp(out->nets[i].name, name)) { out->nets[i].down += down; out->nets[i].up += up; return; }
    if (out->netCount == SYS_MAX_NETS) return;
    SysNetTotal *n = &out->nets[out->netCount++];
    lstrcpynW(n->name, name, (int)(sizeof(n->name) / sizeof(n->name[0])));
    n->down = down;
    n->up = up;
}

static void SortNets(SysUsage *out)
{
    for (int i = 1; i < out->netCount; i++)            /* a handful of entries: insertion sort */
        for (int j = i; j > 0 && out->nets[j].down + out->nets[j].up > out->nets[j - 1].down + out->nets[j - 1].up; j--) {
            SysNetTotal t = out->nets[j];
            out->nets[j] = out->nets[j - 1];
            out->nets[j - 1] = t;
        }
}

HRESULT SysUsage_Query(SysUsage *out, int full)
{
    SYSTEMTIME st;
    FILETIME nowFt;
    GetLocalTime(&st);
    GetSystemTimeAsFileTime(&nowFt);
    INT64 now = (INT64)(((ULONGLONG)nowFt.dwHighDateTime << 32) | nowFt.dwLowDateTime);
    g_callsOk = 0;
    g_firstErr = S_OK;
    g_firstErrStep = 0;
    out->full = full;
    out->today = Usage_DayFromYMD(st.wYear, st.wMonth, st.wDay);
    out->firstDay = out->today - SYS_DAYS;

    INT64 todayStart, historyStart, dayStart[SYS_DAYS + 1];
    if (!LocalMidnight(out->today, &todayStart) || !LocalMidnight(out->firstDay, &historyStart))
        return out->hr = HRESULT_FROM_WIN32(GetLastError());
    INT64 limitStart = 0, limitEnd = 0;
    BOOL limitWanted = out->limit.active && LocalMidnight(out->limit.startDay, &limitStart) &&
                       LocalMidnight(out->limit.endDay, &limitEnd);
    if (limitWanted && limitEnd > now) limitEnd = now;  /* Windows answers up to now */
    int limitCalls = 0, limitOk = 0;

    static const wchar_t cls[] = L"Windows.Networking.Connectivity.NetworkInformation";
    HSTRING name = NULL;
    void *statics = NULL, *profiles = NULL;
    out->failedStep = 1;
    HRESULT hr = WindowsCreateString(cls, (UINT32)(sizeof(cls) / sizeof(cls[0]) - 1), &name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(name, &IID_INetworkInformationStatics, &statics);
    if (name) WindowsDeleteString(name);
    if (SUCCEEDED(hr)) { out->failedStep = 2; hr = ((GetConnectionProfiles_t)VTBL(statics)[6])(statics, &profiles); }
    UINT32 n = 0;
    if (SUCCEEDED(hr) && profiles) hr = ((GetSize_t)VTBL(profiles)[7])(profiles, &n);
    if (SUCCEEDED(hr)) out->failedStep = 3;
    out->profiles = (int)n;

    /* First pass: each network and the adapter behind it. A VPN, or the virtual adapter
       of WSL, Hyper-V or Docker, carries data that also goes through the Wi-Fi or Ethernet
       adapter, so it is left out while a real adapter is connected (else it counts twice). */
    enum { KIND_COUNT, KIND_VIRTUAL };
    struct { void *p2; wchar_t label[64]; int kind; } nets[64];
    UINT32 used = 0;
    BOOL realConnected = FALSE;
    PMIB_IF_TABLE2 ifs = NULL;
    if (GetIfTable2(&ifs) != NO_ERROR) ifs = NULL;
    for (UINT32 i = 0; SUCCEEDED(hr) && i < n && used < 64; i++) {
        void *profile = NULL, *profile2 = NULL, *adapter = NULL;
        HSTRING pname = NULL;
        if (FAILED(((GetAt_t)VTBL(profiles)[6])(profiles, i, &profile)) || !profile) continue;
        lstrcpyW(nets[used].label, L"Network");
        if (SUCCEEDED(((GetProfileName_t)VTBL(profile)[6])(profile, &pname)) && pname) {
            UINT32 len = 0;
            const wchar_t *raw = WindowsGetStringRawBuffer(pname, &len);
            if (raw && len) lstrcpynW(nets[used].label, raw, 64);
            WindowsDeleteString(pname);
        }
        nets[used].kind = KIND_COUNT;
        if (SUCCEEDED(((GetNetworkAdapter_t)VTBL(profile)[11])(profile, &adapter)) && adapter) {
            GUID id;                                     /* connected now: is it a real adapter? */
            if (ifs && SUCCEEDED(((GetAdapterId_t)VTBL(adapter)[10])(adapter, &id))) {
                for (ULONG k = 0; k < ifs->NumEntries; k++) {
                    const MIB_IF_ROW2 *r = &ifs->Table[k];
                    if (memcmp(&r->InterfaceGuid, &id, sizeof(id))) continue;
                    BOOL real = r->InterfaceAndOperStatusFlags.HardwareInterface &&
                                !r->InterfaceAndOperStatusFlags.FilterInterface &&
                                r->Type != IF_TYPE_SOFTWARE_LOOPBACK && r->Type != IF_TYPE_TUNNEL;
                    if (real) realConnected = TRUE;
                    else nets[used].kind = KIND_VIRTUAL;
                    break;
                }
            }
            RtRelease(adapter);
        }
        HRESULT phr = ((QueryInterface_t)VTBL(profile)[0])(profile, &IID_IConnectionProfile2, &profile2);
        RtRelease(profile);
        if (FAILED(phr)) { hr = phr; break; }            /* the API is missing: report it */
        BYTE wlan = 0, wwan = 0;                         /* Wi-Fi and mobile networks are always real */
        ((GetFlag_t)VTBL(profile2)[7])(profile2, &wlan);
        ((GetFlag_t)VTBL(profile2)[6])(profile2, &wwan);
        if (wlan || wwan) nets[used].kind = KIND_COUNT;
        nets[used++].p2 = profile2;
    }
    if (ifs) FreeMibTable(ifs);
    if (SUCCEEDED(hr)) out->failedStep = 4;

    /* Second pass: the data usage of each network that counts. */
    for (UINT32 i = 0; i < used; i++) {
        void *profile2 = nets[i].p2;
        if (FAILED(hr) || (nets[i].kind == KIND_VIRTUAL && realConnected)) {
            if (SUCCEEDED(hr)) out->leftOut++;
            RtRelease(profile2);
            continue;
        }
        uint64_t netDown = 0, netUp = 0, d1 = 0, u1 = 0;
        UINT32 count = 0;
        if (limitWanted && (!out->limit.net[0] || !wcscmp(out->limit.net, nets[i].label))) {
            uint64_t ld = 0, lu = 0;
            limitCalls++;
            if (limitEnd <= limitStart) limitOk++;                       /* nothing to count yet */
            else if (SUCCEEDED(Usage(profile2, limitStart, limitEnd, TOTAL, &ld, &lu, 1, &count))) {
                limitOk++;
                if (count) { out->limitDown += ld; out->limitUp += lu; }
            }
        }
        if (now > todayStart && SUCCEEDED(Usage(profile2, todayStart, now, TOTAL, &d1, &u1, 1, &count)) && count) {
            out->todayDown += d1;
            out->todayUp += u1;
            netDown += d1;
            netUp += u1;
        }
        if (full) {
            /* one call for 30 days of daily totals; each bucket is 24 hours from the start */
            uint64_t dd[SYS_DAYS + 1] = { 0 }, du[SYS_DAYS + 1] = { 0 };
            HRESULT uhr = Usage(profile2, historyStart, todayStart, PER_DAY, dd, du, SYS_DAYS + 1, &count);
            if (SUCCEEDED(uhr) && (count == SYS_DAYS || count == SYS_DAYS + 1)) {
                if (count == SYS_DAYS + 1) { dd[SYS_DAYS - 1] += dd[SYS_DAYS]; du[SYS_DAYS - 1] += du[SYS_DAYS]; } /* DST: an extra hour */
            } else if (SUCCEEDED(uhr) && count) {
                /* unexpected bucket count (a clock or time zone change): ask day by day */
                BOOL ok = TRUE;
                for (int d = 0; d <= SYS_DAYS && ok; d++) ok = LocalMidnight(out->firstDay + d, &dayStart[d]);
                for (int d = 0; d < SYS_DAYS; d++) {
                    dd[d] = du[d] = 0;
                    if (ok) Usage(profile2, dayStart[d], dayStart[d + 1], TOTAL, &dd[d], &du[d], 1, &count);
                }
            }
            for (int d = 0; d < SYS_DAYS; d++) {
                out->dayDown[d] += dd[d];
                out->dayUp[d] += du[d];
                if (d >= 1) { netDown += dd[d]; netUp += du[d]; }   /* last 30 days = 29 earlier days + today */
            }
            AddNet(out, nets[i].label, netDown, netUp);
        }
        RtRelease(profile2);
    }
    RtRelease(profiles);
    RtRelease(statics);
    /* a limit on a network that has no profile now simply has nothing used */
    out->limitRead = limitWanted && SUCCEEDED(hr) && (limitCalls == 0 || limitOk > 0);
    if (SUCCEEDED(hr) && !g_callsOk && FAILED(g_firstErr)) {   /* every call failed */
        hr = g_firstErr;
        out->failedStep = g_firstErrStep;
    }
    if (SUCCEEDED(hr)) out->failedStep = 0;
    if (full) SortNets(out);
    return out->hr = hr;
}
