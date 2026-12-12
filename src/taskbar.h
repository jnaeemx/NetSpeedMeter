/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 *
 * Net Speed Meter - where the taskbar is and what is on it.
 *
 * The widget can sit on the taskbar, next to the notification area ("tray"). The tray
 * grows when an app adds an icon, and on Windows 11 the app buttons are centred, so they
 * move as apps open and close. This module finds the taskbar and its tray (cheap Win32
 * calls, fine to repeat often), and lists the buttons on the taskbar with UI Automation
 * on a background thread (slower, done only when something changed).
 */
#ifndef NSM_TASKBAR_H
#define NSM_TASKBAR_H

#include <windows.h>

typedef struct {
    HWND hwnd;          /* Shell_TrayWnd (main taskbar) or Shell_SecondaryTrayWnd */
    RECT bar;           /* the taskbar */
    RECT mon;           /* its monitor */
    RECT tray;          /* the notification area and clock; empty when not known */
    BOOL primary;       /* the main taskbar (the one with the tray) */
    BOOL vertical;      /* on the left or right edge (Windows 10) */
    BOOL farEnd;        /* on the bottom (or right) edge of the screen */
    BOOL hidden;        /* auto-hidden right now */
} TaskbarInfo;

/* The taskbar on a monitor. FALSE if that monitor has none. */
BOOL Taskbar_ForMonitor(HMONITOR mon, TaskbarInfo *t);

/* The taskbar whose area contains the point. FALSE if none does. */
BOOL Taskbar_AtPoint(POINT pt, TaskbarInfo *t);

/* Where the tray starts along the taskbar: its left edge (top edge on a vertical taskbar).
   A taskbar without a tray (second screen) ends at its own edge. */
int Taskbar_TrayStart(const TaskbarInfo *t);

#define TASKBAR_MAX_ITEMS 128

/* The buttons on one taskbar: Start, search, task view, widgets, apps and tray icons. */
typedef struct {
    HWND    hwnd;                       /* the taskbar they were read from */
    HRESULT hr;                         /* S_OK, or why they could not be read */
    LONG    seq;                        /* the request this answers (from Taskbar_Read) */
    int     count;
    RECT    items[TASKBAR_MAX_ITEMS];
} TaskbarItems;

/* Starts the background reader. Each result is posted to `notify` as `msg` with
   lParam = TaskbarItems*, which the receiver frees with HeapFree(GetProcessHeap(), 0, p). */
BOOL Taskbar_StartReader(HWND notify, UINT msg);

/* Asks for a fresh list of the buttons on this taskbar (repeated asks merge). Returns the
   request's number: an answer with this seq or later was read after the request. */
LONG Taskbar_Read(HWND taskbar);

#endif
