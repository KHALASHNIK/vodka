//! The Intel Core Ultra fork's runtime fixes, in one place: how each switch picks its default on an
//! Intel host, and the list the tests hold every fix to. A fix that only lived where it was used
//! came undone twice on the Arc B390 (a default changed back with the code around it, a switch left
//! out of the warm manifest's runtime-only list cost a full pipeline rebuild). The tests below fail
//! when a fix in [`FIXES`] loses its Intel default or leaves that list.

/// PCI vendor ID of Intel.
pub(crate) const INTEL: u32 = 0x8086;

/// An on/off switch that is on by default on an Intel host: `1`, `on`, `true` and `0`, `off`,
/// `false` win over the default; anything else is the default.
pub(crate) fn intel_switch(value: Option<&str>, vendor: u32) -> bool {
    match value.map(str::trim) {
        Some("1" | "on" | "true") => true,
        Some("0" | "off" | "false") => false,
        _ => vendor == INTEL,
    }
}

/// A count with its own default on an Intel host: a number in `value` wins.
pub(crate) fn intel_count(value: Option<&str>, vendor: u32, intel: u64, other: u64) -> u64 {
    value
        .and_then(|v| v.trim().parse().ok())
        .unwrap_or(if vendor == INTEL { intel } else { other })
}

/// The fork's runtime switches for Intel hosts: the variable, and what it is for. Each is on (or
/// set) by default on Intel, and none changes a translation or a pipeline: all are runtime-only.
pub(crate) const FIXES: &[(&str, &str)] = &[
    (
        "LARP_TEXTURE_SYNC_AFTER",
        "texture barriers with SyncAfter NONE passed with SyncAfter ALL (debug layer error 1417, 548 a run)",
    ),
    ("LARP_KEEP_TEXTURE_HEAPS", "texture heaps that become empty are kept, never given back"),
    ("LARP_RETIRE_LAG", "retired host objects let go 32 submissions after they could be"),
    ("LARP_ALLOCATOR_GRACE", "command allocators reused only after a submission more has finished"),
    ("LARP_CLAMP_MESH", "opt-in bound on indirect mesh records (diagnostics)"),
    ("LARP_D3D12_DEBUG", "the D3D12 debug layer (diagnostics; changes no pipeline)"),
];

/// The fork's Intel switches that change the host's pipelines (a depth format, a blend): on by
/// default on an Intel host, like [`FIXES`], but not runtime-only. Switching one changes the
/// warm manifest's identity, so the next start rebuilds the pipelines it touches. Both come
/// from upstream larpcity/larp PR #3990.
pub(crate) const PIPELINE_FIXES: &[(&str, &str)] = &[
    (
        "LARP_INTEL_DEPTH16_AS_32",
        "16-bit depth textures, their views and pipelines made 32-bit float (D16 shadow-map page faults on Arc)",
    ),
    (
        "LARP_INTEL_NOOP_BLEND",
        "masked-off targets given a no-op blend (Intel's shader compiler crashes on discard with a zero write mask)",
    ),
];

/// Says once, when the host starts on an Intel GPU, each of [`FIXES`] and whether a variable set it
/// or its Intel default holds: a log then shows at a glance a fix that went missing.
pub(crate) fn say(vendor: u32) {
    if vendor != INTEL {
        return;
    }
    let list: Vec<String> = FIXES
        .iter()
        .chain(PIPELINE_FIXES)
        .map(|(var, _)| match std::env::var(var) {
            Ok(v) => format!("{var}={}", v.trim()),
            Err(_) => format!("{var}=default"),
        })
        .collect();
    tracing::info!(fixes = %list.join(" "), "Core Ultra fixes on this Intel host (crate::coreultra::FIXES)");
}

#[cfg(test)]
mod tests {
    use super::*;

    const NVIDIA: u32 = 0x10DE;
    const AMD: u32 = 0x1002;

    #[test]
    fn intel_switches_are_on_by_default_on_intel_only() {
        assert!(intel_switch(None, INTEL));
        assert!(intel_switch(Some(""), INTEL));
        assert!(intel_switch(Some("auto"), INTEL));
        assert!(!intel_switch(None, NVIDIA));
        assert!(!intel_switch(None, AMD));
    }

    #[test]
    fn a_set_switch_wins_over_the_intel_default() {
        assert!(!intel_switch(Some("0"), INTEL));
        assert!(!intel_switch(Some(" off "), INTEL));
        assert!(intel_switch(Some("1"), NVIDIA));
        assert!(intel_switch(Some("on"), AMD));
    }

    #[test]
    fn the_retire_lag_is_32_on_intel_and_none_elsewhere() {
        assert_eq!(intel_count(None, INTEL, 32, 0), 32);
        assert_eq!(intel_count(None, NVIDIA, 32, 0), 0);
        assert_eq!(intel_count(Some("8"), INTEL, 32, 0), 8);
        assert_eq!(intel_count(Some("x"), INTEL, 32, 0), 32);
    }

    #[test]
    fn every_fix_stays_runtime_only() {
        for (var, what) in FIXES {
            assert!(
                crate::pipeline::manifest::is_runtime_only(var),
                "{var} ({what}) must stay in the warm manifest's runtime-only list: \
                 otherwise switching it drops the list of warm pipelines and the next start rebuilds them all"
            );
        }
    }

    #[test]
    fn every_fix_is_named_once() {
        let all: Vec<_> = FIXES.iter().chain(PIPELINE_FIXES).collect();
        for (i, (var, _)) in all.iter().enumerate() {
            assert!(var.starts_with("LARP_"), "{var}");
            assert!(all[i + 1..].iter().all(|(other, _)| other != var), "{var} is listed twice");
        }
    }

    #[test]
    fn every_pipeline_fix_changes_the_manifest() {
        for (var, what) in PIPELINE_FIXES {
            assert!(
                !crate::pipeline::manifest::is_runtime_only(var),
                "{var} ({what}) changes the host's pipelines: it must not be runtime-only, or a \
                 switched value would reuse pipelines made with the other"
            );
        }
    }
}
