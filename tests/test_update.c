/* Unit tests for the update helpers. Runs on any OS:
 *   cc -std=c11 -DNSM_PARSE_ONLY -Isrc tests/test_update.c src/update.c -o test_update && ./test_update
 */
#include <stdio.h>
#include <string.h>
#include "update.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
    int a, b, c;
    char out[64];

    /* version parsing */
    CHECK(Update_ParseVersion("1.2.3", &a, &b, &c) && a == 1 && b == 2 && c == 3);
    CHECK(Update_ParseVersion("v10.0.12", &a, &b, &c) && a == 10 && b == 0 && c == 12);
    CHECK(Update_ParseVersion("V2.5", &a, &b, &c) && a == 2 && b == 5 && c == 0);
    CHECK(Update_ParseVersion("1.4.0-beta", &a, &b, &c) && a == 1 && b == 4 && c == 0);
    CHECK(!Update_ParseVersion("latest", &a, &b, &c));
    CHECK(!Update_ParseVersion("1", &a, &b, &c));
    CHECK(!Update_ParseVersion("", &a, &b, &c));
    CHECK(!Update_ParseVersion("9999999.1.1", &a, &b, &c));

    /* comparisons */
    CHECK(Update_CompareVersions("v1.1.1", "1.1.0") > 0);
    CHECK(Update_CompareVersions("v1.2.0", "1.10.0") < 0);
    CHECK(Update_CompareVersions("v2.0.0", "1.99.99") > 0);
    CHECK(Update_CompareVersions("1.1.0", "v1.1.0") == 0);
    CHECK(Update_CompareVersions("garbage", "1.0.0") < 0);

    /* JSON extraction (shape of the GitHub "latest release" response) */
    const char *json =
        "{\"url\":\"https://api.github.com/repos/o/r/releases/1\",\"html_url\":\"https://github.com/o/r/releases/tag/v1.3.0\","
        "\"id\":1,\"author\":{\"login\":\"o\"},\"tag_name\" : \"v1.3.0\",\"name\":\"Net Speed Meter 1.3.0\","
        "\"body\":\"Fixes \\\"quoted\\\" text\"}";
    CHECK(Update_ExtractJsonString(json, "tag_name", out, sizeof out) && strcmp(out, "v1.3.0") == 0);
    CHECK(Update_ExtractJsonString(json, "body", out, sizeof out) && strcmp(out, "Fixes \"quoted\" text") == 0);
    CHECK(!Update_ExtractJsonString(json, "missing", out, sizeof out));
    CHECK(!Update_ExtractJsonString("{\"tag_name\": 5}", "tag_name", out, sizeof out));
    CHECK(!Update_ExtractJsonString("{\"tag_name\": \"unterminated", "tag_name", out, sizeof out));

    /* tags that may be placed into a URL */
    CHECK(Update_IsSafeTag("v1.2.3"));
    CHECK(Update_IsSafeTag("v1.2.3-rc_1"));
    CHECK(!Update_IsSafeTag("v1/../../evil"));
    CHECK(!Update_IsSafeTag("v1.0 \"x\""));
    CHECK(!Update_IsSafeTag(""));

    if (failures) {
        printf("%d test(s) failed\n", failures);
        return 1;
    }
    printf("all update tests passed\n");
    return 0;
}
