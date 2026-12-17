//! A mesh pipeline is never left bound behind its own draws on an Intel card under Windows
//! (Core Ultra fork, from larpcity/larp #6591, after MaxiMaster3557's cnf-larp-arc-b580
//! `dbcc799f`, `ed0a635e`). The Arc B580 hung (`DXGI_ERROR_DEVICE_HUNG`, a page fault in the
//! driver's `0x8000...` address range) whenever a mesh pipeline stayed bound on a list while
//! copies, clears, dispatches, barriers or the list's close were recorded after it
//! (larpcity/larp #2246).
//!
//! So a list that has a mesh pipeline bound gets a plain vertex pipeline (the rest pipeline)
//! before other work is recorded into it (`HostList::leave_mesh`). A run of mesh draws with
//! nothing else recorded between them keeps its one bind.
//!
//! `LARP_MESH_REST`: `off`/`0` (never), `bind`/`1`/`on` (bind the rest pipeline), `draw`/`2`
//! (bind it and draw one clipped point, for drivers that only take in a pipeline at a draw).
//! Default: `draw` on an Intel adapter under Windows (the Arc B390 included: by vendor, not by
//! Battlemage device IDs; `bind` alone did not stop the B390's faults, see [`entry_on`]), `off`
//! on every other host, where a list never notes a mesh bind and
//! nothing here is recorded. Runtime-only: it changes no translation and no pipeline of the
//! title's.

use std::sync::OnceLock;
use std::sync::atomic::{AtomicU64, Ordering};

use windows::Win32::Graphics::Direct3D::Fxc::D3DCompile;
use windows::Win32::Graphics::Direct3D::{D3D_PRIMITIVE_TOPOLOGY_POINTLIST, ID3DBlob};
use windows::Win32::Graphics::Direct3D12::*;
use windows::Win32::Graphics::Dxgi::Common::DXGI_SAMPLE_DESC;
use windows::core::s;

/// Rest pipelines bound since the start (for the log line at exit and tests of the counts).
static RESTS: AtomicU64 = AtomicU64::new(0);

/// What [`record`] does.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub(crate) enum Mode {
    Off,
    Bind,
    Draw,
}

/// [`Mode`] of a value of `LARP_MESH_REST` on a host (`intel_windows`: an Intel adapter, not
/// under Wine).
pub(crate) fn mode_for(value: Option<&str>, intel_windows: bool) -> Mode {
    match value.map(|v| v.trim().to_ascii_lowercase()).as_deref() {
        Some("off" | "0" | "false") => Mode::Off,
        Some("bind" | "1" | "on" | "true") => Mode::Bind,
        Some("draw" | "2") => Mode::Draw,
        _ if intel_windows => Mode::Draw,
        _ => Mode::Off,
    }
}

/// [`Mode`], from `LARP_MESH_REST` or the host GPU's vendor. Asked first when a list binds a
/// mesh pipeline, so after the host device is made.
pub(crate) fn mode() -> Mode {
    static MODE: OnceLock<Mode> = OnceLock::new();
    *MODE.get_or_init(|| {
        let intel_windows =
            crate::rt::host_vendor() == crate::coreultra::INTEL && !crate::host::on_wine();
        let mode = mode_for(
            std::env::var("LARP_MESH_REST").ok().as_deref(),
            intel_windows,
        );
        if mode != Mode::Off {
            tracing::info!(
                ?mode,
                "mesh pipelines are unbound before other work (LARP_MESH_REST)"
            );
        }
        mode
    })
}

/// `LARP_MESH_ENTRY` (on by default on an Intel adapter under Windows, `0`/`off` turns it off;
/// on for `1` anywhere; runtime-only): before a list goes on to mesh draws
/// from other work (the culling dispatches that write their indirect records, a copy, a
/// barrier, the list's start), the rest pipeline draws its one clipped point, so the driver
/// leaves compute or a vertex pipeline at a draw of its own and not at the first mesh draw.
/// The rest above covers leaving a mesh pipeline; this covers going into one. On an Arc B390
/// (driver 32.0.101.9261) every list that faulted in the driver's `0x8000...` range ran
/// culling dispatches and then mesh draws (DRED, 2026-12-15, 2026-12-16, 2026-12-17), 15 s to
/// 12 min into play. With this and `LARP_MESH_REST=draw` it ran 15 minutes without a fault
/// (2026-12-17), at a cost in GPU time.
pub(crate) fn entry_on() -> bool {
    static ON: OnceLock<bool> = OnceLock::new();
    *ON.get_or_init(|| {
        let intel_windows =
            crate::rt::host_vendor() == crate::coreultra::INTEL && !crate::host::on_wine();
        let on = entry_on_for(std::env::var("LARP_MESH_ENTRY").ok().as_deref(), intel_windows);
        if on {
            tracing::info!("mesh draws are entered by a draw of the rest pipeline (LARP_MESH_ENTRY)");
        }
        on
    })
}

/// `LARP_MESH_ENTRY=dispatch`: the entry draw only where the list's work since its last mesh
/// draw ended with a compute dispatch (`HostList::compute_bound`), the cull-then-draw order of
/// every list that faulted, and not after copies, clears or barriers alone. Fewer entry draws,
/// so less GPU time lost to them, if the dispatches are what the driver needs leaving.
pub(crate) fn entry_after_dispatch_only() -> bool {
    static ON: OnceLock<bool> = OnceLock::new();
    *ON.get_or_init(|| {
        let only = entry_dispatch_for(std::env::var("LARP_MESH_ENTRY").ok().as_deref());
        if only {
            tracing::info!("mesh entry draws only after a compute dispatch (LARP_MESH_ENTRY=dispatch)");
        }
        only
    })
}

/// [`entry_after_dispatch_only`] for a value of `LARP_MESH_ENTRY`: `dispatch`, and `barrier`
/// (which also enters only after a compute pipeline).
fn entry_dispatch_for(value: Option<&str>) -> bool {
    matches!(value.map(|v| v.trim().to_ascii_lowercase()).as_deref(), Some("dispatch" | "barrier"))
}

/// `LARP_MESH_ENTRY=barrier` (a test): where the list goes from a compute pipeline to mesh
/// draws, a global barrier of everything before against everything after is recorded instead
/// of the entry draw. The B390 faulted with the entry and rest draws on as well (2026-12-17,
/// two runs, 30 to 50 s in; one earlier run of 19 minutes had a GPU three to twenty times
/// slower than usual): a fault that a full barrier there stops is a missing order between the
/// culling dispatches and the draws that read what they wrote.
pub(crate) fn entry_barrier() -> bool {
    static ON: OnceLock<bool> = OnceLock::new();
    *ON.get_or_init(|| {
        let on = matches!(
            std::env::var("LARP_MESH_ENTRY").ok().map(|v| v.trim().to_ascii_lowercase()).as_deref(),
            Some("barrier")
        );
        if on {
            tracing::info!("mesh draws after a compute pipeline are entered by a full global barrier (LARP_MESH_ENTRY=barrier)");
        }
        on
    })
}

/// Records [`entry_barrier`]'s global barrier into `list7`.
pub(crate) fn record_entry_barrier(list7: &ID3D12GraphicsCommandList7) {
    let all = D3D12_GLOBAL_BARRIER {
        SyncBefore: D3D12_BARRIER_SYNC_ALL,
        SyncAfter: D3D12_BARRIER_SYNC_ALL,
        AccessBefore: D3D12_BARRIER_ACCESS_COMMON,
        AccessAfter: D3D12_BARRIER_ACCESS_COMMON,
    };
    let group = D3D12_BARRIER_GROUP {
        Type: D3D12_BARRIER_TYPE_GLOBAL,
        NumBarriers: 1,
        Anonymous: D3D12_BARRIER_GROUP_0 { pGlobalBarriers: &all },
    };
    // SAFETY: an open list; the barrier outlives the call.
    unsafe { list7.Barrier(&[group]) };
    RESTS.fetch_add(1, Ordering::Relaxed);
}

/// [`entry_on`] for a value of `LARP_MESH_ENTRY` on a host (`intel_windows`: an Intel adapter,
/// not under Wine): on for `1`, `on` or `draw`, off for `0`, `off` or `false`, else the host's
/// default.
fn entry_on_for(value: Option<&str>, intel_windows: bool) -> bool {
    match value.map(|v| v.trim().to_ascii_lowercase()).as_deref() {
        Some("1" | "on" | "draw" | "true" | "dispatch" | "barrier") => true,
        Some("0" | "off" | "false") => false,
        _ => intel_windows,
    }
}

/// Records the rest pipeline and its clipped point into `list` ahead of a mesh pipeline
/// ([`entry_on`]). The list's graphics root signature, pipeline and topology change: the
/// caller sets them again (`State::rested` in `draw.rs`). False if nothing was recorded.
pub(crate) fn record_entry(list: &ID3D12GraphicsCommandList) -> bool {
    let Some(rest) = rest() else { return false };
    // SAFETY: an open list and live objects.
    unsafe {
        list.SetGraphicsRootSignature(&rest.root);
        list.SetPipelineState(&rest.pso);
        list.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_POINTLIST);
        list.DrawInstanced(1, 1, 0, 0);
    }
    RESTS.fetch_add(1, Ordering::Relaxed);
    true
}

/// A vertex shader alone, with an empty root signature; its one point is outside the clip
/// volume.
const SOURCE: &str = r#"
[RootSignature("")]
float4 vs(uint id : SV_VertexID) : SV_Position { return float4(2, 2, 2, 1); }
"#;

/// The rest pipeline and its root signature.
pub(crate) struct Rest {
    pub(crate) root: ID3D12RootSignature,
    pub(crate) pso: ID3D12PipelineState,
}
// SAFETY: D3D12 objects are free-threaded.
unsafe impl Send for Rest {}
// SAFETY: as above.
unsafe impl Sync for Rest {}

/// The rest pipeline, made on first use; `None` if it cannot be made (mesh pipelines then
/// stay bound, as without this).
pub(crate) fn rest() -> Option<&'static Rest> {
    static REST: OnceLock<Option<Rest>> = OnceLock::new();
    REST.get_or_init(|| {
        let made = crate::host::host().ok_or_else(windows::core::Error::empty).and_then(|h| make(&h.device));
        match made {
            Ok(rest) => Some(rest),
            Err(e) => {
                tracing::warn!(error = %e, "no rest pipeline: mesh pipelines stay bound (LARP_MESH_REST)");
                None
            }
        }
    })
    .as_ref()
}

fn make(device: &ID3D12Device) -> windows::core::Result<Rest> {
    let mut code: Option<ID3DBlob> = None;
    // SAFETY: the source and names live through the calls; the blob's bytes live while it does.
    unsafe {
        D3DCompile(
            SOURCE.as_ptr().cast(),
            SOURCE.len(),
            s!("mesh_rest"),
            None,
            None,
            s!("vs"),
            s!("vs_5_1"),
            0,
            0,
            &mut code,
            None,
        )?;
        let vs = code.ok_or_else(windows::core::Error::empty)?;
        let bytes =
            std::slice::from_raw_parts(vs.GetBufferPointer().cast::<u8>(), vs.GetBufferSize());
        let root: ID3D12RootSignature = device.CreateRootSignature(0, bytes)?;
        let desc = D3D12_GRAPHICS_PIPELINE_STATE_DESC {
            pRootSignature: std::mem::transmute_copy(&root),
            VS: D3D12_SHADER_BYTECODE {
                pShaderBytecode: vs.GetBufferPointer(),
                BytecodeLength: vs.GetBufferSize(),
            },
            SampleMask: u32::MAX,
            RasterizerState: D3D12_RASTERIZER_DESC {
                FillMode: D3D12_FILL_MODE_SOLID,
                CullMode: D3D12_CULL_MODE_NONE,
                DepthClipEnable: true.into(),
                ..Default::default()
            },
            PrimitiveTopologyType: D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT,
            NumRenderTargets: 0,
            SampleDesc: DXGI_SAMPLE_DESC {
                Count: 1,
                Quality: 0,
            },
            ..Default::default()
        };
        let pso = device.CreateGraphicsPipelineState(&desc)?;
        Ok(Rest { root, pso })
    }
}

/// Records the rest pipeline into `list` (and with [`Mode::Draw`] its clipped point). The
/// list's pipeline changes, and with a draw its graphics root signature and topology: the
/// caller sets them again (`State::rested` in `draw.rs`). False if nothing was recorded.
pub(crate) fn record(list: &ID3D12GraphicsCommandList) -> bool {
    let mode = mode();
    if mode == Mode::Off {
        return false;
    }
    let Some(rest) = rest() else { return false };
    // SAFETY: an open list and live objects.
    unsafe {
        // `Bind` only takes the mesh pipeline off: the pipeline alone does that, and the root
        // signature 35-58 times a frame cost an A580 its bind time (Arc VI `0801749`).
        if mode == Mode::Draw {
            list.SetGraphicsRootSignature(&rest.root);
        }
        list.SetPipelineState(&rest.pso);
        if mode == Mode::Draw {
            list.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_POINTLIST);
            list.DrawInstanced(1, 1, 0, 0);
        }
    }
    RESTS.fetch_add(1, Ordering::Relaxed);
    true
}

#[cfg(test)]
mod tests {
    use super::{Mode, entry_dispatch_for, entry_on_for, mode_for};

    /// The entry draw is on by default on an Intel adapter under Windows only; a value wins on
    /// any host.
    #[test]
    fn the_entry_draw_is_on_by_default_on_intel_under_windows_only() {
        assert!(entry_on_for(None, true));
        assert!(entry_on_for(Some("auto"), true));
        assert!(!entry_on_for(None, false));
        for intel in [false, true] {
            for off in ["0", "off", "FALSE"] {
                assert!(!entry_on_for(Some(off), intel), "{off}");
            }
            for on in ["1", " on ", "DRAW", "true", "dispatch"] {
                assert!(entry_on_for(Some(on), intel), "{on}");
            }
        }
    }

    /// Only `dispatch` limits the entry draw to lists coming from a compute dispatch.
    #[test]
    fn the_entry_draw_follows_dispatches_only_when_asked() {
        assert!(entry_dispatch_for(Some(" Dispatch ")));
        for other in [None, Some("1"), Some("draw"), Some("0")] {
            assert!(!entry_dispatch_for(other), "{other:?}");
        }
    }

    /// On by default on an Intel adapter under Windows only; a value wins on any host.
    #[test]
    fn the_rest_is_bound_by_default_on_intel_under_windows_only() {
        assert_eq!(mode_for(None, true), Mode::Draw);
        assert_eq!(mode_for(Some("auto"), true), Mode::Draw);
        assert_eq!(mode_for(None, false), Mode::Off);
        for (value, mode) in [
            ("0", Mode::Off),
            ("off", Mode::Off),
            ("1", Mode::Bind),
            (" ON ", Mode::Bind),
            ("draw", Mode::Draw),
            ("2", Mode::Draw),
        ] {
            for intel in [false, true] {
                assert_eq!(
                    mode_for(Some(value), intel),
                    mode,
                    "{value:?} intel={intel}"
                );
            }
        }
    }
}
