//! The host processor's kinds of core, read from the bytes Windows'
//! `GetLogicalProcessorInformationEx` fills. Nothing here calls the system:
//! the caller asks for the bytes (`larp-hle`'s placement, the launcher's
//! hardware page) and this reads them, so the rules can be tested anywhere.
//!
//! Hybrid laptop chips have three kinds of core. Intel's Core Ultra X9 388H
//! (Panther Lake), for one: 4 Cougar Cove P-cores and 8 Darkmont E-cores on
//! one ring under one 18 MB L3, and 4 Darkmont LP E-cores on a low-power
//! island off that ring, with no L3 at all. Windows gives the P-cores the
//! highest efficiency class; what tells the E-cores from the LP E-cores is
//! that the E-cores share the P-cores' L3 ([`Kinds`]).
//!
//! The title was written for eight cores of one kind (seven of them its
//! own). Four P-cores alone are too few for its threads; the E-cores under
//! the same L3 are good company for them, the island is not ([`widened`]).

/// `RelationProcessorCore`.
pub const RELATION_CORE: u32 = 0;
/// `RelationCache`.
pub const RELATION_CACHE: u32 = 2;

/// Below this many processors in the fastest cores, the title's threads
/// get the cores that share those cores' L3 too ([`widened`]; placement's
/// `LARP_CORES_MIN`). Eight keeps every host that runs the title on its
/// P-cores today where it was (a 6-core/12-thread or 8-core part, a
/// desktop with 8 P-cores), and widens only hosts with 2 to 6 P-cores and
/// no second hardware thread: Panther Lake, Arrow Lake H, Meteor Lake U.
pub const WIDEN_UNDER: u32 = 8;

/// One core: its efficiency class (higher is faster) and its processors
/// (one bit each, group 0).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Core {
    pub class: u8,
    pub mask: u64,
}

/// One cache: its level, size in bytes and the processors under it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Cache {
    pub level: u8,
    pub size: u64,
    pub mask: u64,
}

/// The `n` bytes of `bytes` at `at`, little-endian.
fn word(bytes: &[u8], at: usize, n: usize) -> u64 {
    bytes[at..at + n]
        .iter()
        .rev()
        .fold(0u64, |v, &b| v << 8 | u64::from(b))
}

/// The entries of `relation` in a `GetLogicalProcessorInformationEx`
/// buffer, each with its bytes; `None` where an entry's size runs past the
/// buffer or is too small to be one.
fn entries(bytes: &[u8], relation: u32) -> Option<Vec<&[u8]>> {
    let mut found = Vec::new();
    let mut at = 0;
    while at + 8 <= bytes.len() {
        let size = word(bytes, at + 4, 4) as usize;
        if size < 8 || at + size > bytes.len() {
            return None;
        }
        if word(bytes, at, 4) as u32 == relation {
            found.push(&bytes[at..at + size]);
        }
        at += size;
    }
    Some(found)
}

/// The cores of a `RelationProcessorCore` buffer. `None` where the buffer is
/// malformed, holds no core, or a core is outside group 0 or in more than
/// one group (a thread's mask names the processors of one group only).
///
/// A core's entry: relationship and size, flags at 8, efficiency class at
/// 9, 20 reserved bytes, the group count at 30, the group's mask at 32 and
/// its number at 40 (48 bytes with one group).
pub fn cores(bytes: &[u8]) -> Option<Vec<Core>> {
    const ENTRY: usize = 48;
    let mut found = Vec::new();
    for entry in entries(bytes, RELATION_CORE)? {
        if entry.len() < ENTRY || word(entry, 30, 2) != 1 || word(entry, 40, 2) != 0 {
            return None;
        }
        found.push(Core {
            class: entry[9],
            mask: word(entry, 32, 8),
        });
    }
    (!found.is_empty()).then_some(found)
}

/// The caches of `level` in a `RelationCache` buffer, in group 0.
///
/// A cache's entry: its level at 8, its size at 12, its processors' mask at
/// 40 and their group at 48 (56 bytes).
pub fn caches(bytes: &[u8], level: u8) -> Vec<Cache> {
    const ENTRY: usize = 56;
    entries(bytes, RELATION_CACHE)
        .unwrap_or_default()
        .into_iter()
        .filter(|entry| entry.len() >= ENTRY && entry[8] == level && word(entry, 48, 2) == 0)
        .map(|entry| Cache {
            level,
            size: word(entry, 12, 4),
            mask: word(entry, 40, 8),
        })
        .collect()
}

/// A host's kinds of core, as masks of their processors.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Kinds {
    /// The cores of the highest efficiency class: the P-cores, or every
    /// core where they are all alike.
    pub fastest: u64,
    /// Cores of a lower class under an L3 the fastest cores are under too:
    /// the E-cores on the P-cores' ring.
    pub sharing: u64,
    /// Cores of a lower class under no such L3: LP E-cores on a low-power
    /// island (and, where the system names no L3 at all, every lower core:
    /// nothing is assumed about them).
    pub island: u64,
}

impl Kinds {
    pub fn of(cores: &[Core], l3: &[Cache]) -> Kinds {
        let Some(top) = cores.iter().map(|core| core.class).max() else {
            return Kinds::default();
        };
        let fastest = cores
            .iter()
            .filter(|core| core.class == top)
            .fold(0, |all, core| all | core.mask);
        let shared = under_l3_with(fastest, l3);
        let mut kinds = Kinds {
            fastest,
            ..Kinds::default()
        };
        for core in cores.iter().filter(|core| core.class != top) {
            if shared != 0 && core.mask & !shared == 0 {
                kinds.sharing |= core.mask;
            } else {
                kinds.island |= core.mask;
            }
        }
        kinds
    }

    /// How many of `cores` have their processors in `mask`.
    pub fn count(cores: &[Core], mask: u64) -> usize {
        cores
            .iter()
            .filter(|core| core.mask != 0 && core.mask & !mask == 0)
            .count()
    }
}

/// The processors under every L3 that is over any of `processors`.
fn under_l3_with(processors: u64, l3: &[Cache]) -> u64 {
    l3.iter()
        .filter(|cache| cache.mask & processors != 0)
        .fold(0, |all, cache| all | cache.mask)
}

/// The processors the title's threads are bound to, from the `picked` ones
/// (placement's choice: the fastest cores, under the largest L3): where
/// those are fewer than `under`, every whole core under an L3 that is over
/// them joins them; a core on an island under no such L3 never does. Where
/// the system names no L3, `picked` as it is.
///
/// On a Core Ultra X9 388H, 4 P-cores become the 12 P- and E-cores of the
/// ring; the 4 LP E-cores stay out.
pub fn widened(picked: u64, cores: &[Core], l3: &[Cache], under: u32) -> u64 {
    if picked == 0 || picked.count_ones() >= under {
        return picked;
    }
    let shared = under_l3_with(picked, l3);
    if shared == 0 {
        return picked;
    }
    cores
        .iter()
        .filter(|core| core.mask != 0 && core.mask & !shared == 0)
        .fold(picked, |all, core| all | core.mask)
}

/// The processors as text: "8-12", "0-7, 13".
pub fn listed(mask: u64) -> String {
    let mut out: Vec<String> = Vec::new();
    let mut n = 0;
    while n < 64 {
        if mask >> n & 1 == 0 {
            n += 1;
            continue;
        }
        let first = n;
        while n < 64 && mask >> n & 1 == 1 {
            n += 1;
        }
        out.push(if n - 1 == first {
            format!("{first}")
        } else {
            format!("{first}-{}", n - 1)
        });
    }
    out.join(", ")
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A `RelationProcessorCore` entry for one core of group 0.
    fn core_entry(class: u8, mask: u64) -> Vec<u8> {
        let mut e = vec![0u8; 48];
        e[0..4].copy_from_slice(&RELATION_CORE.to_le_bytes());
        e[4..8].copy_from_slice(&48u32.to_le_bytes());
        e[9] = class;
        e[30..32].copy_from_slice(&1u16.to_le_bytes());
        e[32..40].copy_from_slice(&mask.to_le_bytes());
        e
    }

    /// A `RelationCache` entry.
    fn cache_entry(level: u8, size: u32, mask: u64) -> Vec<u8> {
        let mut e = vec![0u8; 56];
        e[0..4].copy_from_slice(&RELATION_CACHE.to_le_bytes());
        e[4..8].copy_from_slice(&56u32.to_le_bytes());
        e[8] = level;
        e[12..16].copy_from_slice(&size.to_le_bytes());
        e[38..40].copy_from_slice(&1u16.to_le_bytes());
        e[40..48].copy_from_slice(&mask.to_le_bytes());
        e
    }

    const MB: u32 = 1 << 20;

    /// Core Ultra X9 388H as Windows numbers it: P-cores 0-3, E-cores 4-11
    /// (two clusters of four with a 4 MB L2 each), LP E-cores 12-15 (their
    /// own 4 MB L2, no L3). P class 1, E and LP E class 0.
    fn panther_lake() -> (Vec<u8>, Vec<u8>) {
        let mut cores = Vec::new();
        for p in 0..4 {
            cores.extend(core_entry(1, 1 << p));
        }
        for e in 4..12 {
            cores.extend(core_entry(0, 1 << e));
        }
        for lp in 12..16 {
            cores.extend(core_entry(0, 1 << lp));
        }
        let mut caches = Vec::new();
        for p in 0..4 {
            caches.extend(cache_entry(2, 3 * MB, 1 << p));
        }
        caches.extend(cache_entry(2, 4 * MB, 0x0f0));
        caches.extend(cache_entry(2, 4 * MB, 0xf00));
        caches.extend(cache_entry(2, 4 * MB, 0xf000));
        caches.extend(cache_entry(3, 18 * MB, 0x0fff));
        (cores, caches)
    }

    #[test]
    fn reads_cores_and_caches() {
        let (cores_bytes, cache_bytes) = panther_lake();
        let cores = cores(&cores_bytes).unwrap();
        assert_eq!(cores.len(), 16);
        assert_eq!(cores[0], Core { class: 1, mask: 1 });
        assert_eq!(
            cores[15],
            Core {
                class: 0,
                mask: 1 << 15
            }
        );
        let l3 = caches(&cache_bytes, 3);
        assert_eq!(
            l3,
            vec![Cache {
                level: 3,
                size: 18 << 20,
                mask: 0x0fff
            }]
        );
        assert_eq!(caches(&cache_bytes, 2).len(), 7);
    }

    #[test]
    fn panther_lake_kinds() {
        // Windows may give the LP E-cores the E-cores' class (P 1, E 0,
        // LP 0) or one of their own below it (P 2, E 1, LP 0): both read
        // the same.
        for three_classes in [false, true] {
            let (c, k) = panther_lake();
            let mut cores = cores(&c).unwrap();
            if three_classes {
                for core in &mut cores {
                    core.class = if core.mask >= 1 << 12 {
                        0
                    } else {
                        core.class + 1
                    };
                }
            }
            let l3 = caches(&k, 3);
            let kinds = Kinds::of(&cores, &l3);
            assert_eq!(
                kinds,
                Kinds {
                    fastest: 0x000f,
                    sharing: 0x0ff0,
                    island: 0xf000
                }
            );
            assert_eq!(Kinds::count(&cores, kinds.fastest), 4);
            assert_eq!(Kinds::count(&cores, kinds.sharing), 8);
            assert_eq!(Kinds::count(&cores, kinds.island), 4);
        }
    }

    #[test]
    fn panther_lake_widens_to_the_ring_not_the_island() {
        let (c, k) = panther_lake();
        let (cores, l3) = (cores(&c).unwrap(), caches(&k, 3));
        assert_eq!(widened(0x000f, &cores, &l3, WIDEN_UNDER), 0x0fff);
        // At or over the threshold nothing changes.
        assert_eq!(widened(0x000f, &cores, &l3, 4), 0x000f);
    }

    #[test]
    fn eight_p_cores_with_two_threads_each_stay_as_they_are() {
        // Raptor Lake i9: 8 P-cores with two processors each (0-15), 16
        // E-cores (16-31), one L3 over all.
        let mut cores = Vec::new();
        for p in 0..8 {
            cores.push(Core {
                class: 1,
                mask: 0b11 << (2 * p),
            });
        }
        for e in 16..32 {
            cores.push(Core {
                class: 0,
                mask: 1 << e,
            });
        }
        let l3 = [Cache {
            level: 3,
            size: 36 << 20,
            mask: 0xffff_ffff,
        }];
        assert_eq!(widened(0xffff, &cores, &l3, WIDEN_UNDER), 0xffff);
        let kinds = Kinds::of(&cores, &l3);
        assert_eq!(kinds.island, 0);
        assert_eq!(kinds.sharing, 0xffff_0000);
    }

    #[test]
    fn six_cores_twelve_threads_alike_stay_as_they_are() {
        let cores: Vec<Core> = (0..6)
            .map(|c| Core {
                class: 0,
                mask: 0b11 << (2 * c),
            })
            .collect();
        let l3 = [Cache {
            level: 3,
            size: 32 << 20,
            mask: 0xfff,
        }];
        assert_eq!(widened(0xfff, &cores, &l3, WIDEN_UNDER), 0xfff);
        assert_eq!(
            Kinds::of(&cores, &l3),
            Kinds {
                fastest: 0xfff,
                sharing: 0,
                island: 0
            }
        );
    }

    #[test]
    fn lunar_lake_e_cores_share_no_l3_and_stay_out() {
        // 4 P-cores under a 12 MB L3, 4 E-cores on the island.
        let cores: Vec<Core> = (0..8)
            .map(|c| Core {
                class: if c < 4 { 1 } else { 0 },
                mask: 1 << c,
            })
            .collect();
        let l3 = [Cache {
            level: 3,
            size: 12 << 20,
            mask: 0x0f,
        }];
        assert_eq!(widened(0x0f, &cores, &l3, WIDEN_UNDER), 0x0f);
        assert_eq!(Kinds::of(&cores, &l3).island, 0xf0);
    }

    #[test]
    fn arrow_lake_h_widens_over_its_e_cores() {
        // 6 P-cores (0-5), 8 E-cores (6-13) on the ring, 2 LP E-cores (14-15)
        // on the SoC tile.
        let cores: Vec<Core> = (0..16)
            .map(|c| Core {
                class: if c < 6 { 1 } else { 0 },
                mask: 1 << c,
            })
            .collect();
        let l3 = [Cache {
            level: 3,
            size: 24 << 20,
            mask: 0x3fff,
        }];
        assert_eq!(widened(0x3f, &cores, &l3, WIDEN_UNDER), 0x3fff);
    }

    #[test]
    fn no_l3_named_widens_nothing() {
        let (c, _) = panther_lake();
        let cores = cores(&c).unwrap();
        assert_eq!(widened(0x000f, &cores, &[], WIDEN_UNDER), 0x000f);
        assert_eq!(Kinds::of(&cores, &[]).island, 0xfff0);
    }

    #[test]
    fn malformed_buffers_are_refused() {
        let mut bytes = core_entry(1, 1);
        bytes[4] = 200; // size past the end
        assert_eq!(cores(&bytes), None);
        let mut two_groups = core_entry(1, 1);
        two_groups[30] = 2;
        assert_eq!(cores(&two_groups), None);
        let mut other_group = core_entry(1, 1);
        other_group[40] = 1;
        assert_eq!(cores(&other_group), None);
        assert_eq!(cores(&[]), None);
        assert!(caches(&[1, 2, 3], 3).is_empty());
    }

    #[test]
    fn lists_processors() {
        assert_eq!(listed(0x0fff), "0-11");
        assert_eq!(listed(0b1011), "0-1, 3");
        assert_eq!(listed(0), "");
    }
}
