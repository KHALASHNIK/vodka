/* Tests topology.h on any machine: cc -O2 topology_test.c && ./a.out */
#include <stdio.h>
#include <string.h>
#include "topology.h"

static int failed;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed = 1; } } while (0)

static u8 buf[8192];
static u32 len;

static void put(u32 at, u64 v, int n) { int i; for (i = 0; i < n; i++) buf[at + i] = (u8)(v >> (8 * i)); }

static void core(u8 cls, u64 mask) {
    memset(buf + len, 0, 48);
    put(len, 0, 4); put(len + 4, 48, 4); buf[len + 9] = cls; put(len + 30, 1, 2); put(len + 32, mask, 8);
    len += 48;
}

static void cache(u8 level, u64 mask) {
    memset(buf + len, 0, 56);
    put(len, 2, 4); put(len + 4, 56, 4); buf[len + 8] = level; put(len + 38, 1, 2); put(len + 40, mask, 8);
    len += 56;
}

static Kinds run(void) {
    Topology t;
    topo_read_cores(&t, buf, len);
    topo_read_l3(&t, buf, len);
    return topo_kinds(&t);
}

int main(void) {
    Kinds k;
    int i;

    /* Core Ultra X9 388H: P 0-3 (class 1), E 4-11, LP E 12-15 (class 0); L2s; one L3 over 0-11. */
    len = 0;
    for (i = 0; i < 4; i++) core(1, 1ull << i);
    for (i = 4; i < 16; i++) core(0, 1ull << i);
    for (i = 0; i < 4; i++) cache(2, 1ull << i);
    cache(2, 0x0f0); cache(2, 0xf00); cache(2, 0xf000); cache(3, 0x0fff);
    k = run();
    CHECK(k.fastest == 0x000f && k.sharing == 0x0ff0 && k.island == 0xf000);
    CHECK(k.fastest_cores == 4 && k.sharing_cores == 8 && k.island_cores == 4);
    CHECK(k.game == 0x0fff && k.translators == 6);

    /* Same chip with three classes (P 2, E 1, LP 0). */
    len = 0;
    for (i = 0; i < 4; i++) core(2, 1ull << i);
    for (i = 4; i < 12; i++) core(1, 1ull << i);
    for (i = 12; i < 16; i++) core(0, 1ull << i);
    cache(3, 0x0fff);
    k = run();
    CHECK(k.game == 0x0fff && k.island == 0xf000);

    /* Raptor Lake i9: 8 P-cores x 2 threads (0-15), 16 E-cores: unchanged. */
    len = 0;
    for (i = 0; i < 8; i++) core(1, 3ull << (2 * i));
    for (i = 16; i < 32; i++) core(0, 1ull << i);
    cache(3, 0xffffffffull);
    k = run();
    CHECK(k.game == 0 && k.island == 0);

    /* Ryzen 6C/12T, all alike: unchanged. */
    len = 0;
    for (i = 0; i < 6; i++) core(0, 3ull << (2 * i));
    cache(3, 0xfff);
    k = run();
    CHECK(k.game == 0 && k.fastest == 0xfff);

    /* Lunar Lake: E-cores share no L3: unchanged. */
    len = 0;
    for (i = 0; i < 8; i++) core(i < 4 ? 1 : 0, 1ull << i);
    cache(3, 0x0f);
    k = run();
    CHECK(k.game == 0 && k.island == 0xf0);

    /* Arrow Lake H: 6 P + 8 E on the ring, 2 LP E: 14 cores, 7 translators. */
    len = 0;
    for (i = 0; i < 16; i++) core(i < 6 ? 1 : 0, 1ull << i);
    cache(3, 0x3fff);
    k = run();
    CHECK(k.game == 0x3fff && k.translators == 7);

    /* No L3 named: nothing assumed. */
    len = 0;
    for (i = 0; i < 16; i++) core(i < 4 ? 1 : 0, 1ull << i);
    k = run();
    CHECK(k.game == 0);

    /* Malformed: size past the end; a core in group 1. */
    len = 0; core(1, 1); put(4, 200, 4);
    k = run();
    CHECK(k.game == 0 && k.fastest == 0);
    len = 0; core(1, 1); put(40, 1, 2);
    k = run();
    CHECK(k.fastest == 0);

    puts(failed ? "topology tests FAILED" : "topology tests passed");
    return failed;
}
