/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 */
/*
 * Updates for Net Speed Meter (see update.h).
 *
 * Network use: HTTPS requests to api.github.com (version check) and github.com
 * (downloads of this project's own release files). The requests carry only the
 * app name and version in the User-Agent header. No personal data is sent.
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

static void PrintNumber(char *out, size_t outSize, size_t *pos, int n)
{
    char tmp[12];
    int len = 0;
    if (n == 0) tmp[len++] = '0';
    while (n > 0 && len < (int)sizeof(tmp)) { tmp[len++] = (char)('0' + n % 10); n /= 10; }
    while (len > 0 && *pos + 1 < outSize) out[(*pos)++] = tmp[--len];
}

int Update_DisplayVersion(const char *version, char *out, size_t outSize)
{
    int a, b, c;
    size_t pos = 0;
    if (!out || outSize < 2 || !Update_ParseVersion(version, &a, &b, &c)) return 0;
    PrintNumber(out, outSize, &pos, a);
    if (pos + 1 < outSize) out[pos++] = '.';
    PrintNumber(out, outSize, &pos, b);
    if (c != 0) {
        if (pos + 1 < outSize) out[pos++] = '.';
        PrintNumber(out, outSize, &pos, c);
    }
    out[pos] = 0;
    return 1;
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

static int IsHex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

int Update_FindChecksum(const char *sums, const char *fileName, char out[65])
{
    size_t nameLen = strlen(fileName);
    const char *line = sums;
    if (!sums || !nameLen) return 0;
    while (*line) {
        const char *end = line;
        while (*end && *end != '\n') end++;
        const char *p = line;
        int i = 0;
        while (i < 64 && p < end && IsHex(*p)) { p++; i++; }
        if (i == 64 && p < end && (*p == ' ' || *p == '\t')) {
            const char *name = p;
            while (name < end && (*name == ' ' || *name == '\t')) name++;
            if (name < end && *name == '*') name++;          /* "binary mode" marker */
            const char *nameEnd = end;
            while (nameEnd > name && (nameEnd[-1] == '\r' || nameEnd[-1] == ' ')) nameEnd--;
            if ((size_t)(nameEnd - name) == nameLen && memcmp(name, fileName, nameLen) == 0) {
                for (int k = 0; k < 64; k++) {
                    char c = line[k];
                    out[k] = (c >= 'A' && c <= 'F') ? (char)(c - 'A' + 'a') : c;
                }
                out[64] = 0;
                return 1;
            }
        }
        line = *end ? end + 1 : end;
    }
    return 0;
}

#ifndef NSM_PARSE_ONLY
/* ------------------------------------------------------------------------- */
/* Windows part                                                              */
/* ------------------------------------------------------------------------- */

#include <winhttp.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include "version.h"

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

#define MAX_API_BODY   (1024 * 1024)
#define MAX_FILE_BODY  (64 * 1024 * 1024)
#define SETUP_ASSET    "NetSpeedMeter-Setup.exe"
#define PORTABLE_ASSET "NetSpeedMeter.exe"
#define SUMS_ASSET     "SHA256SUMS.txt"

static HWND          g_notify;
static UINT          g_checkMsg, g_downloadMsg;
static volatile LONG g_checking, g_downloading;
static volatile LONG g_hasNewer;
static wchar_t       g_latestW[64], g_latestDisplayW[32];
static char          g_latestA[64];
static wchar_t       g_destPath[MAX_PATH];
static BOOL          g_destPortable;
static volatile LONG g_dlDone, g_dlTotal, g_dlCancel;   /* progress of the main file */

static void wfmt(wchar_t *buf, size_t n, const wchar_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, n, fmt, ap);
    va_end(ap);
    buf[n - 1] = 0;
}

BOOL Update_IsConfigured(void) { return APP_GITHUB_REPO[0] != 0; }

void Update_Init(HWND notifyWindow, UINT checkMessage, UINT downloadMessage)
{
    g_notify = notifyWindow;
    g_checkMsg = checkMessage;
    g_downloadMsg = downloadMessage;
}

BOOL Update_HasNewer(void) { return g_hasNewer != 0; }
const wchar_t *Update_LatestTag(void) { return g_latestW; }
const wchar_t *Update_LatestDisplay(void) { return g_latestDisplayW; }
BOOL Update_IsDownloading(void) { return g_downloading != 0; }
void Update_CancelDownload(void) { InterlockedExchange(&g_dlCancel, 1); }

void Update_GetProgress(DWORD *done, DWORD *total)
{
    *done = (DWORD)g_dlDone;
    *total = (DWORD)g_dlTotal;
}
const wchar_t *Update_DownloadedFile(void) { return g_destPath; }

/* GET an https:// URL into memory (redirects are followed). Returns NULL on failure.
   With progress = TRUE it reports bytes in g_dlDone/g_dlTotal and stops if cancelled. */
static char *HttpGet(const wchar_t *url, const wchar_t *headers, DWORD maxBytes, DWORD *status, DWORD *outLen,
                     BOOL progress)
{
    HINTERNET session = NULL, connect = NULL, request = NULL;
    URL_COMPONENTSW uc;
    wchar_t host[256], path[2048];
    char *buf = NULL;
    DWORD len = 0, cap = 0, size = sizeof(DWORD);
    const wchar_t *agent = L"NetSpeedMeter/" APP_VERSION_W;

    *status = 0;
    *outLen = 0;
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = ARRAYSIZE(host);
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = ARRAYSIZE(path);
    if (!WinHttpCrackUrl(url, 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) return NULL;

    session = WinHttpOpen(agent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        session = WinHttpOpen(agent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto done;
    WinHttpSetTimeouts(session, 15000, 15000, 30000, 60000);

    connect = WinHttpConnect(session, host, uc.nPort, 0);
    if (!connect) goto done;
    request = WinHttpOpenRequest(connect, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request) goto done;
    if (!WinHttpSendRequest(request, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS,
                            headers ? (DWORD)-1L : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
        goto done;
    if (!WinHttpReceiveResponse(request, NULL)) goto done;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, status, &size, WINHTTP_NO_HEADER_INDEX);
    if (progress) {
        DWORD total = 0;
        size = sizeof(total);
        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &total, &size, WINHTTP_NO_HEADER_INDEX))
            InterlockedExchange(&g_dlTotal, (LONG)total);
    }

    for (;;) {
        DWORD avail = 0, got = 0;
        if (!WinHttpQueryDataAvailable(request, &avail) || avail == 0) break;
        if (len + avail + 1 > maxBytes) { free(buf); buf = NULL; goto done; }   /* too big: refuse */
        if (len + avail + 1 > cap) {
            DWORD newCap = (len + avail + 1) * 2;
            if (newCap > maxBytes) newCap = maxBytes;
            char *nb = (char *)realloc(buf, newCap);
            if (!nb) { free(buf); buf = NULL; goto done; }
            buf = nb;
            cap = newCap;
        }
        if (!WinHttpReadData(request, buf + len, avail, &got) || got == 0) break;
        len += got;
        if (progress) {
            InterlockedExchange(&g_dlDone, (LONG)len);
            if (g_dlCancel) { free(buf); buf = NULL; goto done; }
        }
    }
    if (buf) {
        buf[len] = 0;
        *outLen = len;
    }

done:
    if (request) WinHttpCloseHandle(request);
    if (connect) WinHttpCloseHandle(connect);
    if (session) WinHttpCloseHandle(session);
    return buf;
}

/* ---- check --------------------------------------------------------------- */

static DWORD WINAPI CheckThread(LPVOID param)
{
    LPARAM manual = (LPARAM)(INT_PTR)param;
    WPARAM result = UPDATE_ERROR;
    wchar_t url[300];
    char tag[64] = { 0 };
    DWORD status = 0, len = 0;

    wfmt(url, ARRAYSIZE(url), L"https://api.github.com/repos/%ls/releases/latest", APP_GITHUB_REPO);
    char *body = HttpGet(url, L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n",
                         MAX_API_BODY, &status, &len, FALSE);

    if (status == 200 && body && Update_ExtractJsonString(body, "tag_name", tag, sizeof(tag)) &&
        Update_IsSafeTag(tag)) {
        if (Update_CompareVersions(tag, APP_VERSION_STR) > 0) {
            char display[32];
            lstrcpynA(g_latestA, tag, (int)sizeof(g_latestA));
            MultiByteToWideChar(CP_UTF8, 0, tag, -1, g_latestW, ARRAYSIZE(g_latestW));
            if (!Update_DisplayVersion(tag, display, sizeof(display))) lstrcpynA(display, tag, (int)sizeof(display));
            MultiByteToWideChar(CP_UTF8, 0, display, -1, g_latestDisplayW, ARRAYSIZE(g_latestDisplayW));
            InterlockedExchange(&g_hasNewer, 1);
            result = UPDATE_NEWER;
        } else {
            result = UPDATE_NONE;
        }
    } else if (status == 404) {
        result = UPDATE_NONE;          /* no release published yet */
    }
    free(body);

    InterlockedExchange(&g_checking, 0);
    if (g_notify) PostMessageW(g_notify, g_checkMsg, result, manual);
    return 0;
}

BOOL Update_CheckAsync(BOOL manual)
{
    if (!Update_IsConfigured()) return FALSE;
    if (InterlockedCompareExchange(&g_checking, 1, 0) != 0) return FALSE;
    HANDLE t = CreateThread(NULL, 0, CheckThread, (LPVOID)(INT_PTR)manual, 0, NULL);
    if (!t) {
        InterlockedExchange(&g_checking, 0);
        return FALSE;
    }
    CloseHandle(t);
    return TRUE;
}

/* ---- download and verify ----------------------------------------------- */

static BOOL Sha256Hex(const BYTE *data, DWORD len, char out[65])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BYTE digest[32];
    BOOL ok = FALSE;
    static const char hex[] = "0123456789abcdef";

    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) != 0) return FALSE;
    if (BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0) == 0 &&
        BCryptHashData(hash, (PUCHAR)data, len, 0) == 0 &&
        BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0) {
        for (int i = 0; i < 32; i++) {
            out[i * 2] = hex[digest[i] >> 4];
            out[i * 2 + 1] = hex[digest[i] & 15];
        }
        out[64] = 0;
        ok = TRUE;
    }
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

/* The file's version resource must say "Net Speed Meter" and the expected version. */
static BOOL FileIsExpectedVersion(const wchar_t *path, const char *tag)
{
    DWORD dummy = 0, size = GetFileVersionInfoSizeW(path, &dummy);
    BOOL ok = FALSE;
    if (!size) return FALSE;
    void *info = malloc(size);
    if (!info) return FALSE;
    if (GetFileVersionInfoW(path, 0, size, info)) {
        struct { WORD lang, codepage; } *tr = NULL;
        UINT trLen = 0;
        if (VerQueryValueW(info, L"\\VarFileInfo\\Translation", (void **)&tr, &trLen) && tr && trLen >= 4) {
            wchar_t key[96];
            wchar_t *name = NULL, *ver = NULL;
            UINT n1 = 0, n2 = 0;
            /* look the strings up with lower- and upper-case block names */
            static const wchar_t *forms[2] = { L"\\StringFileInfo\\%04x%04x\\%ls", L"\\StringFileInfo\\%04X%04X\\%ls" };
            for (int f = 0; f < 2 && !(name && ver); f++) {
                wfmt(key, ARRAYSIZE(key), forms[f], tr->lang, tr->codepage, L"ProductName");
                if (!VerQueryValueW(info, key, (void **)&name, &n1)) name = NULL;
                wfmt(key, ARRAYSIZE(key), forms[f], tr->lang, tr->codepage, L"ProductVersion");
                if (!VerQueryValueW(info, key, (void **)&ver, &n2)) ver = NULL;
            }
            if (name && ver && lstrcmpiW(name, L"Net Speed Meter") == 0) {
                char verA[64];
                WideCharToMultiByte(CP_UTF8, 0, ver, -1, verA, sizeof(verA), NULL, NULL);
                ok = Update_CompareVersions(verA, tag) == 0;
            }
        }
    }
    free(info);
    return ok;
}

static BOOL WriteWholeFile(const wchar_t *path, const char *data, DWORD len)
{
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    BOOL ok;
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    ok = WriteFile(f, data, len, &written, NULL) && written == len;
    ok = FlushFileBuffers(f) && ok;
    CloseHandle(f);
    if (!ok) DeleteFileW(path);
    return ok;
}

static DWORD WINAPI DownloadThread(LPVOID param)
{
    (void)param;
    WPARAM result = UPDATE_FAIL_DOWNLOAD;
    const char *asset = g_destPortable ? PORTABLE_ASSET : SETUP_ASSET;
    wchar_t url[400], assetW[64];
    char expected[65], actual[65];
    DWORD status = 0, len = 0, sumsLen = 0;
    char *file = NULL, *sums = NULL;

    MultiByteToWideChar(CP_UTF8, 0, asset, -1, assetW, ARRAYSIZE(assetW));
    wfmt(url, ARRAYSIZE(url), L"https://github.com/%ls/releases/download/%ls/" L"SHA256SUMS.txt",
         APP_GITHUB_REPO, g_latestW);
    sums = HttpGet(url, NULL, MAX_API_BODY, &status, &sumsLen, FALSE);
    if (status != 200 || !sums) goto done;
    if (!Update_FindChecksum(sums, asset, expected)) { result = UPDATE_FAIL_VERIFY; goto done; }

    wfmt(url, ARRAYSIZE(url), L"https://github.com/%ls/releases/download/%ls/%ls", APP_GITHUB_REPO, g_latestW, assetW);
    file = HttpGet(url, NULL, MAX_FILE_BODY, &status, &len, TRUE);
    if (g_dlCancel) { result = UPDATE_CANCELLED; goto done; }
    if (status != 200 || !file || len < 1024) goto done;

    if (!Sha256Hex((const BYTE *)file, len, actual) || strcmp(actual, expected) != 0) {
        result = UPDATE_FAIL_VERIFY;
        goto done;
    }
    if (!WriteWholeFile(g_destPath, file, len)) { result = UPDATE_FAIL_WRITE; goto done; }
    if (!FileIsExpectedVersion(g_destPath, g_latestA)) {
        DeleteFileW(g_destPath);
        result = UPDATE_FAIL_VERIFY;
        goto done;
    }
    result = UPDATE_READY;

done:
    free(file);
    free(sums);
    InterlockedExchange(&g_downloading, 0);
    if (g_notify) PostMessageW(g_notify, g_downloadMsg, result, g_destPortable ? 1 : 0);
    return 0;
}

BOOL Update_DownloadAsync(BOOL portable, const wchar_t *destPath)
{
    if (!Update_IsConfigured() || !g_hasNewer || !Update_IsSafeTag(g_latestA)) return FALSE;
    if (InterlockedCompareExchange(&g_downloading, 1, 0) != 0) return FALSE;

    InterlockedExchange(&g_dlDone, 0);
    InterlockedExchange(&g_dlTotal, 0);
    InterlockedExchange(&g_dlCancel, 0);
    g_destPortable = portable;
    if (portable) {
        lstrcpynW(g_destPath, destPath, ARRAYSIZE(g_destPath));
    } else {
        wchar_t dir[MAX_PATH];
        DWORD n = GetTempPathW(ARRAYSIZE(dir), dir);
        if (n == 0 || n > MAX_PATH - 40) { InterlockedExchange(&g_downloading, 0); return FALSE; }
        lstrcatW(dir, L"NetSpeedMeter-Update");
        CreateDirectoryW(dir, NULL);
        wfmt(g_destPath, ARRAYSIZE(g_destPath), L"%ls\\" L"NetSpeedMeter-Setup.exe", dir);
    }

    HANDLE t = CreateThread(NULL, 0, DownloadThread, NULL, 0, NULL);
    if (!t) {
        InterlockedExchange(&g_downloading, 0);
        return FALSE;
    }
    CloseHandle(t);
    return TRUE;
}

/* ---- pages --------------------------------------------------------------- */

static void OpenUrl(const wchar_t *url)
{
    ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}

void Update_OpenReleasePage(void)
{
    wchar_t url[400];
    if (!Update_IsConfigured()) return;
    if (g_latestW[0] && Update_IsSafeTag(g_latestA))
        wfmt(url, ARRAYSIZE(url), L"https://github.com/%ls/releases/tag/%ls", APP_GITHUB_REPO, g_latestW);
    else
        wfmt(url, ARRAYSIZE(url), L"https://github.com/%ls/releases/latest", APP_GITHUB_REPO);
    OpenUrl(url);
}

void Update_OpenReleaseNotes(const char *version)
{
    wchar_t url[400], verW[64];
    if (!Update_IsConfigured() || !Update_IsSafeTag(version)) return;
    MultiByteToWideChar(CP_UTF8, 0, version, -1, verW, ARRAYSIZE(verW));
    wfmt(url, ARRAYSIZE(url), L"https://github.com/%ls/releases/tag/v%ls", APP_GITHUB_REPO, verW);
    OpenUrl(url);
}

void Update_OpenProjectPage(void)
{
    wchar_t url[400];
    if (!Update_IsConfigured()) return;
    wfmt(url, ARRAYSIZE(url), L"https://github.com/%ls", APP_GITHUB_REPO);
    OpenUrl(url);
}
#endif
