/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 */
/*
 * Updates for Net Speed Meter.
 *
 * Check:   asks GitHub for the latest published release and compares versions: GitHub's
 *          API first, then (if that doesn't answer, e.g. its hourly limit was used up
 *          by others on a shared connection) where github.com's latest-release page leads.
 * Update:  downloads the new installer (installed copy) or NetSpeedMeter.exe (portable
 *          copy) from that release, checks its SHA-256 against the release's
 *          SHA256SUMS.txt and its embedded product name and version, and hands it
 *          back ready to run. Automatic installation is on by default and can be
 *          switched off in the app's Updates menu.
 */
#ifndef NSM_UPDATE_H
#define NSM_UPDATE_H

#include <stddef.h>

/* Pure helpers (no Windows dependencies, unit-tested on any OS). */
int Update_ParseVersion(const char *s, int *major, int *minor, int *patch);
int Update_CompareVersions(const char *a, const char *b);   /* <0, 0 or >0 */
int Update_ExtractJsonString(const char *json, const char *key, char *out, size_t outSize);
int Update_IsSafeTag(const char *tag);
/* "v1.2.0" -> "1.2", "1.2.3" -> "1.2.3" (what people see). Returns 0 if not a version. */
int Update_DisplayVersion(const char *version, char *out, size_t outSize);
/* Finds the SHA-256 for fileName in a sha256sum-style text. out gets 64 lowercase hex chars. */
int Update_FindChecksum(const char *sums, const char *fileName, char out[65]);
/* ".../releases/tag/v1.6.0" -> "v1.6.0" (a release page's address). Returns 0 if not a safe tag. */
int Update_TagFromReleaseUrl(const char *url, char *out, size_t outSize);

#ifndef NSM_PARSE_ONLY
#include <windows.h>

/* Check results: wParam of the check message. lParam = 1 for a manual check. */
#define UPDATE_NONE  0   /* already on the latest version */
#define UPDATE_NEWER 1   /* a newer release exists        */
#define UPDATE_ERROR 2   /* could not reach GitHub        */

/* Download results: wParam of the download message. lParam = 1 for the portable file. */
#define UPDATE_READY          10  /* verified file is ready: Update_DownloadedFile() */
#define UPDATE_FAIL_DOWNLOAD  11  /* could not download                              */
#define UPDATE_FAIL_VERIFY    12  /* checksum or version did not match               */
#define UPDATE_FAIL_WRITE     13  /* could not save the file                         */
#define UPDATE_CANCELLED      14  /* the user cancelled the download                 */

BOOL           Update_IsConfigured(void);          /* FALSE in local builds without a repository */
void           Update_Init(HWND notifyWindow, UINT checkMessage, UINT downloadMessage);
BOOL           Update_CheckAsync(BOOL manual);     /* FALSE if a check is already running */
BOOL           Update_HasNewer(void);
/* Why the last check failed: GitHub's HTTP status, or 0 and the Windows error when no answer came. */
void           Update_CheckProblem(DWORD *httpStatus, DWORD *windowsError);
const wchar_t *Update_LatestTag(void);             /* e.g. L"v1.3.0" */
const wchar_t *Update_LatestDisplay(void);         /* e.g. L"1.3"    */

/* portable = TRUE downloads NetSpeedMeter.exe and saves it as destPath;
   otherwise the installer is saved in %TEMP%\NetSpeedMeter-Update\. */
BOOL           Update_DownloadAsync(BOOL portable, const wchar_t *destPath);
BOOL           Update_IsDownloading(void);
void           Update_GetProgress(DWORD *done, DWORD *total);   /* bytes of the main file; total 0 = unknown */
void           Update_CancelDownload(void);
const wchar_t *Update_DownloadedFile(void);

void           Update_OpenReleasePage(void);       /* latest release, or the newer one found */
void           Update_OpenReleaseNotes(const char *version);   /* a given version's release page */
void           Update_OpenProjectPage(void);
void           Update_OpenDownloadPage(void);     /* the website's download page */
#endif

#endif
