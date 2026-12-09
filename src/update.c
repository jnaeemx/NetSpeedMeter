/*
 * Update check for Net Speed Meter.
 *
 * Sends one HTTPS GET to https://api.github.com/repos/<owner>/<repo>/releases/latest
 * and reads "tag_name". The request carries only the app name and version in the
 * User-Agent header (GitHub's API requires one). No personal data is sent.
 */
#include "update.h"
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Pure helpers                                                              */
/* ------------------------------------------------------------------------- */

int Update_ParseVersion(const char *s, int *major, int *minor, int *patch)
{
    int v[3] = { 0, 0, 0 };
    int parts = 0;
    if (!s) return 0;
    if (*s == 'v' || *s == 'V') s++;
    while (parts < 3) {
        long x = 0;
        int digits = 0;
        if (*s < '0' || *s > '9') break;
        while (*s >= '0' && *s <= '9') {
            if (++digits > 6) return 0;
            x = x * 10 + (*s++ - '0');
        }
        v[parts++] = (int)x;
        if (*s != '.') break;
        s++;
    }
    if (parts < 2) return 0;
    *major = v[0];
    *minor = v[1];
    *patch = v[2];
    return 1;
}

int Update_CompareVersions(const char *a, const char *b)
{
    int a1, a2, a3, b1, b2, b3;
    if (!Update_ParseVersion(a, &a1, &a2, &a3)) a1 = a2 = a3 = 0;
    if (!Update_ParseVersion(b, &b1, &b2, &b3)) b1 = b2 = b3 = 0;
    if (a1 != b1) return a1 < b1 ? -1 : 1;
    if (a2 != b2) return a2 < b2 ? -1 : 1;
    if (a3 != b3) return a3 < b3 ? -1 : 1;
    return 0;
}

/* Finds "key": "value" in a JSON text and copies value (escape sequences kept simple). */
int Update_ExtractJsonString(const char *json, const char *key, char *out, size_t outSize)
{
    char needle[64];
    size_t klen = strlen(key);
    if (!json || !out || outSize == 0 || klen + 3 > sizeof(needle)) return 0;
    needle[0] = '"';
    memcpy(needle + 1, key, klen);
    needle[klen + 1] = '"';
    needle[klen + 2] = 0;

    const char *p = json;
    while ((p = strstr(p, needle)) != NULL) {
        const char *q = p + klen + 2;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') q++;
        if (*q == ':') {
            q++;
            while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') q++;
            if (*q == '"') {
                size_t n = 0;
                q++;
                while (*q && *q != '"' && n + 1 < outSize) {
                    if (*q == '\\' && q[1]) q++;
                    out[n++] = *q++;
                }
                out[n] = 0;
                return *q == '"';
            }
        }
        p++;
    }
    return 0;
}

/* Only letters, digits, '.', '-' and '_' may go into a URL built from a tag. */
int Update_IsSafeTag(const char *tag)
{
    if (!tag || !*tag) return 0;
    for (; *tag; tag++) {
        char c = *tag;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-' || c == '_'))
            return 0;
    }
    return 1;
}

#ifndef NSM_PARSE_ONLY
/* ------------------------------------------------------------------------- */
/* Windows part                                                              */
/* ------------------------------------------------------------------------- */

#include <winhttp.h>
#include <shellapi.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include "version.h"

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

#define MAX_BODY (1024 * 1024)

static HWND          g_notify;
static UINT          g_message;
static volatile LONG g_running;
static volatile LONG g_hasNewer;
static wchar_t       g_latestW[64];
static char          g_latestA[64];

static void wfmt(wchar_t *buf, size_t n, const wchar_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, n, fmt, ap);
    va_end(ap);
    buf[n - 1] = 0;
}

BOOL Update_IsConfigured(void) { return APP_GITHUB_REPO[0] != 0; }

void Update_Init(HWND notifyWindow, UINT message)
{
    g_notify = notifyWindow;
    g_message = message;
}

BOOL Update_HasNewer(void) { return g_hasNewer != 0; }

const wchar_t *Update_LatestTag(void) { return g_latestW; }

static char *HttpGet(const wchar_t *host, const wchar_t *path, DWORD *status)
{
    HINTERNET session = NULL, connect = NULL, request = NULL;
    char *buf = NULL;
    DWORD len = 0, cap = 0, size = sizeof(DWORD);
    const wchar_t *agent = L"NetSpeedMeter/" APP_VERSION_W;

    *status = 0;
    session = WinHttpOpen(agent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        session = WinHttpOpen(agent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto done;
    WinHttpSetTimeouts(session, 10000, 10000, 15000, 15000);

    connect = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) goto done;
    request = WinHttpOpenRequest(connect, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request) goto done;
    if (!WinHttpSendRequest(request,
                            L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n",
                            (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
        goto done;
    if (!WinHttpReceiveResponse(request, NULL)) goto done;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, status, &size, WINHTTP_NO_HEADER_INDEX);

    for (;;) {
        DWORD avail = 0, got = 0;
        if (!WinHttpQueryDataAvailable(request, &avail) || avail == 0) break;
        if (len + avail + 1 > MAX_BODY) break;
        if (len + avail + 1 > cap) {
            DWORD newCap = (len + avail + 1) * 2;
            if (newCap > MAX_BODY) newCap = MAX_BODY;
            char *nb = (char *)realloc(buf, newCap);
            if (!nb) break;
            buf = nb;
            cap = newCap;
        }
        if (!WinHttpReadData(request, buf + len, avail, &got) || got == 0) break;
        len += got;
    }
    if (buf) buf[len] = 0;

done:
    if (request) WinHttpCloseHandle(request);
    if (connect) WinHttpCloseHandle(connect);
    if (session) WinHttpCloseHandle(session);
    return buf;
}

static DWORD WINAPI CheckThread(LPVOID param)
{
    LPARAM manual = (LPARAM)(INT_PTR)param;
    WPARAM result = UPDATE_ERROR;
    wchar_t path[300];
    char tag[64] = { 0 };
    DWORD status = 0;

    wfmt(path, 300, L"/repos/%ls/releases/latest", APP_GITHUB_REPO);
    char *body = HttpGet(L"api.github.com", path, &status);

    if (status == 200 && body && Update_ExtractJsonString(body, "tag_name", tag, sizeof(tag)) &&
        Update_IsSafeTag(tag)) {
        if (Update_CompareVersions(tag, APP_VERSION_STR) > 0) {
            lstrcpynA(g_latestA, tag, (int)sizeof(g_latestA));
            MultiByteToWideChar(CP_UTF8, 0, tag, -1, g_latestW, 64);
            InterlockedExchange(&g_hasNewer, 1);
            result = UPDATE_NEWER;
        } else {
            result = UPDATE_NONE;
        }
    } else if (status == 404) {
        result = UPDATE_NONE;          /* no release published yet */
    }
    free(body);

    InterlockedExchange(&g_running, 0);
    if (g_notify) PostMessageW(g_notify, g_message, result, manual);
    return 0;
}

BOOL Update_CheckAsync(BOOL manual)
{
    if (!Update_IsConfigured()) return FALSE;
    if (InterlockedCompareExchange(&g_running, 1, 0) != 0) return FALSE;
    HANDLE t = CreateThread(NULL, 0, CheckThread, (LPVOID)(INT_PTR)manual, 0, NULL);
    if (!t) {
        InterlockedExchange(&g_running, 0);
        return FALSE;
    }
    CloseHandle(t);
    return TRUE;
}

static void OpenUrl(const wchar_t *url)
{
    ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}

void Update_OpenReleasePage(void)
{
    wchar_t url[400];
    if (!Update_IsConfigured()) return;
    if (g_latestW[0] && Update_IsSafeTag(g_latestA))
        wfmt(url, 400, L"https://github.com/%ls/releases/tag/%ls", APP_GITHUB_REPO, g_latestW);
    else
        wfmt(url, 400, L"https://github.com/%ls/releases/latest", APP_GITHUB_REPO);
    OpenUrl(url);
}

void Update_OpenProjectPage(void)
{
    wchar_t url[400];
    if (!Update_IsConfigured()) return;
    wfmt(url, 400, L"https://github.com/%ls", APP_GITHUB_REPO);
    OpenUrl(url);
}
#endif
