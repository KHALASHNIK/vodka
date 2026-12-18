//! The display planes of a present, drawn into the window's back buffer.
//!
//! The title hands the display one or two planes with each present
//! (`frame_end`): its back buffer, and, where its video settings ask for a
//! user interface of its own size (its Series S preset does), a second
//! back buffer that its HUD phase draws the whole interface into: start
//! screen, menus, map, HUD (`pass_rphase_hud_postfx_q`; with one plane it
//! draws the interface into a target of its own and lays that over its
//! back buffer itself). Each plane covers the whole screen (the placement
//! it passes is the constant 0, 0, 1, 1) whatever its size, and the
//! console's display lays them over each other.
//!
//! The window's back buffer has the first plane's resolution. Later planes
//! are sampled over the full buffer and blended in the order the title
//! gives them, so a 4K interface scales to a 1080p scene. The interface is
//! premultiplied by its alpha when drawn into its cleared target, so the
//! composition uses blend factors one and one minus source alpha.
//!
//! Not read in the title: the blend its own one-plane path uses for the
//! same picture, and the order under an HDR output mode, where `frame_end`
//! gives the interface first (the layer reports no such mode).

use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::{Mutex, OnceLock};

use windows::Win32::Foundation::RECT;
use windows::Win32::Graphics::Direct3D12::*;
use windows::Win32::Graphics::Dxgi::Common::*;

const SOURCE: &str = r#"
Texture2D<float4> plane : register(t0);
SamplerState stretch : register(s0);
cbuffer Params : register(b0) {
    float paper_white_nits;
    uint flags;
    // flags & 4: the grade ([`Grade`]): the toe's height and width, the highlights' knee and
    // their shoulder.
    float toe;
    float toe_width;
    float roll_knee;
    float roll_c;
};
struct Corner {
    float4 at : SV_Position;
    float2 uv : TEXCOORD0;
};
Corner corner(uint i : SV_VertexID) {
    Corner c;
    c.uv = float2(float(i & 1), float(i >> 1)) * 2.0;
    c.at = float4(c.uv.x * 2.0 - 1.0, 1.0 - c.uv.y * 2.0, 0.0, 1.0);
    return c;
}
float3 linear_to_pq(float3 nits) {
    float3 y = saturate(nits / 10000.0);
    float3 p = pow(y, 0.1593017578125);
    return pow((0.8359375 + 18.8515625 * p) / (1.0 + 18.6875 * p), 78.84375);
}
// The grade's tone curve on a display-encoded luma `y` in [0, 1] ([`Grade::curve`] is the
// same on the CPU): a toe lifts the dark end (black stays black), and above roll_knee a
// shoulder brings white down to roll_knee + (1 - roll_knee) / (1 + roll_c (1 - roll_knee)).
float graded(float y) {
    float d = 1.0 - y;
    y = y + toe * (1.0 - exp(-y / toe_width)) * d * d * d;
    if (y > roll_knee) {
        float over = y - roll_knee;
        y = roll_knee + over / (1.0 + roll_c * over);
    }
    return y;
}
float4 texel(Corner c) : SV_Target {
    float4 col = plane.Sample(stretch, c.uv);
    // flags & 4: the scene plane graded in place of copied (SDR only): its luma through
    // graded(), the colour scaled with it so hues stay.
    if ((flags & 4u) != 0u) {
        float3 rgb = saturate(col.rgb);
        float y = dot(rgb, float3(0.2126, 0.7152, 0.0722));
        if (y > 1e-5) {
            rgb = saturate(rgb * (graded(y) / y));
        }
        col.rgb = rgb;
    }
    // flags & 2: SDR UI plane over HDR10 PQ back buffer (un-premultiply before sRGB->PQ, then re-premultiply)
    if ((flags & 2u) != 0u) {
        float alpha = saturate(col.a);
        float3 straight = col.rgb / max(alpha, 1e-4);
        float3 lin709 = pow(saturate(straight), 2.2);
        float3 lin2020 = float3(
            0.6274039 * lin709.r + 0.3292830 * lin709.g + 0.0433131 * lin709.b,
            0.0690973 * lin709.r + 0.9195404 * lin709.g + 0.0113623 * lin709.b,
            0.0163914 * lin709.r + 0.0880133 * lin709.g + 0.8955953 * lin709.b
        );
        col.rgb = linear_to_pq(lin2020 * paper_white_nits) * alpha;
        col.a = alpha;
    }
    return col;
}
"#;

/// Views of planes, in a heap of ours used as a ring: a view lasts until
/// its list has run, and a present records one for each plane it draws.
const VIEWS: u32 = 64;

/// What the planes are drawn with: the heap of their views, the root
/// signature, and a pipeline for each back buffer format, blending or not
/// (`None`: the host refused).
struct Pass {
    views: ID3D12DescriptorHeap,
    cpu: usize,
    gpu: u64,
    step: u32,
    next: AtomicU32,
    root: ID3D12RootSignature,
    made: Mutex<Vec<(i32, bool, Option<ID3D12PipelineState>)>>,
}

// SAFETY: D3D12 objects are free-threaded.
unsafe impl Send for Pass {}
// SAFETY: as above.
unsafe impl Sync for Pass {}

fn pass(device: &ID3D12Device) -> Option<&'static Pass> {
    static PASS: OnceLock<Option<Pass>> = OnceLock::new();
    PASS.get_or_init(|| match Pass::new(device) {
        Ok(pass) => Some(pass),
        Err(e) => {
            tracing::warn!(error = %e, "present planes: nothing to draw them with, only the first is shown, if it has the window's size");
            None
        }
    })
    .as_ref()
}

impl Pass {
    fn new(device: &ID3D12Device) -> windows::core::Result<Pass> {
        let kind = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        let range = D3D12_DESCRIPTOR_RANGE {
            RangeType: D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
            NumDescriptors: 1,
            BaseShaderRegister: 0,
            RegisterSpace: 0,
            OffsetInDescriptorsFromTableStart: D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND,
        };
        let params = [
            D3D12_ROOT_PARAMETER {
                ParameterType: D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
                Anonymous: D3D12_ROOT_PARAMETER_0 {
                    DescriptorTable: D3D12_ROOT_DESCRIPTOR_TABLE { NumDescriptorRanges: 1, pDescriptorRanges: &range },
                },
                ShaderVisibility: D3D12_SHADER_VISIBILITY_PIXEL,
            },
            D3D12_ROOT_PARAMETER {
                ParameterType: D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
                Anonymous: D3D12_ROOT_PARAMETER_0 {
                    Constants: D3D12_ROOT_CONSTANTS {
                        ShaderRegister: 0,
                        RegisterSpace: 0,
                        Num32BitValues: 6,
                    },
                },
                ShaderVisibility: D3D12_SHADER_VISIBILITY_PIXEL,
            },
        ];
        let sampler = D3D12_STATIC_SAMPLER_DESC {
            Filter: D3D12_FILTER_MIN_MAG_MIP_LINEAR,
            AddressU: D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
            AddressV: D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
            AddressW: D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
            ComparisonFunc: D3D12_COMPARISON_FUNC_NEVER,
            MaxLOD: f32::MAX,
            ShaderRegister: 0,
            RegisterSpace: 0,
            ShaderVisibility: D3D12_SHADER_VISIBILITY_PIXEL,
            ..Default::default()
        };
        let desc = D3D12_ROOT_SIGNATURE_DESC {
            NumParameters: params.len() as u32,
            pParameters: params.as_ptr(),
            NumStaticSamplers: 1,
            pStaticSamplers: &sampler,
            Flags: D3D12_ROOT_SIGNATURE_FLAG_NONE,
        };
        // SAFETY: the description points at the live parameter, range and
        // sampler; the blob's bytes are used before it is dropped; plain
        // heap creation and queries.
        unsafe {
            let mut blob: Option<windows::Win32::Graphics::Direct3D::ID3DBlob> = None;
            D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &mut blob, None)?;
            let blob = blob.ok_or_else(windows::core::Error::empty)?;
            let bytes = std::slice::from_raw_parts(blob.GetBufferPointer().cast::<u8>(), blob.GetBufferSize());
            let root: ID3D12RootSignature = device.CreateRootSignature(0, bytes)?;
            let views: ID3D12DescriptorHeap = device.CreateDescriptorHeap(&D3D12_DESCRIPTOR_HEAP_DESC {
                Type: kind,
                NumDescriptors: VIEWS,
                Flags: D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
                NodeMask: 0,
            })?;
            Ok(Pass {
                cpu: views.GetCPUDescriptorHandleForHeapStart().ptr,
                gpu: views.GetGPUDescriptorHandleForHeapStart().ptr,
                step: device.GetDescriptorHandleIncrementSize(kind),
                views,
                next: AtomicU32::new(0),
                root,
                made: Mutex::default(),
            })
        }
    }

    /// The pipeline that draws into a target of `format`, blending over it
    /// (`blend`) or not.
    fn pipeline(&self, device: &ID3D12Device, format: DXGI_FORMAT, blend: bool) -> Option<ID3D12PipelineState> {
        let mut made = self.made.lock().unwrap_or_else(|e| e.into_inner());
        if let Some((_, _, pipeline)) = made.iter().find(|m| (m.0, m.1) == (format.0, blend)) {
            return pipeline.clone();
        }
        let pipeline = match self.make(device, format, blend) {
            Ok(pipeline) => Some(pipeline),
            Err(e) => {
                tracing::warn!(error = %e, format = format.0, blend, "present planes: no pipeline to draw one, it is not shown");
                None
            }
        };
        made.push((format.0, blend, pipeline.clone()));
        pipeline
    }

    fn make(&self, device: &ID3D12Device, format: DXGI_FORMAT, blend: bool) -> windows::core::Result<ID3D12PipelineState> {
        use windows::core::s;
        let vs = crate::host::compile(SOURCE, s!("corner"), s!("vs_5_1"))?;
        let ps = crate::host::compile(SOURCE, s!("texel"), s!("ps_5_1"))?;
        let code = |bytes: &[u8]| D3D12_SHADER_BYTECODE { pShaderBytecode: bytes.as_ptr().cast(), BytecodeLength: bytes.len() };
        let mut blending = D3D12_BLEND_DESC::default();
        blending.RenderTarget[0] = D3D12_RENDER_TARGET_BLEND_DESC {
            BlendEnable: blend.into(),
            SrcBlend: D3D12_BLEND_ONE,
            DestBlend: D3D12_BLEND_INV_SRC_ALPHA,
            BlendOp: D3D12_BLEND_OP_ADD,
            SrcBlendAlpha: D3D12_BLEND_ONE,
            DestBlendAlpha: D3D12_BLEND_INV_SRC_ALPHA,
            BlendOpAlpha: D3D12_BLEND_OP_ADD,
            LogicOp: D3D12_LOGIC_OP_NOOP,
            RenderTargetWriteMask: D3D12_COLOR_WRITE_ENABLE_ALL.0 as u8,
            ..Default::default()
        };
        let mut targets = [DXGI_FORMAT_UNKNOWN; 8];
        targets[0] = format;
        // SAFETY: the description points at live data through the call.
        unsafe {
            let desc = D3D12_GRAPHICS_PIPELINE_STATE_DESC {
                pRootSignature: std::mem::transmute_copy(&self.root),
                VS: code(&vs[..]),
                PS: code(&ps[..]),
                BlendState: blending,
                SampleMask: u32::MAX,
                RasterizerState: D3D12_RASTERIZER_DESC {
                    FillMode: D3D12_FILL_MODE_SOLID,
                    CullMode: D3D12_CULL_MODE_NONE,
                    DepthClipEnable: true.into(),
                    ..Default::default()
                },
                PrimitiveTopologyType: D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
                NumRenderTargets: 1,
                RTVFormats: targets,
                SampleDesc: DXGI_SAMPLE_DESC { Count: 1, Quality: 0 },
                ..Default::default()
            };
            device.CreateGraphicsPipelineState(&desc)
        }
    }
}

/// Records into `list`, a list of the layer's own, the draw of `plane`
/// over all of `back`: `back` a render target of `size` and `format`,
/// `plane` readable by pixel shaders and viewed as `viewed`; blended over
/// what `back` holds (`blend`) or in place of it. The draw sets the list's
/// descriptor heap, root signature, pipeline, target, viewport, scissor
/// and topology and puts none of them back. False if nothing was drawn.
pub(crate) fn record(
    host: &crate::host::Host,
    list: &ID3D12GraphicsCommandList,
    back: &ID3D12Resource,
    size: [u32; 2],
    format: DXGI_FORMAT,
    plane: &ID3D12Resource,
    viewed: DXGI_FORMAT,
    blend: bool,
) -> bool {
    draw(host, list, back, size, format, plane, viewed, blend, None)
}

/// The scene plane drawn over all of `back` through [`grade`]'s curve, in place of the
/// present's copy (no blend); as [`record`] otherwise. Call only where [`can_grade`] said yes
/// for `format`: false (nothing drawn) without a grade.
pub(crate) fn record_graded(
    host: &crate::host::Host,
    list: &ID3D12GraphicsCommandList,
    back: &ID3D12Resource,
    size: [u32; 2],
    format: DXGI_FORMAT,
    plane: &ID3D12Resource,
    viewed: DXGI_FORMAT,
) -> bool {
    let Some(grade) = grade() else { return false };
    draw(host, list, back, size, format, plane, viewed, false, Some(&grade))
}

/// Whether the present can draw the scene graded into a back buffer of `format` ([`grade`] on,
/// an SDR output, the pass and its pipeline made). Asked before any barrier is recorded: a
/// no means the present copies as before.
pub(crate) fn can_grade(host: &crate::host::Host, format: DXGI_FORMAT) -> bool {
    grade().is_some()
        && !crate::hdr::hdr_active()
        && pass(&host.device).is_some_and(|pass| pass.pipeline(&host.device, format, false).is_some())
}

/// The state the graded scene of [`graded_scene`] rests in between presents: the one it is
/// copied to the back buffer and read by XeSS frame generation in.
pub(crate) const GRADED_REST: D3D12_RESOURCE_STATES = D3D12_RESOURCE_STATE_COPY_SOURCE;

/// The texture the scene is graded into while XeSS frame generation runs: of the scene's size
/// and the back buffer's format, a render target in [`GRADED_REST`] between presents, made
/// again when either changes. The present holds each frame's until its list is done, so one
/// replaced here may still be in use. `None`: it could not be made (said once), and the scene
/// is presented ungraded.
pub(crate) fn graded_scene(host: &crate::host::Host, size: [u32; 2], format: DXGI_FORMAT) -> Option<ID3D12Resource> {
    static MADE: Mutex<Option<(ID3D12Resource, [u32; 2], i32)>> = Mutex::new(None);
    let mut made = MADE.lock().unwrap_or_else(|e| e.into_inner());
    if let Some((t, s, f)) = made.as_ref()
        && *s == size
        && *f == format.0
    {
        return Some(t.clone());
    }
    let desc = D3D12_RESOURCE_DESC {
        Dimension: D3D12_RESOURCE_DIMENSION_TEXTURE2D,
        Width: u64::from(size[0]),
        Height: size[1],
        DepthOrArraySize: 1,
        MipLevels: 1,
        Format: format,
        SampleDesc: DXGI_SAMPLE_DESC { Count: 1, Quality: 0 },
        Flags: D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
        ..Default::default()
    };
    let heap = D3D12_HEAP_PROPERTIES { Type: D3D12_HEAP_TYPE_DEFAULT, ..Default::default() };
    let mut texture: Option<ID3D12Resource> = None;
    // SAFETY: plain creation of a texture.
    match unsafe { host.device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, GRADED_REST, None, &mut texture) } {
        Ok(()) => {
            let t = texture?;
            crate::hostmem::committed(crate::hostmem::Pool::FrameGen, &heap, &t);
            *made = Some((t.clone(), size, format.0));
            Some(t)
        }
        Err(e) => {
            static SAID: std::sync::Once = std::sync::Once::new();
            SAID.call_once(|| tracing::warn!(error = %e, "present: the graded scene's texture could not be made; the scene goes ungraded (said once)"));
            None
        }
    }
}

/// The present's grade of the scene: a tone curve on the picture the title made, its luma's
/// dark end lifted and its white end brought down a little, hues kept. It stands in for the
/// bounce light that ray-traced lighting adds: without it (an Intel host skips the global
/// illumination's programs, which hang the card), shade and rooms lit only through windows are near
/// black while the sky is as bright as ever. Drawn in place of the present's copy, so it costs
/// one full-screen draw in place of one copy, and only on the scene: the interface planes are
/// laid over it as they are.
///
/// The dark end is a toe, `y + toe (1 - e^(-y / toe_width)) (1 - y)^3`: its slope at black is
/// 1 + toe / toe_width (6.25 at a shadows strength of 0.7), so tones a gain could not raise (a room at 1 to
/// 2 % of white) come up to 5 to 8 %, while black stays black and the middle barely moves.
#[derive(Clone, Copy, Debug, PartialEq)]
pub(crate) struct Grade {
    /// How much the toe adds at most.
    toe: f32,
    /// The luma over which the toe rises.
    toe_width: f32,
    /// The luma above which the shoulder starts.
    roll_knee: f32,
    /// The shoulder's strength.
    roll_c: f32,
}

impl Grade {
    const TOE_WIDTH: f32 = 0.02;
    /// What the toe adds at most at a shadows strength of 1.
    const TOE_MOST: f32 = 0.15;
    const ROLL_KNEE: f32 = 0.55;

    /// From the two strengths, 0 to 1: `shadows` 1 adds up to 0.15 to the dark tones,
    /// `highlights` 1 brings white to 0.85.
    fn of(shadows: f32, highlights: f32) -> Option<Grade> {
        let shadows = if shadows.is_finite() { shadows.clamp(0.0, 1.0) } else { 0.0 };
        let highlights = if highlights.is_finite() { highlights.clamp(0.0, 1.0) } else { 0.0 };
        if shadows == 0.0 && highlights == 0.0 {
            return None;
        }
        let span = 1.0 - Self::ROLL_KNEE;
        let white = 1.0 - 0.15 * highlights;
        // roll_knee + span / (1 + c span) = white
        let roll_c = (span / (white - Self::ROLL_KNEE) - 1.0) / span;
        Some(Grade { toe: Self::TOE_MOST * shadows, toe_width: Self::TOE_WIDTH, roll_knee: Self::ROLL_KNEE, roll_c })
    }

    /// The shader's `graded()`.
    fn curve(&self, y: f32) -> f32 {
        let d = 1.0 - y;
        let mut y = y + self.toe * (1.0 - (-y / self.toe_width).exp()) * d * d * d;
        if y > self.roll_knee {
            let over = y - self.roll_knee;
            y = self.roll_knee + over / (1.0 + self.roll_c * over);
        }
        y
    }

    fn constants(&self) -> [u32; 4] {
        [self.toe.to_bits(), self.toe_width.to_bits(), self.roll_knee.to_bits(), self.roll_c.to_bits()]
    }
}

/// The two strengths by default: on an Intel host, else none. The global illumination's
/// programs are skipped there whether ray tracing is on or off (they hang the B390:
/// `pipeline::INTEL_SKIPS`), so the bounce light is gone either way.
const INTEL_RT_OFF: (f32, f32) = (0.45, 0.35);

/// The strengths `LARP_GRADE` and the host give (`off`/`0`: none; `on`: the defaults; `S` or
/// `S,H`: shadows and highlights, 0 to 1 each): a value that does not read falls back to the
/// default, as an unset one does.
fn strengths_for(value: Option<&str>, intel: bool) -> (f32, f32) {
    let default = if intel { INTEL_RT_OFF } else { (0.0, 0.0) };
    match value.map(str::trim).map(str::to_ascii_lowercase).as_deref() {
        None | Some("") => default,
        Some("0" | "off" | "none" | "false") => (0.0, 0.0),
        Some("on" | "1" | "true") => INTEL_RT_OFF,
        Some(v) => {
            let mut parts = v.split(',').map(|p| p.trim().parse::<f32>().ok());
            match (parts.next().flatten(), parts.next()) {
                (Some(s), None) => (s, INTEL_RT_OFF.1),
                (Some(s), Some(Some(h))) => (s, h),
                _ => default,
            }
        }
    }
}

/// A strength the menu set (`settings.ini` `shadow_lift`, `highlight_rolloff`), as an `f32`'s
/// bits; [`UNSET`] while it is at its default.
static SHADOWS: AtomicU32 = AtomicU32::new(UNSET);
static HIGHLIGHTS: AtomicU32 = AtomicU32::new(UNSET);
const UNSET: u32 = u32::MAX;

fn asked(value: Option<f64>) -> u32 {
    value.filter(|v| v.is_finite()).map_or(UNSET, |v| (v.clamp(0.0, 1.0) as f32).to_bits())
}

/// Sets the shadows' strength, 0 to 1 (`None`: the default); taken at the next present.
pub fn ask_shadows(value: Option<f64>) {
    SHADOWS.store(asked(value), Ordering::Relaxed);
}

/// Sets the highlights' strength, 0 to 1 (`None`: the default); taken at the next present.
pub fn ask_highlights(value: Option<f64>) {
    HIGHLIGHTS.store(asked(value), Ordering::Relaxed);
}

/// The strengths in force: the menu's where it set one, else [`strengths_for`] (read once).
fn strengths() -> (f32, f32) {
    static BASE: OnceLock<(f32, f32)> = OnceLock::new();
    let base = *BASE.get_or_init(|| {
        let value = std::env::var("LARP_GRADE").ok();
        strengths_for(value.as_deref(), crate::rt::host_vendor() == crate::coreultra::INTEL)
    });
    let pick = |bits: u32, base: f32| if bits == UNSET { base } else { f32::from_bits(bits) };
    (pick(SHADOWS.load(Ordering::Relaxed), base.0), pick(HIGHLIGHTS.load(Ordering::Relaxed), base.1))
}

/// The grade the present draws with now; `None`: the present copies the scene as before.
/// Said in the log each time it changes.
pub(crate) fn grade() -> Option<Grade> {
    let (shadows, highlights) = strengths();
    let grade = Grade::of(shadows, highlights);
    static SAID: Mutex<Option<(u32, u32)>> = Mutex::new(None);
    let key = (shadows.to_bits(), highlights.to_bits());
    let mut said = SAID.lock().unwrap_or_else(|e| e.into_inner());
    if *said != Some(key) {
        *said = Some(key);
        match &grade {
            Some(g) => tracing::info!(
                shadows,
                highlights,
                one_percent = g.curve(0.01),
                white = g.curve(1.0),
                "present: the scene is graded, its dark tones lifted and its whites rolled off \
                 (shadow_lift and highlight_rolloff in the picture settings; LARP_GRADE=off copies it as before)"
            ),
            None => tracing::info!("present: the scene is copied ungraded"),
        }
    }
    grade
}

/// The menu's line for the grade.
pub fn status() -> String {
    match grade() {
        Some(g) => format!("dark areas: 1% of white shows as {:.0}%; white shows as {:.0}%", g.curve(0.01) * 100.0, g.curve(1.0) * 100.0),
        None => "off: the picture is shown as the game made it".to_owned(),
    }
}

#[allow(clippy::too_many_arguments)]
fn draw(
    host: &crate::host::Host,
    list: &ID3D12GraphicsCommandList,
    back: &ID3D12Resource,
    size: [u32; 2],
    format: DXGI_FORMAT,
    plane: &ID3D12Resource,
    viewed: DXGI_FORMAT,
    blend: bool,
    grade: Option<&Grade>,
) -> bool {
    let Some(pass) = pass(&host.device) else { return false };
    let Some(pipeline) = pass.pipeline(&host.device, format, blend) else { return false };
    let slot = pass.next.fetch_add(1, Ordering::Relaxed) % VIEWS;
    let view = D3D12_SHADER_RESOURCE_VIEW_DESC {
        Format: viewed,
        ViewDimension: D3D12_SRV_DIMENSION_TEXTURE2D,
        Shader4ComponentMapping: D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
        Anonymous: D3D12_SHADER_RESOURCE_VIEW_DESC_0 {
            Texture2D: D3D12_TEX2D_SRV { MostDetailedMip: 0, MipLevels: 1, ..Default::default() },
        },
    };
    let cpu = D3D12_CPU_DESCRIPTOR_HANDLE { ptr: pass.cpu + (slot * pass.step) as usize };
    let gpu = D3D12_GPU_DESCRIPTOR_HANDLE { ptr: pass.gpu + u64::from(slot * pass.step) };
    let target = host.rtv(0, Some(back), None);
    // SAFETY: an open list; a slot of our heap; live resources and objects
    // (the pass's own live as long as the process).
    unsafe {
        host.device.CreateShaderResourceView(plane, Some(&view), cpu);
        crate::shows::wrote(cpu, Some(plane), "as a pass's view of a plane");
        list.SetDescriptorHeaps(&[Some(pass.views.clone())]);
        list.SetGraphicsRootSignature(&pass.root);
        list.SetPipelineState(&pipeline);
        list.SetGraphicsRootDescriptorTable(0, gpu);
        let hdr = crate::hdr::hdr_active();
        let mut flags: u32 = if hdr && blend { 2 } else if hdr { 1 } else { 0 };
        let graded = grade.filter(|_| !hdr).map_or([0; 4], |g| {
            flags |= 4;
            g.constants()
        });
        let constants = [crate::hdr::paper_white().to_bits(), flags, graded[0], graded[1], graded[2], graded[3]];
        list.SetGraphicsRoot32BitConstants(1, constants.len() as u32, constants.as_ptr().cast(), 0);
        list.OMSetRenderTargets(1, Some(&target), false, None);
        list.RSSetViewports(&[D3D12_VIEWPORT {
            TopLeftX: 0.0,
            TopLeftY: 0.0,
            Width: size[0] as f32,
            Height: size[1] as f32,
            MinDepth: 0.0,
            MaxDepth: 1.0,
        }]);
        list.RSSetScissorRects(&[RECT { left: 0, top: 0, right: size[0] as i32, bottom: size[1] as i32 }]);
        list.IASetPrimitiveTopology(windows::Win32::Graphics::Direct3D::D3D_PRIMITIVE_TOPOLOGY(4));
        list.DrawInstanced(3, 1, 0, 0);
    }
    true
}

#[cfg(test)]
mod grade_tests {
    use super::*;

    fn grade_for(value: Option<&str>, intel: bool, _rt_off: bool) -> Option<Grade> {
        let (s, h) = strengths_for(value, intel);
        Grade::of(s, h)
    }

    #[test]
    fn graded_only_where_asked_or_on_intel() {
        assert!(grade_for(None, true, true).is_some());
        assert!(grade_for(None, true, false).is_some());
        assert!(grade_for(None, false, true).is_none());
        assert!(grade_for(None, false, false).is_none());
        assert!(grade_for(Some("off"), true, true).is_none());
        assert!(grade_for(Some(" 0 "), true, true).is_none());
        assert!(grade_for(Some("on"), false, false).is_some());
        assert_eq!(grade_for(Some("0.4,0.2"), false, false), Grade::of(0.4, 0.2));
        assert_eq!(grade_for(Some("0.4"), false, false), Grade::of(0.4, INTEL_RT_OFF.1));
        assert_eq!(grade_for(Some("x,y"), true, true), grade_for(None, true, true));
        assert!(grade_for(Some("0,0"), true, true).is_none());
        assert_eq!(grade_for(Some("7,-3"), false, false), Grade::of(1.0, 0.0));
    }

    #[test]
    fn the_menus_strengths_are_clamped_and_unset_by_none() {
        assert_eq!(asked(None), UNSET);
        assert_eq!(asked(Some(f64::NAN)), UNSET);
        assert_eq!(f32::from_bits(asked(Some(2.0))), 1.0);
        assert_eq!(f32::from_bits(asked(Some(-1.0))), 0.0);
        assert_eq!(f32::from_bits(asked(Some(0.3))), 0.3);
    }

    #[test]
    fn the_curve_lifts_near_black_keeps_order_and_rolls_white_off() {
        assert_eq!(grade_for(None, true, true), Grade::of(INTEL_RT_OFF.0, INTEL_RT_OFF.1));
        let g = Grade::of(0.7, INTEL_RT_OFF.1).unwrap();
        assert_eq!(g.curve(0.0), 0.0);
        // At 0.7, a room at 1 % and 2 % of white comes up to about 5 % and 8 %.
        assert!(g.curve(0.01) > 0.045 && g.curve(0.01) < 0.06, "{}", g.curve(0.01));
        assert!(g.curve(0.02) > 0.07 && g.curve(0.02) < 0.095, "{}", g.curve(0.02));
        // The middle barely moves.
        assert!((g.curve(0.5) - 0.5).abs() < 0.02, "{}", g.curve(0.5));
        // White lands near 1 - 0.15 x 0.35.
        assert!((g.curve(1.0) - (1.0 - 0.15 * INTEL_RT_OFF.1)).abs() < 0.01, "{}", g.curve(1.0));
        let mut last = 0.0;
        for i in 1..=4000 {
            let y = g.curve(i as f32 / 4000.0);
            assert!(y > last, "not increasing at {i}");
            last = y;
        }
        // At full strength too.
        let full = Grade::of(1.0, 1.0).unwrap();
        let mut last = 0.0;
        for i in 1..=4000 {
            let y = full.curve(i as f32 / 4000.0);
            assert!(y > last, "full strength not increasing at {i}");
            last = y;
        }
        // Highlights only: the dark end is untouched.
        let h = Grade::of(0.0, 1.0).unwrap();
        assert_eq!(h.curve(0.2), 0.2);
        assert!((h.curve(1.0) - 0.85).abs() < 1e-4);
    }
}
