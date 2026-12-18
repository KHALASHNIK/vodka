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

/// An on/off switch that is on by default only on an Intel GPU that shares the PC's memory (UMA: the
/// Arc B390 of a Core Ultra X9): `1`, `on`, `true` and `0`, `off`, `false` win over the default.
pub(crate) fn uma_switch(value: Option<&str>, vendor: u32, uma: bool) -> bool {
    match value.map(str::trim) {
        Some("1" | "on" | "true") => true,
        Some("0" | "off" | "false") => false,
        _ => vendor == INTEL && uma,
    }
}

/// Whether the host is an Intel GPU that shares the PC's memory (`Host::integrated`). False until
/// the host is made: callers that cache an answer ask only once a host exists.
pub(crate) fn intel_uma() -> bool {
    crate::rt::host_vendor() == INTEL && crate::host::host().is_some_and(|h| h.integrated())
}

/// [`uma_switch`] for the variable `var` on this host. Read where it is used, once.
pub(crate) fn uma_on(var: &str) -> bool {
    uma_switch(std::env::var(var).ok().as_deref(), crate::rt::host_vendor(), intel_uma())
}

/// The fork's speed and memory switches for an Intel GPU that shares the PC's memory (branch
/// `core-ultra-0.7.1-uma-tuning`). Each is runtime-only: switching one makes no shader or pipeline
/// again. The third field says whether it is on by default on such a host; none is on elsewhere.
pub(crate) const UMA_TUNING: &[(&str, &str, bool)] = &[
    (
        "LARP_UMA_MAPPED",
        "LARP_HEAP_DIRECT and LARP_OBJECT_DIRECT write in place even without GPU upload heaps: their buffers \
         go in the PC's memory the GPU reads directly (custom heap, pool L0, write-combined); nothing \
         changes unless one of those two is on",
        true,
    ),
    (
        "LARP_UMA_BUFFER_HEAPS",
        "the layer's buffer heaps are 64 MB, not 128 MB, as on cards under 10 GB: each kind keeps one \
         empty spare, and on a shared-memory GPU that spare is the PC's memory",
        true,
    ),
    (
        "LARP_UMA_TEXTURE_BLOCKS",
        "the texture pools' blocks are 64 MB at most, not 128 MB: with LARP_KEEP_TEXTURE_HEAPS every \
         pool keeps its emptied blocks for the run, so a smaller block strands less of the PC's memory",
        true,
    ),
];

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
    ("LARP_MESH_SPLIT", "a command list goes on in a new one after 24 mesh draws, before the 33rd where the driver page-faulted"),
    ("LARP_CLAMP_MESH", "opt-in bound on indirect mesh records (diagnostics)"),
    (
        "LARP_MESH_REST",
        "a plain vertex pipeline bound in place of a mesh pipeline before other work (DEVICE_HUNG on Arc, larp #6591; `draw` also draws a clipped point)",
    ),
    (
        "LARP_EXPOSURE_WAIT",
        "waits ahead of the exposure histograms' dispatches (white frames from a scene cut on, larp #6591)",
    ),
    ("LARP_D3D12_DEBUG", "the D3D12 debug layer (diagnostics; changes no pipeline)"),
    (
        "LARP_MESH_ENTRY",
        "opt-in: the rest pipeline draws a clipped point before a list goes on to mesh draws (shadow-pass faults on the B390)",
    ),
    (
        "LARP_SKIP_SHADOW_CASTERS",
        "opt-in diagnostic: depth-only draws (shadow casters) do not run",
    ),
    (
        "LARP_SKIP_PROGRAMS",
        "skinned shadow programs skipped (GPU page faults in the driver's memory on the B390), and the ray-traced programs that hang it (`*_WithFar`, `CS_RTDistantShadowTrace*`); `0` skips none",
    ),
    (
        "LARP_DROP_UNBUILT_RT",
        "0 on Intel: ray-traced shadow programs run against the empty top level, so lamps light rooms with ray tracing off (dropped, they left every lamp shadowed)",
    ),
    (
        "LARP_GRADE",
        "the scene's dark tones lifted and its whites rolled off at the present, for the bounce light the skipped global illumination would add (`off` copies it as before; `S,H` sets the strengths; F10 shadow_lift and highlight_rolloff)",
    ),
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

/// The fork's Intel switches that change translations (from upstream larpcity/larp PR #6591):
/// on by default on an Intel host under Windows, the Arc B390 included (the translator is told by
/// vendor, `larp_shader::emit::set_host_intel`, never by Battlemage device IDs), and part of the
/// translation cache's key, so switching one retranslates what it touches.
pub(crate) const TRANSLATOR_FIXES: &[(&str, &str)] = &[
    (
        "LARP_LDS_WAVE_FENCE",
        "a group-memory fence before each LDS access of an unsplit compute wave (Intel may reorder a wave's \
         lockstep LDS writes and reads across its SIMD16 halves)",
    ),
    (
        "LARP_COMMITTED_GUARD",
        "a ray query's committed-hit getters read only where a triangle was hit (DEVICE_HUNG on Xe2 in ray-query passes)",
    ),
    (
        "LARP_NO_LIVE_QUADS",
        "killed pixels leave at the kill (Intel's compiler crashed making mesh and pixel pipelines otherwise); `0` off",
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
        .chain(TRANSLATOR_FIXES)
        .copied()
        .chain(UMA_TUNING.iter().map(|&(var, what, _)| (var, what)))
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
    fn uma_switches_are_on_by_default_on_an_intel_integrated_gpu_only() {
        assert!(uma_switch(None, INTEL, true));
        assert!(uma_switch(Some("auto"), INTEL, true));
        assert!(!uma_switch(None, INTEL, false), "an Intel discrete card (Arc B580) keeps upstream's behaviour");
        assert!(!uma_switch(None, AMD, true), "an AMD APU keeps upstream's behaviour");
        assert!(!uma_switch(None, NVIDIA, false));
        assert!(!uma_switch(Some("0"), INTEL, true));
        assert!(uma_switch(Some(" on "), NVIDIA, false));
    }

    #[test]
    fn every_uma_switch_stays_runtime_only() {
        for (var, what, _) in UMA_TUNING {
            assert!(
                crate::pipeline::manifest::is_runtime_only(var),
                "{var} ({what}) must stay in the warm manifest's runtime-only list: it changes no pipeline"
            );
        }
    }

    #[test]
    fn every_fix_is_named_once() {
        let all: Vec<_> = FIXES
            .iter()
            .chain(PIPELINE_FIXES)
            .chain(TRANSLATOR_FIXES)
            .copied()
            .chain(UMA_TUNING.iter().map(|&(var, what, _)| (var, what)))
            .collect();
        for (i, (var, _)) in all.iter().enumerate() {
            assert!(var.starts_with("LARP_"), "{var}");
            assert!(all[i + 1..].iter().all(|(other, _)| other != var), "{var} is listed twice");
        }
    }

    /// Each translator fix is one the translator reads: an Intel form of
    /// `larp_shader::emit::INTEL_FORM_SWITCHES` or a translator switch (`larp_shader::SWITCHES`),
    /// so the translation cache's key follows it.
    #[test]
    fn every_translator_fix_is_keyed_by_the_translation_cache() {
        let forms: Vec<&str> = larp_shader::emit::INTEL_FORM_SWITCHES.iter().map(|(_, name)| *name).collect();
        for (var, what) in TRANSLATOR_FIXES {
            assert!(
                forms.contains(var) || larp_shader::SWITCHES.contains(var),
                "{var} ({what}) must be an Intel form or a translator switch, or the cache serves stale translations"
            );
        }
        // and every Intel form is listed here, so `say` logs it
        for name in forms {
            assert!(TRANSLATOR_FIXES.iter().any(|(var, _)| *var == name), "{name} is not in TRANSLATOR_FIXES");
        }
    }

    #[test]
    fn every_pipeline_fix_changes_the_manifest() {
        for (var, what) in PIPELINE_FIXES.iter().chain(TRANSLATOR_FIXES) {
            assert!(
                !crate::pipeline::manifest::is_runtime_only(var),
                "{var} ({what}) changes the host's pipelines: it must not be runtime-only, or a \
                 switched value would reuse pipelines made with the other"
            );
        }
    }
}
