/* Tests for selfheal.h. build.sh compiles and runs this with the host's compiler before it builds
   VODKA-CoreUltra.exe: a change that breaks the repairs stops the build. GPL-3.0-or-later. */
#include <stdio.h>
#include <string.h>
#include "selfheal.h"

static int failures;

static void expect(int ok, const char *what) {
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static int set(char *buf, const char *key, const char *want, char *old) {
    size_t n = strlen(buf);
    int r = sh_json_set(buf, &n, 4096, key, want, old, 64);
    buf[n] = 0;
    return r;
}

int main(void) {
    static char buf[4096], old[64];
    /* The launcher's own layout (launcher-config.json as VODKA 0.7.0 writes it). */
    strcpy(buf,
           "{\n  \"launch\": {\n    \"console\": \"series-s\",\n    \"rt\": \"hardware\",\n"
           "    \"lazyPipelines\": false,\n    \"asyncCompute\": true,\n    \"gpuCrashDiagnostics\": true,\n"
           "    \"cardBudget\": null\n  }\n}\n");
    expect(set(buf, "rt", "\"off\"", old) == 1 && strcmp(old, "\"hardware\"") == 0, "rt hardware -> off");
    expect(strstr(buf, "\"rt\": \"off\",\n") != 0, "rt written in place");
    expect(set(buf, "rt", "\"off\"", old) == 0, "rt already off");
    expect(set(buf, "lazyPipelines", "true", old) == 1 && strcmp(old, "false") == 0, "lazyPipelines false -> true");
    expect(set(buf, "asyncCompute", "false", old) == 1, "asyncCompute true -> false");
    expect(set(buf, "gpuCrashDiagnostics", "false", old) == 1, "gpuCrashDiagnostics true -> false");
    expect(strstr(buf, "\"cardBudget\": null\n") != 0, "the rest kept");
    expect(strstr(buf, "\"console\": \"series-s\",") != 0, "other strings kept");
    /* Absent keys, keys named twice, and objects are left alone. */
    expect(set(buf, "missing", "true", old) == -1, "absent key");
    expect(set(buf, "launch", "true", old) == -1, "object value");
    strcpy(buf, "{\"rt\": \"off\", \"x\": {\"rt\": \"hardware\"}}");
    expect(set(buf, "rt", "\"off\"", old) == -1, "named twice");
    /* A string equal to the key is not the key. */
    strcpy(buf, "{\"name\": \"rt\", \"rt\": \"hardware\"}");
    expect(set(buf, "rt", "\"off\"", old) == 1 && strcmp(buf, "{\"name\": \"rt\", \"rt\": \"off\"}") == 0, "string equal to key");
    /* Escaped quotes inside a string value. */
    strcpy(buf, "{\"path\": \"C:\\\\a \\\"b\\\"\", \"rt\": \"hardware\"}");
    expect(set(buf, "rt", "\"off\"", old) == 1, "escapes skipped");
    /* No room: nothing changes. */
    {
        char small[32] = "{\"rt\": \"off\"}";
        size_t n = strlen(small);
        expect(sh_json_set(small, &n, n, "rt", "\"hardware\"", old, 64) == -1 && strcmp(small, "{\"rt\": \"off\"}") == 0,
               "no room");
    }
    if (failures) {
        printf("%d selfheal test(s) failed\n", failures);
        return 1;
    }
    printf("selfheal tests passed\n");
    return 0;
}
