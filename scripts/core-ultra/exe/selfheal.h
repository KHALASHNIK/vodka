/*
 * selfheal.h: the edits VODKA-CoreUltra.exe's self-healing makes that need no Windows API, so that
 * selfheal_test.c can run them on any machine (build.sh runs it before it builds the program).
 *
 * The launcher keeps its settings in launcher-config.json. A value there is put back with sh_json_set:
 * the key must stand once, as a key (followed by a colon), with a plain value: a string, true, false,
 * null or a number. Anything else is left as it is.
 *
 * GPL-3.0-or-later, like VODKA.
 */
#ifndef SELFHEAL_H
#define SELFHEAL_H
#include <stddef.h>

/* memmove, without the C runtime. */
static void sh_move(char *d, const char *s, size_t n) {
    if (d < s) {
        for (size_t i = 0; i < n; i++) d[i] = s[i];
    } else if (d > s) {
        while (n) {
            n--;
            d[n] = s[n];
        }
    }
}

static int sh_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* Where the value of "key" stands in JSON text t of n bytes: its offset, with its length in *vlen (a
   string with its quotes, or a bare word). -1: the key is absent, stands more than once, or its value is
   neither (an object or an array). */
static long sh_json_value(const char *t, size_t n, const char *key, size_t *vlen) {
    size_t k = 0;
    long found = -1;
    while (key[k]) k++;
    for (size_t i = 0; i + k + 2 <= n; i++) {
        size_t j = 0, p, e;
        if (t[i] != '"') continue;
        while (j < k && t[i + 1 + j] == key[j]) j++;
        if (j < k || t[i + 1 + k] != '"') continue;
        p = i + k + 2;
        while (p < n && sh_space(t[p])) p++;
        if (p >= n || t[p] != ':') continue; /* a string equal to the key, not the key */
        p++;
        while (p < n && sh_space(t[p])) p++;
        if (p >= n || t[p] == '{' || t[p] == '[') return -1;
        e = p;
        if (t[e] == '"') {
            e++;
            while (e < n && t[e] != '"') e += t[e] == '\\' ? 2 : 1;
            if (e >= n) return -1;
            e++;
        } else {
            while (e < n && t[e] != ',' && t[e] != '}' && t[e] != ']' && !sh_space(t[e])) e++;
        }
        if (found >= 0) return -1; /* named twice: not ours to choose */
        found = (long)p;
        *vlen = e - p;
        i = e;
    }
    return found;
}

/* Sets key's value to want, JSON text such as "\"off\"" or "true". 1: changed, 0: it was so already, -1:
   left alone (see sh_json_value, or no room in cap bytes). old gets the earlier value, cut to oldcap - 1
   bytes. */
static int sh_json_set(char *t, size_t *n, size_t cap, const char *key, const char *want, char *old, size_t oldcap) {
    size_t vlen = 0, w = 0, at;
    long where = sh_json_value(t, *n, key, &vlen);
    if (where < 0) return -1;
    at = (size_t)where;
    while (want[w]) w++;
    if (oldcap) {
        size_t c = vlen < oldcap - 1 ? vlen : oldcap - 1;
        for (size_t i = 0; i < c; i++) old[i] = t[at + i];
        old[c] = 0;
    }
    if (vlen == w) {
        size_t i = 0;
        while (i < w && t[at + i] == want[i]) i++;
        if (i == w) return 0;
    }
    if (*n - vlen + w > cap) return -1;
    sh_move(t + at + w, t + at + vlen, *n - at - vlen);
    for (size_t i = 0; i < w; i++) t[at + i] = want[i];
    *n = *n - vlen + w;
    return 1;
}

#endif
