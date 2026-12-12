/*
 * The processor's kinds of core, read from the bytes Windows'
 * GetLogicalProcessorInformationEx fills: the same rules as
 * crates/larp-core/src/cpu.rs (Kinds::of, widened), in C with no library,
 * for VODKA-CoreUltra.exe. Nothing here calls the system, so it is tested
 * on any machine (topology_test.c).
 *
 * Core Ultra X9 388H: 4 P-cores and 8 E-cores under one 18 MB L3 (the
 * ring), 4 LP E-cores on a low-power island with no L3. The game gets the
 * P- and E-cores; the island stays out.
 */
#ifndef VODKA_TOPOLOGY_H
#define VODKA_TOPOLOGY_H

typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;

#define TOPO_MAX 64
/* Fewer processors than this in the fastest cores and the cores sharing
 * their L3 join them (larp-core WIDEN_UNDER). */
#define TOPO_WIDEN_UNDER 8

typedef struct {
    int cores;           /* how many cores were read; -1: not one group / malformed */
    u8 class_of[TOPO_MAX];
    u64 mask_of[TOPO_MAX];
    int l3s;
    u64 l3_mask[TOPO_MAX];
} Topology;

typedef struct {
    u64 fastest;  /* P-cores */
    u64 sharing;  /* lower-class cores under the P-cores' L3: E-cores */
    u64 island;   /* lower-class cores under no such L3: LP E-cores */
    int fastest_cores, sharing_cores, island_cores;
    u64 game;     /* where the game should run; 0: leave VODKA's own placement */
    int translators;
} Kinds;

static u64 topo_word(const u8 *b, u32 at, u32 n) {
    u64 v = 0;
    while (n-- > 0) v = (v << 8) | b[at + n];
    return v;
}

static int topo_bits(u64 m) {
    int n = 0;
    while (m) { n += (int)(m & 1); m >>= 1; }
    return n;
}

/* RelationProcessorCore entries: class at 9, group count at 30, mask at 32,
 * group at 40 (48 bytes). */
static void topo_read_cores(Topology *t, const u8 *b, u32 len) {
    u32 at = 0;
    t->cores = 0;
    while (at + 8 <= len) {
        u32 rel = (u32)topo_word(b, at, 4), size = (u32)topo_word(b, at + 4, 4);
        if (size < 8 || at + size > len) { t->cores = -1; return; }
        if (rel == 0) {
            if (size < 48 || topo_word(b, at + 30, 2) != 1 || topo_word(b, at + 40, 2) != 0 || t->cores >= TOPO_MAX) {
                t->cores = -1;
                return;
            }
            t->class_of[t->cores] = b[at + 9];
            t->mask_of[t->cores] = topo_word(b, at + 32, 8);
            t->cores++;
        }
        at += size;
    }
    if (t->cores == 0) t->cores = -1;
}

/* RelationCache entries of level 3 in group 0: level at 8, mask at 40,
 * group at 48 (56 bytes). */
static void topo_read_l3(Topology *t, const u8 *b, u32 len) {
    u32 at = 0;
    t->l3s = 0;
    while (at + 8 <= len) {
        u32 rel = (u32)topo_word(b, at, 4), size = (u32)topo_word(b, at + 4, 4);
        if (size < 8 || at + size > len) return;
        if (rel == 2 && size >= 56 && b[at + 8] == 3 && topo_word(b, at + 48, 2) == 0 && t->l3s < TOPO_MAX)
            t->l3_mask[t->l3s++] = topo_word(b, at + 40, 8);
        at += size;
    }
}

static Kinds topo_kinds(const Topology *t) {
    Kinds k;
    int i;
    u8 top = 0;
    u64 shared = 0;
    k.fastest = k.sharing = k.island = k.game = 0;
    k.fastest_cores = k.sharing_cores = k.island_cores = 0;
    k.translators = 0;
    if (t->cores <= 0) return k;
    for (i = 0; i < t->cores; i++) if (t->class_of[i] > top) top = t->class_of[i];
    for (i = 0; i < t->cores; i++)
        if (t->class_of[i] == top) { k.fastest |= t->mask_of[i]; k.fastest_cores++; }
    for (i = 0; i < t->l3s; i++) if (t->l3_mask[i] & k.fastest) shared |= t->l3_mask[i];
    for (i = 0; i < t->cores; i++) {
        u64 m = t->mask_of[i];
        if (t->class_of[i] == top || m == 0) continue;
        if (shared && (m & ~shared) == 0) { k.sharing |= m; k.sharing_cores++; }
        else { k.island |= m; k.island_cores++; }
    }
    if (topo_bits(k.fastest) < TOPO_WIDEN_UNDER && k.sharing) {
        int n;
        k.game = k.fastest | k.sharing;
        n = topo_bits(k.game) / 2;
        k.translators = n < 2 ? 2 : n > 8 ? 8 : n;
    }
    return k;
}

#endif
