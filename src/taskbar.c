/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 *
 * Net Speed Meter - where the taskbar is and what is on it (see taskbar.h).
 *
 * Measured on Windows 11 (build 26100): the TrayNotifyWnd window still covers exactly
 * the notification area of the new taskbar, from the "Show hidden icons" arrow to the
 * clock, and its left edge moves as soon as an app adds or removes a tray icon. The app
 * buttons have no window of their own any more, so they are read with UI Automation,
 * the way screen readers see the taskbar.
 */
#define COBJMACROS
#include "taskbar.h"
#include <ole2.h>
#include <uiautomation.h>

/* ------------------------------------------------------------------------- */
/* The taskbar and its tray                                                  */
/* ------------------------------------------------------------------------- */

static BOOL Fill(HWND h, BOOL primary, TaskbarInfo *t)
{
    ZeroMemory(t, sizeof(*t));
    if (!h || !IsWindowVisible(h) || !GetWindowRect(h, &t->bar) || IsRectEmpty(&t->bar)) return FALSE;
    MONITORINFO mi = { sizeof(mi) };
    if (!GetMonitorInfoW(MonitorFromRect(&t->bar, MONITOR_DEFAULTTONEAREST), &mi)) return FALSE;
    t->hwnd = h;
    t->mon = mi.rcMonitor;
    t->primary = primary;
    int w = t->bar.right - t->bar.left, ht = t->bar.bottom - t->bar.top;
    t->vertical = ht > w;
    if (!t->vertical) {
        t->farEnd = (t->bar.top + t->bar.bottom) / 2 > (t->mon.top + t->mon.bottom) / 2;
        int seen = min(t->bar.bottom, t->mon.bottom) - max(t->bar.top, t->mon.top);
        t->hidden = seen * 2 < ht;          /* auto-hide slides it almost off the screen */
    } else {
        t->farEnd = (t->bar.left + t->bar.right) / 2 > (t->mon.left + t->mon.right) / 2;
        int seen = min(t->bar.right, t->mon.right) - max(t->bar.left, t->mon.left);
        t->hidden = seen * 2 < w;
    }
    if (primary) {
        RECT r;
        HWND tn = FindWindowExW(h, NULL, L"TrayNotifyWnd", NULL);
        /* sanity: inside the taskbar, at its far end */
        if (tn && GetWindowRect(tn, &r) && !IsRectEmpty(&r) &&
            r.left >= t->bar.left && r.right <= t->bar.right + 2 &&
            r.top >= t->bar.top && r.bottom <= t->bar.bottom + 2 &&
            (t->vertical ? r.top > (t->bar.top + t->bar.bottom) / 2 : r.left > (t->bar.left + t->bar.right) / 2))
            t->tray = r;
    }
    return TRUE;
}

BOOL Taskbar_ForMonitor(HMONITOR mon, TaskbarInfo *t)
{
    HWND p = FindWindowW(L"Shell_TrayWnd", NULL);
    if (p && MonitorFromWindow(p, MONITOR_DEFAULTTONEAREST) == mon) return Fill(p, TRUE, t);
    HWND s = NULL;
    while ((s = FindWindowExW(NULL, s, L"Shell_SecondaryTrayWnd", NULL)) != NULL)
        if (MonitorFromWindow(s, MONITOR_DEFAULTTONEAREST) == mon) return Fill(s, FALSE, t);
    return FALSE;
}

BOOL Taskbar_AtPoint(POINT pt, TaskbarInfo *t)
{
    HWND p = FindWindowW(L"Shell_TrayWnd", NULL);
    if (Fill(p, TRUE, t) && PtInRect(&t->bar, pt)) return TRUE;
    HWND s = NULL;
    while ((s = FindWindowExW(NULL, s, L"Shell_SecondaryTrayWnd", NULL)) != NULL)
        if (Fill(s, FALSE, t) && PtInRect(&t->bar, pt)) return TRUE;
    return FALSE;
}

int Taskbar_TrayStart(const TaskbarInfo *t)
{
    if (!IsRectEmpty(&t->tray)) return t->vertical ? t->tray.top : t->tray.left;
    return t->vertical ? t->bar.bottom : t->bar.right;
}

/* ------------------------------------------------------------------------- */
/* The buttons on the taskbar, read with UI Automation on a background thread */
/* ------------------------------------------------------------------------- */

static HWND          g_notify;
static UINT          g_msg;
static HANDLE        g_wake;
static HWND volatile g_want;        /* taskbar to read next; NULL = nothing asked */
static LONG volatile g_asked;       /* number of the latest request */

static HRESULT Condition(IUIAutomation *ua, CONTROLTYPEID type, IUIAutomationCondition **c)
{
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = type;
    return IUIAutomation_CreatePropertyCondition(ua, UIA_ControlTypePropertyId, v, c);
}

static HRESULT ReadItems(IUIAutomation *ua, HWND tb, TaskbarItems *r)
{
    IUIAutomationElement *root = NULL;
    IUIAutomationCacheRequest *cache = NULL;
    IUIAutomationCondition *button = NULL, *split = NULL, *edit = NULL, *either = NULL, *any = NULL;
    IUIAutomationElementArray *found = NULL;

    HRESULT hr = IUIAutomation_ElementFromHandle(ua, (UIA_HWND)tb, &root);
    if (SUCCEEDED(hr)) hr = IUIAutomation_CreateCacheRequest(ua, &cache);
    if (SUCCEEDED(hr)) hr = IUIAutomationCacheRequest_AddProperty(cache, UIA_BoundingRectanglePropertyId);
    /* Start, search, task view, widgets, app buttons and tray icons are buttons; the
       Windows 10 search box is an edit box */
    if (SUCCEEDED(hr)) hr = Condition(ua, UIA_ButtonControlTypeId, &button);
    if (SUCCEEDED(hr)) hr = Condition(ua, UIA_SplitButtonControlTypeId, &split);
    if (SUCCEEDED(hr)) hr = Condition(ua, UIA_EditControlTypeId, &edit);
    if (SUCCEEDED(hr)) hr = IUIAutomation_CreateOrCondition(ua, button, split, &either);
    if (SUCCEEDED(hr)) hr = IUIAutomation_CreateOrCondition(ua, either, edit, &any);
    if (SUCCEEDED(hr)) hr = IUIAutomationElement_FindAllBuildCache(root, TreeScope_Descendants, any, cache, &found);
    if (SUCCEEDED(hr) && found) {
        int n = 0;
        IUIAutomationElementArray_get_Length(found, &n);
        for (int i = 0; i < n && r->count < TASKBAR_MAX_ITEMS; i++) {
            IUIAutomationElement *e = NULL;
            RECT rc;
            if (FAILED(IUIAutomationElementArray_GetElement(found, i, &e)) || !e) continue;
            if (SUCCEEDED(IUIAutomationElement_get_CachedBoundingRectangle(e, &rc)) &&
                rc.right > rc.left && rc.bottom > rc.top)
                r->items[r->count++] = rc;
            IUIAutomationElement_Release(e);
        }
    }
    if (found) IUIAutomationElementArray_Release(found);
    if (any) IUIAutomationCondition_Release(any);
    if (either) IUIAutomationCondition_Release(either);
    if (edit) IUIAutomationCondition_Release(edit);
    if (split) IUIAutomationCondition_Release(split);
    if (button) IUIAutomationCondition_Release(button);
    if (cache) IUIAutomationCacheRequest_Release(cache);
    if (root) IUIAutomationElement_Release(root);
    return hr;
}

static DWORD WINAPI ReaderThread(LPVOID param)
{
    (void)param;
    HRESULT init = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IUIAutomation *ua = NULL;
    for (;;) {
        WaitForSingleObject(g_wake, INFINITE);
        HWND tb = (HWND)InterlockedExchangePointer((PVOID volatile *)&g_want, NULL);
        LONG seq = g_asked;            /* after taking the request: a later one wakes us again */
        if (!tb) continue;
        TaskbarItems *r = (TaskbarItems *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(TaskbarItems));
        if (!r) continue;
        r->hwnd = tb;
        r->seq = seq;
        r->hr = SUCCEEDED(init) ? S_OK : init;
        if (SUCCEEDED(init) && !ua) {
            r->hr = CoCreateInstance(&CLSID_CUIAutomation8, NULL, CLSCTX_INPROC_SERVER, &IID_IUIAutomation, (void **)&ua);
            if (FAILED(r->hr))   /* Windows 7 */
                r->hr = CoCreateInstance(&CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER, &IID_IUIAutomation, (void **)&ua);
        }
        if (ua) r->hr = ReadItems(ua, tb, r);
        if (!PostMessageW(g_notify, g_msg, 0, (LPARAM)r)) HeapFree(GetProcessHeap(), 0, r);
        Sleep(200);   /* at most five reads a second, however often they are asked for */
    }
    return 0;         /* not reached: the thread ends with the app */
}

BOOL Taskbar_StartReader(HWND notify, UINT msg)
{
    if (g_wake) return TRUE;
    g_notify = notify;
    g_msg = msg;
    g_wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!g_wake) return FALSE;
    HANDLE t = CreateThread(NULL, 0, ReaderThread, NULL, 0, NULL);
    if (!t) { CloseHandle(g_wake); g_wake = NULL; return FALSE; }
    SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
    CloseHandle(t);
    return TRUE;
}

LONG Taskbar_Read(HWND taskbar)
{
    if (!g_wake || !taskbar) return 0;
    LONG seq = InterlockedIncrement(&g_asked);
    InterlockedExchangePointer((PVOID volatile *)&g_want, taskbar);
    SetEvent(g_wake);
    return seq;
}
