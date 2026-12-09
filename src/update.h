/*
 * Update check: asks GitHub for the latest published release of this project
 * and compares it with the running version. Nothing is downloaded or installed
 * automatically; the user is only told, and can open the release page.
 */
#ifndef NSM_UPDATE_H
#define NSM_UPDATE_H

#include <stddef.h>

/* Pure helpers (no Windows dependencies, unit-tested on any OS). */
int Update_ParseVersion(const char *s, int *major, int *minor, int *patch);
int Update_CompareVersions(const char *a, const char *b);   /* <0, 0 or >0 */
int Update_ExtractJsonString(const char *json, const char *key, char *out, size_t outSize);
int Update_IsSafeTag(const char *tag);

#ifndef NSM_PARSE_ONLY
#include <windows.h>

/* Result codes, delivered as wParam of the message given to Update_Init. lParam = 1 for a manual check. */
#define UPDATE_NONE  0   /* already on the latest version */
#define UPDATE_NEWER 1   /* a newer release exists        */
#define UPDATE_ERROR 2   /* could not reach GitHub        */

BOOL           Update_IsConfigured(void);          /* FALSE in local builds without a repository */
void           Update_Init(HWND notifyWindow, UINT message);
BOOL           Update_CheckAsync(BOOL manual);     /* FALSE if a check is already running */
BOOL           Update_HasNewer(void);
const wchar_t *Update_LatestTag(void);
void           Update_OpenReleasePage(void);
void           Update_OpenProjectPage(void);
#endif

#endif
