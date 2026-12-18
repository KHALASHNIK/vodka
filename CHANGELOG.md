# Changelog

## 0.7.1 + Intel Core Ultra patches (modified version, 2026-12-14)

> **Modified, unofficial build of VODKA 0.7.1.** skuza's 0.7.1 release with the Intel Core Ultra changes of the 0.7.0 build below merged in on 2026-12-14. Not released by skuza.

- 0.7.1's barrier fix (#1320) replaces the reason for `LARP_BARRIER_MERGE=0`; the helper still sets it on the Arc B390 laptop until a run shows the merge is safe there.
- The launcher's `rt` "off" and the automatic texture sharpness modes now reach the game from the settings 0.7.1 shares between Prepare Shaders and Play.
- **16-bit depth made 32-bit float on Intel** (`LARP_INTEL_DEPTH16_AS_32`, branch `core-ultra-0.7.1-depth-promotion`), ported from upstream larpcity/larp PR #3990, which reports D16 shadow-map arrays page-faulting on an Arc B580. The console's D16 depth textures (and R16 typeless ones with the depth flag) are R32 typeless or D32 float on the host, with their depth views, shader views, unordered access twins, castable formats and clear values to match. Unlike the PR, the pipelines' depth format follows too, so a pipeline never names D16 against a D32 view. Copies between a promoted depth texture and texels laid out as the title's (a 16-bit colour texture, an upload or a read back) are skipped and said once, as copies to and from stand-in targets are; the alias pool's copies already compare footprints. Shadow maps take twice the memory. It changes the pipelines that draw 16-bit depth, so they are made again once.
- **No-op blend on masked-off targets on Intel** (`LARP_INTEL_NOOP_BLEND`), from the same PR: Intel's shader compiler crashes compiling a pixel program with `discard` into a pipeline whose non-integer target has a zero write mask. Such a target now blends `0 * src + 1 * dst` with every channel written, which keeps the output live and leaves its pixels as they were. Unbound slots are left alone. Both switches are in `coreultra::PIPELINE_FIXES`, tested to stay out of the warm manifest's runtime-only list.
- The Windows build of a branch other than `core-ultra-0.7.1`, `0.7.0` or `0.6.3` commits its package to `core-ultra-binaries-<branch>`, so a test build never replaces the tuned build on `core-ultra-binaries`.

### Arc B390: a command list goes on in a new one after 24 mesh draws (2026-12-18, afternoon)

- **`LARP_MESH_SPLIT` (default 24 with an Intel host, `0` turns it off).** Four GPU crash reports with DRED stopped at the same place: the 33rd mesh dispatch of a list, three times in the minimap's list and once in a list of 366 commands with other programs. A barrier every 32 mesh dispatches (`LARP_MESH_DRAIN`) did not stop the fault, so it is not work in flight but something the driver grows in one command list after 32 mesh dispatches. Now no host command list holds more than 24: after the 24th the host list is closed and the title's list goes on in a new one, which takes the pipeline, root and heap state set so far. The parts run in order in the same submission, as when a list is cut at a wait. It costs one more host list and one state replay per 24 mesh dispatches.
- **`LARP_ALIAS_TILED=0` does nothing on this laptop.** No run's log has an alias pool line: the alias pool is not in use with this configuration, so the tiled-or-placed choice never comes up. It was removed from the helper's settings.

### Arc B390: ray tracing off again, for runs that last (2026-12-18, noon)
- **DRED was not the cause.** With `LARP_D3D12_DRED=0` (build 89dd525) the game still ended in a GPU reset, after 2.5 minutes.
- **Ray tracing makes the fault several times more frequent.** Today's twelve runs on the laptop:
  - With ray tracing on, all six crashed: after 26 s, 36 s, 2, 2.5, 3 and 13 minutes.
  - With it off, the six ran 5, 9, 12 (stopped by hand, no crash), 19, 22 and 43 minutes.
  The fault is the same driver-range page fault in mesh draws either way, so ray tracing's per-frame structure builds look like what triggers it more often, not like its own bug. Buffers whose memory is mapped in tiles are already whole on Intel (`LARP_WINE_NO_SPARSE`, since 2026-12-13), and the alias pool's tiles were ruled out before (`LARP_ALIAS_TILED=0` faulted too).
- The laptop is back to ray tracing off, with the lamps' shadow programs run against the empty top level (the Intel default since 2026-12-17). The lamps light the rooms without their shadows, which is what the 22- and 43-minute runs had. The grade and XeSS frame generation 4x stay on.

### Arc B390: DRED off for a test; `LARP_D3D12_DRED=0` turns it off (2026-12-18, late morning)
- **The fault comes at command 66 of whichever list, not only the minimap's.** At 13 minutes with ray tracing on, it stopped at command 66 of a 366-command list whose draws around it were not the minimap's (`f5267481806849cf` with `61d47169dce53a3b`, then the minimap's). The 2-minute run after it ended in the same driver-range fault (0xffff8000'0f679000).
- **Every one of these runs had DRED on.** The helper sets `[State] Diagnose=1` after a GPU reset, so the next start runs with `LARP_D3D12_DRED=hw`. Every run here crashed, so every run had it. DRED's auto-breadcrumbs make the GPU write after each command into memory the runtime and driver keep themselves. That memory is in no allocation DRED lists, there are more of it the longer a run goes, and a fixed command position is where one buffer of it would end. That fits each part of the fault, so the next runs go without it.
- **`LARP_D3D12_DRED=0`, `off`, `no`, `false` or empty now turns DRED off** (`host::dred_mode`). Before, any value, an empty one included, turned it on. The helper's `[Tuning] Env` is applied after its `Diagnose`, so `LARP_D3D12_DRED=0` there overrides the `hw` it sets after a crash.
- The minimap fault did not depend on a mesh dispatch of no groups: none came in the runs since that change (`mesh dispatches of no groups left out` was never logged).

### Arc B390: ray tracing on runs; the minimap fault is one draw (2026-12-18, morning)
- **Ray tracing on no longer hangs the B390,** now that the default skip list holds every program that hung it (`*_WithFar`, `CS_RTDistantShadowTrace*`). The world ran at about 24 fps with the lamps' shadows traced against the real top level. Traced against the empty top level, every lamp shines through walls, which is the "exaggerated lighting everywhere" seen this morning. The run ended after about 30 s in the minimap's page fault, not in a hang.
- **The minimap fault is a fixed draw.** Four runs of the last five ended at command 66 of the minimap's list, the 33rd mesh dispatch (`MSNC_VS_TransformUnlit` with `PS_MinimapDraw`), after 30 s, 7, 22 and 43 minutes; the fifth (5 minutes, `LARP_ASYNC_RESIDENT=0`) ended with every list at command 0. Synchronous residency did not stop it, so the laptop is back to the default.
- **A mesh dispatch of no groups is left unrecorded** (`draw::note_empty_mesh_dispatch`). D3D12 makes it a no-op, so nothing drawn changes, and a driver never sees one. An empty map layer would be such a fixed draw. The count is logged at the first one and every 100,000.
- **The grade is on by default on any Intel host**, with ray tracing on or off: the global illumination's programs are skipped there either way, so the bounce light is gone either way. Before, it was on only with `LARP_RT=off`.
- **A render scale between Performance and Ultra Performance: `extra performance` (0.42, about 800x512 at 1920x1200).** The helper's `LARP_UPSCALER_SCALE=0.42` never reached the game: the launcher passes the game no scale of its own, and the runs reported only `resolution` as fixed by the environment. The 25 to 26 fps seen since came from Ultra Performance, which the helper chose on battery. The new step is a choice of `upscaler_mode` (F10, the launcher, the helper's `[Tuning] PluggedMode`), labelled in every catalog. XeSS takes it through its dynamic input resolution, under the ultra performance preset.
- **Each game save is now logged** (`game save: written`, with the container, version and bytes). No story save was written in this morning's runs: the last is from 2026-12-17 23:01 UTC, at Lucia's arrest. The title saves at story points, and each run crashed before reaching the next one. There was no save error.

### Arc B390: the grade runs with XeSS frame generation (2026-12-18)
- **What the laptop showed (build 2d638f2, XeSS Performance, frame generation 4x, `LARP_MESH_DRAIN=32`):** 10 minutes and counting without a fault, base frame rate median 19.9 fps (17.2 at the tenth percentile), so the drain costs nothing measurable. A forest scene ran 15 real fps, 61 shown, GPU-bound. Sunlit ground reads well. Shade is crushed: a character's back and the ground in shadow are near black, the bounce light that the global illumination would add. Water reflects the trees cloudily: the reflections' ray tracers (`CS_RaytraceVBuffer_*`, `CS_*GatherVBuffer_WithFar`) are among the skipped programs that hang the B390, so the water falls back to screen-space reflection.
- **The grade now runs with XeSS frame generation.** The scene is graded into a texture of ours (`planes::graded_scene`), which is copied to the back buffer and given to XeSS frame generation as the HUD-less picture. Its generated frames are then graded like the title's, where before the grade had to stay off with it.
- **The minimap's fault is one draw, not load.** The 43-minute run (with `LARP_MESH_DRAIN=32`) ended in the driver-range page fault (0xffff8000'1311d000) at command 66 of the minimap's list, the third run in a row to end at that same command (of 134, 149 and 143), in `MSNC_VS_TransformUnlit` with `PS_MinimapDraw`. A drain after 32 mesh dispatches did not move it, so the laptop runs without it. One of the minimap's draws reads, at times, memory that is not there. `LARP_SKIP_PROGRAMS=...,PS_MinimapDraw` would take the draws out, and with them the map.
- **The laptop renders at a scale of 0.42** (`LARP_UPSCALER_SCALE=0.42`, about 806x504): 30 % fewer pixels than XeSS Performance, which ran a forest at 15 real fps and a gunfight at 12 to 13. XeSS takes it through its dynamic input resolution, under the ultra performance preset.
- **The Intel default strength is 0.45, not 0.7,** now that lamps light the rooms (`0.45,0.35`). The F10 picture settings `shadow_lift` and `highlight_rolloff` still change it live.
- The card's memory was never over target in the session (10.4 GB used of a 17.6 GB budget, at least 7.2 GB free). The overlay's 18.1 GB counts more than the card's pools.

### Arc B390: XeSS frame generation 4x holds; a drain for the mesh fault to test (2026-12-17, night)
- **XeSS frame generation 4x ran 22 minutes on the B390** at XeSS Performance (960x600), 100 % draw distance and ray tracing off: about 23 real frames a second became about 91 shown, with no frame over 100 ms. On VODKA 0.6.3 it ended every run here; it no longer does. The base frame rate held a median of 19.7 fps (17.1 at the tenth percentile), GPU-bound.
- **The run ended in the driver-range page fault again,** in the minimap's mesh draws (`MSNC_VS_TransformUnlit` with `PS_MinimapDraw`, at command 66 of a run of about 50 mesh dispatches with no barrier between them), as in the run before it. The program is small (128 threads, 128 vertices and primitives, 4 outputs), so its outputs are not the cause.
- **`LARP_MESH_DRAIN=N` puts a global barrier after every N mesh dispatches of a list** (`draw::mesh_drain_every`; unset or `0`: never). It tests whether so many mesh dispatches in flight at once overrun something of the driver's. Each drain idles the GPU briefly, so it is off unless asked, and runtime-only.
- The default skip list's test now names its programs as containers do (`_Wrapped`), which the 0045e7c build's test did not.

### Arc B390: lamps light the rooms again with ray tracing off (2026-12-17, late night)
- **The black interiors were the lamps' ray-traced shadows, dropped.** With ray tracing off, `LARP_DROP_UNBUILT_RT=1` (the Intel default until now) dropped every dispatch over the unbuilt top level, the shadow programs' included (`CS_RaytraceShadows_Mixed`, `CS_TraceShadowRays_Checkerboard`, `CS_LaserLightShadowRaytracing`), and every lamp came out shadowed. Run against the empty top level instead, their rays miss and the lamps light the rooms. In the opening prison, the cell and corridor that were pitch black show walls, door and bed, and a character against a window is no longer a silhouette. The run held 20 to 29 fps.
- **On an Intel host this is now the default:** `drop_unbuilt` runs those dispatches (Radeons still drop them), and `LARP_SKIP_PROGRAMS`'s Intel list adds `WithFar` and `RTDistantShadowTrace`, the programs that hang the B390 even against the empty top level. The global illumination stays off. `LARP_DROP_UNBUILT_RT=1` and `LARP_SKIP_PROGRAMS` (any list, or `0`) still decide where set.
- The laptop is set for a quality test: XeSS at Performance (960x600) in place of Ultra Performance, draw distance 100 %, and XeSS frame generation 4x over a 30 fps base. XeSS frame generation ended every run on VODKA 0.6.3 here, so `[Tuning] FrameGeneration=on` is a test. The present's grade stays off while XeSS frame generation runs, since its generated frames come from the ungraded picture.

### Arc B390: dark rooms lifted at the present while ray tracing stays off (2026-12-17, night)
- **The 64-pass loop limit did not stop the hang.** With ray tracing on, build 0fc2535 hung the B390 at the world's first frame again (`DXGI_ERROR_DEVICE_HUNG`, no page fault). The stopped list was at command 124 of 268, in a span without barriers where five programs run together: `CS_RaytraceVBuffer_RayBinning_ShaderBinning_Mixed_WithFar`, `CS_Primary_GatherVBuffer_WithFar`, `CS_LightMixer_ActivateIrradianceCache`, `CS_ScreenProbes_TraceRays_RayBinning_BVH_Mixed_ShaderBinning_WithFar` and `CS_ScreenSpaceBentConesCheckerboard`. None of the table's programs uses a workgroup barrier, so a wave that leaves early does not stall the others. The cause is still open, and ray tracing stays off on the B390 (`[Tuning] RayTracing=0`).
- **The present grades the scene on an Intel host with `LARP_RT=off`** (`planes::grade`). The scene plane is drawn into the back buffer through a tone curve on its luma, in place of the copy. The draw keeps the hues, and the interface planes are laid over it ungraded. It stands in for the bounce light that the dropped ray-traced lighting gave, without the helper's raised gamma, which brightened the sky as much as the rooms. It costs one full-screen draw in place of one copy. It is skipped with HDR output, frame generation or Frame Warp, and where the pass or its pipeline cannot be made, so the present copies as before.
- **The curve's dark end is a toe, not a gain.** The first version multiplied dark tones by up to 2.75, which left the opening's interior cutscene near black: its walls sit at 1 to 2 % of white, and a gain keeps them near zero. The toe adds `toe (1 - e^(-y / 0.02)) (1 - y)^3`, with a slope of 6.25 at black at the default. A wall at 1 % of white now shows at about 5 %, and one at 2 % at about 8 %. Black stays black, the middle moves under 2 %, and a shoulder above 0.55 brings white to about 0.95.
- **Two picture settings change it live:** `shadow_lift` ("Dark area lift") and `highlight_rolloff` ("Bright area roll-off"), each `off` or 0.1 to 1, in F10 and the launcher's graphics page. Left at default they follow `LARP_GRADE` (`off`, or `S,H`), and failing that the host: `0.7,0.35` on an Intel GPU with ray tracing off, none elsewhere. The log says each change with what 1 % of white and white become.
- **What the laptop showed with the toe (build 47c0af1, ray tracing off):** about 12 minutes, 30 fps median, no crash; a lamp-lit office cutscene reads well. The opening prison stays black, though: those pixels come out at zero, and no curve on the shown picture can bring back what the title drew as black. In the opening robbery, a lit interior comes out nearly white with glare instead.
- **The title passes a pre-exposure of exactly 1.0 to the upscaler** (`XeSS: the title's pre-exposure` lines, every 150 dispatches), so its colour there is the scene's own, and its exposure is applied later, by `PS_CalculateExposure` (clamped there by `v_med3` against limits from its constants at 0x3f0 and 0x420). A cap on exposure would go there, not at the upscaler.
- **Ray tracing with every `WithFar` program skipped still hung the B390 at the world's start** (`LARP_SKIP_PROGRAMS=...,WithFar`, 11 programs). This time it stopped in `CS_RTDistantShadowTraceLeakPlug32_Tiled` and `CS_RTDistantShadowTraceLeakPlugTemporalUpsample4X32_Tiled`, which are not in the host-query table. Every ray-traced program tried so far hangs this GPU, so the cause looks shared, not one program's. Ray tracing stays off.
- **The driver-range page fault also came in the minimap** (`MSNC_VS_TransformUnlit` with `PS_MinimapDraw`, 0xffff8000'126f9000, in no allocation) about 7 minutes into a run. It is a mesh draw, not a skinned one, so the skipped skinned programs make the fault rarer but do not end it. The translator already culls primitives that name vertices past the count; primitive slots no lane writes are the next thing to rule out.
- The helper's `[Tuning] GammaFloor` defaults to 17 (it was 23); gamma is still a floor, so a brighter choice in F10 stays.

### Arc B390: ray-traced lighting's loops kept short (2026-12-17, evening)
- **On an Intel host every loop of a program whose walks are host ray queries (`emit::sites` `TABLE`) stops after 64 passes** (`sites::loop_limit_of`; compute's own limit is 4,096), but the `Proceed` loops of its walks (`sites::in_walk`), which keep their stage's limit: a ray through a city meets far more than 64 candidates. `CS_Primary_GatherVBuffer_WithFar` traces again in an outer loop (console 0x28a8 to 0x99d4) while a word it reads stays at 10,000 or more, eight queries a pass; a lane that never meets that test ran 4,096 passes, and every `*_WithFar` program of the table hung the B390 at the world's first frame with ray tracing on (and against an empty top level). 64 passes still cover a wave's non-uniform descriptor loops (at most one pass a lane). A lane the limit stops leaves the program, as at any limit. `LARP_RT_LOOP_LIMIT=N` sets the limit on any host, `0`/`off` takes it away; the limit is part of each listed program's translation key (tag 13), so only those 15 programs are translated again.
- The dumps in `crates/larp-shader/examples/dumpnative.rs` can also write each translation's DXIL (`DXIL_OUT=dir`) and print instruction offsets.

### Arc B390: what the title's own quality settings and partial ray tracing did (2026-12-17, later afternoon)
- **Ray tracing with the hanging programs skipped still hangs.** With `Primary_GatherVBuffer`, `IrradianceCache_GatherVBuffer` and `ScreenProbes_TraceRays` skipped, the next one, `CS_GatherAlphaVBuffer_WithFar`, hung the card at the world's first frame. Every `*_WithFar` program that traces through host ray queries (`RT-HOST ... sites as host ray queries`) hangs on the B390, even against an empty top level. In `CS_Primary_GatherVBuffer_WithFar` an outer loop (0x28a8 to 0x99d4) traces again while a value read from the console's structure memory stays at or above 10000.0, and reads instance records there through pointers (`global_load_dword` at node offsets 48, 52, 60, 112). The host's structures are not in the console's layout, so that value likely never ends the loop before the iteration limit (4,096 a lane for compute). Not fixed yet.
- **The title's own quality fields (`[untested]` in `settings.ini`) did not help.** `global_illumination_quality = low` left rooms as dark (its ray-traced lighting is dropped either way), and with sun, local and soft shadows, volumetrics, reflections and screen-space samples at their lowest, `rt_dynamic_shadows` and particle shadows off, the opening ran at 2 to 20 fps (up to 690 ms of GPU time a frame) against 15 to 25 fps before. The section was taken out again.
- **A page fault in the driver's `0x8000...` range also came during a `CopyTextureRegion` while the world loaded** (with `drawskinned` no longer skipped), so these faults are not only the mesh draws'. The default skip list stays.
- The helper keeps XeSS at Ultra Performance on the charger as well (`[Tuning] PluggedMode=ultra performance`, `PluggedSharpening=0.5`); the launcher's own choice is overwritten at each start otherwise.

### Arc B390: the skinned shadow programs skipped by default (2026-12-17, afternoon)
- **`LARP_SKIP_PROGRAMS` defaults to `LinearDepthPreSkin,LinearDepthSkin,drawskinned,TrailmapDeformDataSkinned` on an Intel host.** With them skipped the B390 ran without the driver page fault that came within a minute in every run before. The default holds whatever starts the game (the helper's `[Tuning] Env` is no longer needed for it). Skinned people and animals cast no shadows. `LARP_SKIP_PROGRAMS=0` (or `off`, `none`) skips nothing; any other value replaces the list. It is in `coreultra::FIXES`, so its tests keep it runtime-only.
- **Ray tracing stays off on the B390.** With it on, the world's first frame hung the card (`DXGI_ERROR_DEVICE_HUNG`, no page fault) in the title's ray-traced lighting, three runs out of three, at the same command: `CS_RaytraceVBuffer_RayBinning_ShaderBinning_Mixed_WithFar`, `CS_Primary_GatherVBuffer_WithFar`, then `CS_LightMixer_ActivateIrradianceCache`. Clamping their indirect records (`LARP_GUARD_RT_DISPATCH=1`) did not stop it, nor did tracing an empty TLAS with ray tracing off (`LARP_DROP_UNBUILT_RT=0`). With `Primary_GatherVBuffer` skipped the hang moved on to `CS_ScreenProbes_TraceRays_RayBinning_BVH_Mixed_ShaderBinning_WithFar`. The programs themselves, not the structures, hang on this card; that is the next thing to find before the lighting can come back.

### Arc B390: dark interiors come from ray tracing switched off (2026-12-17, afternoon)
- **No fault in a 7-minute run** with `LARP_SKIP_PROGRAMS=LinearDepthPreSkin,LinearDepthSkin,drawskinned,TrailmapDeformDataSkinned` (the helper's test switch), at 24 to 30 fps where the build before ran about 13. The run before it, with the tiled alias pool off (`LARP_ALIAS_TILED=0`), faulted again in `MS_VS_LinearDepthPreSkin`, so the alias pool is not the cause. The new probe puts a reserved buffer at `0xfffff000'00000000`, not in the `0xffff8000...` range of the faults.
- **The near-black interiors and the glaring outdoors are the title's ray-traced lighting, dropped.** With the launcher's ray tracing off (`LARP_RT=off`) nothing builds the title's structures, and `LARP_DROP_UNBUILT_RT=1` drops every dispatch that traces them. In the prison of the opening, 13 programs were dropped: the global illumination (`CS_ScreenProbes_TraceRays_RayBinning_BVH_Mixed_ShaderBinning_WithFar`, `CS_IrradianceCache_GatherVBuffer_WithFar`, `CS_IrradianceCache_ShadowTrace_WithFar`, `CS_Primary_GatherVBuffer_WithFar`, `CS_GatherAlphaVBuffer_WithFar`, `CS_RaytraceVBuffer_RayBinning_ShaderBinning_Mixed_WithFar`) and the shadows (`CS_RaytraceShadows_Mixed`, `CS_TraceShadowRays_Checkerboard`, the `CS_RTDistantShadowTrace` family, `CS_LaserLightShadowRaytracing`). A room then gets no bounced light and only the direct sun or lamp lights anything. The title has no other lighting for it, and the gamma the helper raised to 23 to 25 brightened the outdoors as well.
- The laptop's next run has ray tracing on (`[Tuning] RayTracing=1`, launcher `"rt": "hardware"`) and the title's own gamma (15, `GammaFloor=15`). Ray tracing hung the B390 at the world's start on 0.7.0 (run 10); that run had none of the fixes since.
- The helper's comments said `RayTracing=on`; the helper reads a number, so `on` is 0. They now say `RayTracing=1`.

### Arc B390: the faulting draws are skinned, and the costly mesh defaults are undone (2026-12-17, later)
- **Every faulting draw DRED named runs a skinned mesh program.** The program names in the title's containers (read from `created-shaders.bin` with the new local tools `crates/larp-shader/examples/meshscan.rs` and `dumpnative.rs`) show `MS_VS_LinearDepthPreSkin` (local lights' paraboloid shadows of pre-skinned meshes; 9 of the 13 named faults), `MS_VS_DepthSkin`, `MSNC_VS_CascadeShadows_drawskinnedTexture` and `MSNC_VS_TrailmapDeformDataSkinned`. The unskinned `MS_VS_TransformD`, the commonest mesh program in the same lists, was never the one in flight. The faulting programs write one or two vertex outputs (128 vertices and primitives, wave64), and their pixel programs discard and write depth (`PS_LinearDepth`) or store to a texture.
- **`LARP_MESH_REST` is `bind` and `LARP_MESH_ENTRY` off again on Intel.** Their `draw` and entry defaults cost about a third of the frame rate (13 fps against 20). After the one 15-minute run, four runs with one, the other or both faulted 35 to 55 s in, as runs did before them. Both switches stay, runtime-only.
- **`LARP_SKIP_PROGRAMS=Part,Part`** (a diagnostic and stopgap, unset by default, runtime-only): draws and dispatches of pipelines with a program whose name holds one of the parts do not run, as `LARP_SKIP_PIPELINES` does by hash. The culling chain is never skipped. For example, `LARP_SKIP_PROGRAMS=LinearDepthPreSkin,drawskinned` drops skinned meshes' shadows only.
- The startup line `host GPU addresses (diagnostics)` also gives a reserved buffer's address, to tell whether tiled resources lie in the `0xffff8000...` range the faults are in. The title copies of the alias pool, reserved buffers among them, all lay above `0xffffb802...` in the last run.
- The title's crash reporter (Backtrace/Breakpad) writes an upload to `submit.backtrace.io` into the log after a device removal. VODKA's network layer (`larp-hle` `modules::net`) lets the title reach loopback only and refuses WinINet, so the report does not leave the PC.

### Test switches for the shadow-pass faults on the Arc B390 (2026-12-17)
- On the Arc B390 (driver 32.0.101.9261) the card faults in the driver's own `0x8000...` memory while lists of shadow casters run: cull dispatches (`BatchCullInitArgs`, `BatchCullMeshlets_ParaboloidShadows`), then depth-only mesh draws (DRED, 2026-12-15 to 2026-12-17). A run whose pipelines were all compiled again, with no cached blob and no driver cache, faulted the same way 28 s in. Two runtime-only switches, both off by default, test it:
- `LARP_MESH_ENTRY=1`: before a list goes on to mesh draws from other work, the rest pipeline of `LARP_MESH_REST` draws its one clipped point, so the driver leaves compute or a vertex pipeline at a draw of its own. `LARP_MESH_REST` covers leaving a mesh pipeline; this covers going into one.
- `LARP_SKIP_SHADOW_CASTERS=1` (a diagnostic): draws of pipelines that write depth and no render target do not run. The picture loses its shadows. A run that does not fault without them names the shadow passes.
- **On by default on Intel (2026-12-17):** with `LARP_MESH_ENTRY=1` and `LARP_MESH_REST=draw` the B390 ran 15 minutes into the world without a fault, where the three runs before faulted 15 to 40 s in. Both are now the default on an Intel adapter under Windows (`0`/`off` turns each off; `LARP_MESH_REST=bind` is the old default). They cost GPU time: about 13 fps in the world against about 20 before, so which of the two is needed, and where, is still to be measured.

### Copies with a promoted 16-bit depth texture skipped (2026-12-16)
- A 16-bit depth texture made 32-bit (`LARP_INTEL_DEPTH16_AS_32`) counts as a stand-in (`stands_in`). The host skips copies between it and 16-bit texels (said once), as it does for a stand-in target. The texel widths differ, so such a copy is invalid on the GPU.

### Intel Arc fixes from larpcity/larp #6591 (branch `core-ultra-0.7.1-arc-fixes`, 2026-12-16)
larpcity/larp was taken down upstream; #6591 ("Intel Arc B580 stability") was read from a public archive mirror of it. Every fix below is on by default on an Intel adapter, the Arc B390 included: each is decided by the vendor (`0x8086`), never by Battlemage device IDs. Each has a switch (`1`/`0`), and all are listed in `coreultra.rs`, whose tests hold them to their kind.
- **Mesh pipelines never left bound behind their draws** (`LARP_MESH_REST`: `bind` by default on Intel under Windows, `draw`, or `0`). The B580 lost its device (`DXGI_ERROR_DEVICE_HUNG`, a page fault at `0x8000...` in no allocation) whenever a mesh pipeline stayed bound while copies, clears, dispatches, barriers or the list's close were recorded after it: the same removal the Arc B390 takes in the opening cutscene's indirect mesh draws. A list with a mesh pipeline bound now gets a plain vertex pipeline before any other work; a run of mesh draws keeps its one bind. Runtime-only.
- **Waits ahead of the exposure programs** (`LARP_EXPOSURE_WAIT`): the title clears the exposure histograms and sums into them with no barrier between; on Arc the two ran side by side and the picture turned white from a scene cut on. A compute wait before the sums (`214cae4f6e1ef745`) and, under Windows, a full flush before the sums and the meter (`e622b718b6d9b057`). Runtime-only.
- **A shared-memory fence before each LDS access of an unsplit compute wave** (`LARP_LDS_WAVE_FENCE`, a translation form): a console wave runs its LDS writes and reads in lockstep, which Intel's compiler may reorder across the SIMD16 halves of a wave of 32 (random shadow tiles on a B580).
- **A ray query's committed-hit getters read only where a triangle was hit** (`LARP_COMMITTED_GUARD`, a translation form): Xe2's driver hung the device in the title's ray-query passes otherwise.
- **Byte swaps by `Ubfe`** on Intel: Intel's compiler miscompiles the `bswap` LLVM makes of a constant `v_perm_b32`'s shifts and masks.
- **`LARP_NO_LIVE_QUADS` on by default on Intel**, as on AMD: Intel's compiler read a null pointer making mesh and pixel pipelines with the other form.
- `LARP_GROUP_SYNC=1` (off by default, as upstream) keeps a group barrier's fences but drops its wait where some thread of the group may never reach it.
- The translation cache is keyed by the Intel host and its forms, so the first start on this branch translates the shaders again (and the driver makes the pipelines again).
- Not taken: typed atomics through descriptor tables (`LARP_TABLE_ATOMICS`, a rework of the view heap's table of strides, for exposure histograms losing bins), the per-list command allocators and list cutting (`LARP_ALLOCATOR_PER_LIST`, `LARP_LIST_CUT`, larp's allocator pool differs from the fork's grace), larp's Battlemage-only 8 ms pipeline wait and pipeline worker cap, and its Safe Mode.

### Speed and memory on a shared-memory Intel GPU (branch `core-ultra-0.7.1-uma-tuning`, 2026-12-16)
Made on top of the Arc fixes branch, for the Arc B390, whose memory is the laptop's RAM. Each change has its own switch (`1`/`0`) and is listed in `coreultra::UMA_TUNING`; each is decided by an Intel adapter that reports D3D12 UMA, so an Arc B580 and every other card keep upstream's behaviour. All are runtime-only: switching one makes no shader or pipeline again. Not yet tested on the laptop.
- **Buffer heaps of 64 MB** (`LARP_UMA_BUFFER_HEAPS`, on by default). Since the 0.6.3 fix that counts an integrated GPU's shared memory as its own, the B390 passed the 10 GB line and got 128 MB heaps; each of the five kinds keeps one empty spare, which on this GPU is RAM the game and Windows could use. Cards under 10 GB already use 64 MB. `LARP_CARD_HEAP_MB` still wins for the card's buffers.
- **Texture blocks of 64 MB at most** (`LARP_UMA_TEXTURE_BLOCKS`, on by default). The shared budget (past 12 GB on a 32 GB laptop) picked 128 MB blocks, and with `LARP_KEEP_TEXTURE_HEAPS` every pool keeps its emptied blocks for the run, so each size pool could strand up to 128 MB. `LARP_TEX_BLOCK_MB` still wins.
- **Writes in place without GPU upload heaps** (`LARP_UMA_MAPPED`, on by default, but it does nothing unless `LARP_HEAP_DIRECT=1` or `LARP_OBJECT_DIRECT=1` is set). Those two upstream switches write the title's heap and buffer objects straight into memory the GPU reads, instead of copying them on the copy queue that every submission then waits for. They asked for D3D12 GPU upload heaps (Windows 11 24H2 and a large BAR); where the driver offers none, a shared-memory GPU now gets the same thing as a custom heap in its own pool (`L0`) mapped write-combined. Both direct switches stay off by default: they are the ones to try first for frame rate.
- Left as they are: translator and wave-size changes (each would make the driver compile about 88,600 pipelines again), the copy queue itself, and the crash-hunt switches the helper sets (`LARP_COHERENT_VIEWS`, `LARP_HEAP_FIRST_LANE`, `LARP_BARRIER_MERGE=0`), which cost GPU time but stay until the cutscene runs clean.

## 0.7.0 + Intel Core Ultra patches (modified version, 2026-12-13)

> **Modified, unofficial build of VODKA 0.7.0.** The Intel Core Ultra changes below were first made on 0.6.3 and were carried onto skuza's 0.7.0 release on 2026-12-13. Not released by skuza.

### Arc B390 test runs (2026-12-14, build 84556f6)
- **Global barriers no longer merged on this laptop (helper 2.14 sets `LARP_BARRIER_MERGE=0`).** 0.7.0's `access_covers` counts `ACCESS_COMMON` (0, "every access") as covered by any access, since `a & 0 == 0`. The merge's subsumption can then drop a barrier that flushes everything beside a narrower one whose sync is wider. 0.7.1 fixes that test (upstream #1320). With the merge off, only exact duplicates and the `FULL` collapse remain. The switch is in the warm manifest's runtime-only list, so no shader or pipeline is made again. `[Tuning] Env=LARP_BARRIER_MERGE=1` restores the merge for one A/B run.
- **The batch cull in the crashing lists is named in `indirect.rs`.** `9146291b38ea9ce1` is `BatchCullInitArgs`, and `764ca63daec9c616` is `BatchCullMeshlets_ParaboloidShadows` (local lights' shadows). Run 14 skipped the paraboloid cull and its `_Prev` form (`LARP_CULL_FIRST=0;LARP_SKIP_PIPELINES=764ca63daec9c616,e8dae012dd07a9ba`): neither ran, yet the device was removed 45 s into the cutscene with `[mesh f0c7efd2aceb2aaa, pixel 7d85c9cab3c80721]` and `BatchCullInitArgs` in flight again. So the crash follows the g-buffer's indirect mesh draws, not the lamp-shadow pass. 0.7.1's lane pairs (one 32-lane host wave carries a 64-lane console wave, for programs with loop barriers or several returning group-memory counter atomics) are the next candidate; they need a build.
- Run 14 ran on battery (XeSS Ultra Performance, 640x400): 20 to 30 fps in the cutscene's first interior, against 16 to 17 fps at 960x600 on the charger in run 13. Gamma 25 kept that interior readable.
- **`LARP_BARRIER_MERGE=0` alone (run 13, after a Balanced Prepare Shaders: 4,609 pipelines, 7.5 min) did not stop the removal either.** It came 15 s into the cutscene, with the same three compute programs and `[mesh f0c7efd2aceb2aaa, pixel 7d85c9cab3c80721]` in flight. The helper keeps the switch because the merge bug is real.
- **Ray tracing on (`rt` "hardware") removed the device 12 s into the world** (run 10). That is sooner than with it off, so ray tracing stays off.
- **`LARP_DEFER_LISTS=0` with `LARP_NO_LIVE_QUADS=1` (run 11) and `LARP_ALIAS_TILED=0` (run 12)** did not stop the removal. Run 12 lost the device on the start screen, and its alias pool was never laid out. In every run, the lists in flight at the removal held the same three compute programs (`9146291b38ea9ce1`, `764ca63daec9c616`, `87bf9e3f2bf2f052`) beside the indirect mesh draws (`f0c7efd2aceb2aaa` with pixel `7d85c9cab3c80721`, and others).
- The switches suggested on upstream #1362 for the Arc B580 were checked against this source. `LARP_ALLOCATOR_PER_LIST`, `LARP_LIST_CUT`, `LARP_COMMAND_MEMORY` and `LARP_MESH_REST` do not exist in 0.7.0. `LARP_ASYNC_COMPUTE` is already off (the launcher's `asyncCompute` is false).

### Arc B390 fixes from test runs (2026-12-13)
- **Whole buffers on Intel** (`LARP_WINE_NO_SPARSE` defaults to on for vendor `0x8086`): the title's indirect mesh draws faulted (DRED page faults at `0x8000'0xxx'x000`, in no allocation) in the first cutscene of every run, in a different mesh program each time (`9f1f95875944d82a`, `94d3b7adff156e18`). With streamed geometry and ray tracing's memory made whole, the cutscene and the gameplay after it ran for 8+ minutes. This costs about 1 GB of memory at once. `LARP_WINE_NO_SPARSE=0` keeps reserved buffers.
- **Mesh programs kept within the 32 KiB output cap** (`LARP_MESH_OUTPUT_CAP`, on unless `0`; a shader cache key switch). The translator lowered a mesh program's maxima to its lane count when its outputs passed D3D12's 32 KiB, and let any still past the cap through ("drivers take them; refuse them here if one hangs"). The Arc B390 faults in its own memory while drawing meshes. A scan of its shader cache found 57 of 5,966 mesh programs past the cap: 128 vertices of 65 to 69 scalars, 33,280 to 35,328 bytes. Their maxima now come down by 32 until they fit, the vertices first (128 to 96 for all 57). Lanes past the maximum write nothing, and primitives naming their vertices are culled by the guards already there. A meshlet of more than 96 vertices in one of these programs loses its last triangles.
- **The Intel fixes are held by tests** (`crates/larp-gpu/src/coreultra.rs`). The Intel defaults of the runtime fixes (`LARP_TEXTURE_SYNC_AFTER`, `LARP_KEEP_TEXTURE_HEAPS`, `LARP_ALLOCATOR_GRACE`, `LARP_RETIRE_LAG`) come from one place, `intel_switch` and `intel_count`, and `FIXES` lists every runtime fix. Tests fail when a fix loses its Intel default or leaves the warm manifest's runtime-only list. On an Intel host the log says at start which fixes hold. The barrier widening is a pure function now (`widened_sync_after`), tested so that no entry leaves a barrier with SyncAfter NONE while it stays in a layout. The mesh output cap is one function, `container::maxima_within_cap`, shared by the translator and tests: the Arc B390's 65 to 69 scalar programs come down to 96 vertices, and programs within the cap keep their maxima. `LARP_MESH_OUTPUT_CAP` stays a shader cache key switch, which is also tested. The helper (2.12) heals the laptop's settings at every start; see `scripts/core-ultra/README.md`.
- **Arc B390 crash, tested on the laptop (2026-12-14, build 84556f6, driver 32.0.101.9261).** Five runs with lazy pipelines (`LARP_LAZY_PIPELINES=1`, startup about a minute instead of the hold on all 88,600 listed pipelines). All five removed the device 45 s to 2.5 min into the opening cutscene, with ray tracing off. Capping mesh outputs at 32 KiB did not stop it. Neither did the title's TAAU in place of XeSS, nor `LARP_SKIP_PIPELINES=b5c15e48df879c61`. DRED with program markers (`LARP_D3D12_DRED=1`) named the program in flight: an indirect mesh draw `[mesh b5c15e48df879c61, pixel 8fb9fd320fe205bc]`, and with that one skipped, `[mesh 9f1f95875944d82a, pixel f710ed8f1038035e]`. Both belong to the same pass, whose list starts with `[mesh f0c7efd2aceb2aaa]` and computes `9146291b38ea9ce1`, `764ca63daec9c616` and `87bf9e3f2bf2f052`, then runs runs of indirect mesh draws (also `b471c603c04c8ed9`, `f25c5ab5336df711`, `75dd8eca48991f6f`, `94d3b7adff156e18`, `824dc1956e7e38b6`). That list stood at the removal of every crash in the log since 2026-12-12. The page fault is always at 0x8000_0640_0000 to 0x8000_164c_0000, in no allocation, and the view heap was 1,000,000 slots (`0x3d09000` bytes at 64 a slot). An Arc B580 reports the same removal upstream (#1362). The dark interiors are the title's ray-traced lighting (screen probes, irradiance cache) with `LARP_RT=off`.
- **Negated branch conditions: not folded after all.** Upstream's fold (7e28100, #1158) was taken in and taken out again before release. It changes the code of most programs. The Arc B390's driver then compiles all 88,600 listed pipelines again, about 250 a minute with the debug layer on, while the title waits on its loading screen. Without the fold, only the 57 capped mesh programs change, and the driver's cache keeps the rest.
- **SyncAfter NONE widened where every texture barrier is recorded (Intel)** (`LARP_TEXTURE_SYNC_AFTER`, fixes the change below). The first version changed the title's entries in `Read::texture`, which never met one: no startup line, and error 1417 still came 548 times in the next debug-layer run. It now also hit a 66x66, a 32x32, five 20x13, a 256x64 and two 192x108 texture as well as the depth texture. The widening now runs in `record`, the one place that hands texture barriers to `Barrier`, so it covers the title's entries and the layer's own brackets. An entry into UNDEFINED with SyncAfter NONE now keeps its layout before, and its discard flag is cleared, so that a later use finds it in a layout. An entry from and into UNDEFINED is left as it is.
- **The title's texture barriers with SyncAfter NONE are passed with SyncAfter ALL (Intel)** (`LARP_TEXTURE_SYNC_AFTER`). A run with the D3D12 debug layer and GPU-based validation (Agility SDK 1.620.2's `d3d12SDKLayers.dll`, from the pinned package by `.github/workflows/agility-layers.yml`) reported error 1417 on the 3840x2400 D32S8 depth texture, subresources 0 and 1: it "cannot be accessed after a previous barrier specifies D3D12_BARRIER_SYNC_NONE as SyncAfter in the same ExecuteCommandLists scope". Such an entry is now passed waiting for everything after it, with access COMMON. Its layout is kept, and an entry into UNDEFINED is left as it is. GPU-based validation also reported a UAV format class mismatch: compute `95988cc1e16f1d89` stores float through a UINT descriptor (heap indices 739095 and 739130). That one is a translation matter and is not changed here. `LARP_D3D12_DEBUG` and the Intel switches are runtime-only in the warm manifest's identity.
- **Texture heaps kept, and retired objects held 32 submissions longer (Intel)** (`LARP_KEEP_TEXTURE_HEAPS`, `LARP_RETIRE_LAG`). The allocator grace did not stop the fault: run 8 took it 35 s into the cutscene at `0x8000'0bfb'f000`, again the last 4 KiB page of a 64 KiB block. The startup probe shows that the layer's buffers are at `0xffffb802'0009'0000`, far from that range, and DRED tracks no texture's address. On a 64 KiB tile, the smallest levels of a texture lie in the last 4 KiB, which is what a distant object samples. The likeliest reading is a texture sampled after its memory was let go: NVIDIA and AMD keep freed pages mapped for a while, and Intel unmaps them at once. On Intel, a heap of the texture pools that empties is now kept for the next textures (a patch to D3D12 Memory Allocator's `BlockVector::Free`), and `host::retire` waits 32 more submissions, as the sweep's objects already wait 64. The probe also logs a heap that may hold textures (`any_heap`).
- **Command allocators reset only after the submissions before them (Intel)** (`LARP_ALLOCATOR_GRACE`, default on for vendor `0x8086`). The Arc B390's page faults sit in the last 4 KiB page of a 64 KiB block in every run (`0x8000'0640'f000`, `…889f000`, `…a09f000`, `…dbaf000`, `…980f000`, `…80cf000`). No allocation of D3D12's is there, and a different mesh program is in flight each run. That is where the driver keeps a block's dynamic state, from the top down, in memory a command allocator owns. An allocator whose last lease comes back now waits until the submission after the current one has finished before its `Reset`. A startup line (`host GPU addresses (diagnostics)`) logs where the driver puts each kind of the layer's memory, so the next fault can be placed.
- The indirect mesh clamp below is now off by default (`LARP_CLAMP_MESH=1` turns it on). With it on, the fault came 15 s into play, after the clamp's dispatch. The title's mesh executions are one record each with no count buffer, and the barrier after each clamp kept the 250 or so executions in a list from overlapping.
- **Indirect mesh executions clamped on Intel** (`LARP_CLAMP_MESH`, default on for vendor `0x8086`): 0.7.0 runs the argument clamp (`indirect.rs`) only for split dispatches, guarded lighting dispatches and rectangles. The title's indirect mesh draws therefore went to the driver as the title made them, with its count buffer. The fault reads like what the clamp was written for: "its meshlets would read through the garbage beside it, past every buffer". Mesh records now go through the clamp, where a record over 65,535 groups runs empty and the list's budget applies. The clamp also writes `min(max, count)` after the records, and the execution reads that count, never the title's. With `LARP_HEAP_FIRST_LANE`, `LARP_COHERENT_VIEWS` and whole buffers, the fault still came about 30 s into the cutscene (`0x80000889f000`).
- Helper 2.10: about 2.5 times faster start-screen pipeline making (8 workers with 17.5 GB free: 26 min for the rebuild, not about an hour).
- **Next try for the indirect mesh fault (helper 2.9):** `LARP_HEAP_FIRST_LANE=1` and `LARP_COHERENT_VIEWS=1` on Intel. These are two of the translator's forms for AMD's driver, and VODKA turns them on for AMD only. The first reads a pixel program's uniform descriptor index from the first lane before its clamp, after AMD's compiler made addresses outside the view heap and lost the device. The second makes the views of compute programs that hand data between threads over group barriers globally coherent. Changing either re-translates shaders once.
- **Release builds say each dropped draw's pipeline once:** `pipeline::say_drop`. The "1 without a host pipeline" a frame was unnamed in release builds, because `note_drop` and `make::missing` were diagnostics only.
- **Still open: the indirect mesh fault.** The run with whole buffers played the first cutscene, then faulted after about 12 minutes of gameplay, the same way (`9f1f95875944d82a`, `0x80000dbaf000`). With `LARP_MESH_EXACT=0` and reserved buffers, the run faulted about 27 s into the cutscene (`0x80000a09f000`); changing that switch re-translated about 27,000 pipelines, about 64 minutes on this laptop. So declared mesh maxima do not avoid the fault, and whole buffers delay it. `indirect.rs` already empties all-ones mesh records. A stale record that a skipped producer leaves behind would read past every buffer, as the fault reads. On this laptop every frame drops one draw with no host pipeline and about 15 indirect executions over unbuilt structures. Both are candidates; neither is confirmed.
- **Ray tracing off in the laptop profile:** with `LARP_RT=hardware`, the GPU hung at the world's first frames (a compute dispatch with no page fault), with or without `LARP_DROP_UNBUILT_RT`. Rooms are darker without it.
- Laptop profile: depth of field, motion blur and heat haze off. Each smeared the picture at 12–20 fps.
- Measured on battery (GPU time a frame, `LARP_CARD_TIMES`): 86.5 ms at 1280x800 without replacements; 67.5 ms with the shader replacements back on; 45–50 ms at 960x608 in the same cutscene; about 77 ms in gameplay at 960x608 with full DRED and timing on.
- `VODKA-CoreUltra.exe` 2.8: the picture follows the power source at each start (`[Tuning] BatteryMode=performance`, `PluggedMode=quality`, sharpening 0.5 / 0.3, written into `settings.ini`, because the launcher removes the settings' variables). `LeanEffects=1` turns off depth of field, motion blur and heat haze. `LARP_WINE_NO_SPARSE=1` is set on hybrid laptop chips. `[Tuning] Env=` passes extra `LARP_` switches for test runs. The battery prompt is gone.

### Carried onto 0.7.0
- 0.7.0 has its own guard for dispatches over unbuilt ray-tracing structures (`LARP_DROP_UNBUILT_RT`), on for Radeon only. This build keeps that guard and turns it on for Intel (vendor `0x8086`) too. `LARP_RT_UNBUILT=skip|run` still works. The adapter's vendor now comes from 0.7.0's adapter selection.
- The launcher keeps 0.7.0's Shader preparation and GPU crash details settings beside Texture Sharpness and CPU Core Placement. The new option labels (Matched, Strong, P-cores only, Windows decides) are translated into the 12 languages, as 0.7.0's localization test asks. PC Setup keeps 0.7.0's Radeon line beside the Intel Arc advice.
- Laptop profile on integrated Arc: FSR Quality with RCAS sharpening 0.3, and frame generation off, which matches `VODKA-CoreUltra.exe`. PC Setup now explains that Ultra Performance renders a third of the output width.

## 0.6.3 + Intel Core Ultra patches (modified version, 2026-12-12)

> **Modified, unofficial build of VODKA 0.6.3**, marked as GPLv3 §5(a) asks: changes for Intel Core Ultra hybrid laptops (Panther Lake: Core Ultra X9 388H, X7 358H and their siblings; also Arrow Lake H and Meteor Lake U). Not released by skuza. No shader or pipeline blob is invalidated; the first launch of a rebuilt `vodka.exe` rebuilds the warm pipeline manifest once (as any new build does), then launches are fast again. `LARP_CORES`, `LARP_CORES_MIN`, `LARP_THIN_THREADS` and `LARP_SPIN_MARGIN_US` are runtime-only for the manifest, so changing them never costs a warm start.

### Thread placement on hybrid laptop chips
- **The game now uses the E-cores too (`LARP_CORES=fast`, the default):** Upstream binds every title thread and the layer's frame threads to the cores of the highest efficiency class only, which on a Core Ultra X9 388H is **4 P-cores for the whole game** while 8 Darkmont E-cores on the same ring and L3 sat idle. Where the fastest cores have fewer than 8 processors (`LARP_CORES_MIN`), every core under the same L3 now joins them: **4 P + 8 E = 12 cores** on the 388H. The 4 LP E-cores (low-power island, no L3) stay out. Hosts with 8+ fastest-class processors (6C/12T, 8 P-core desktops, X3D CCD selection) are unchanged.
- **Background work on the low-power island:** 0.6.0's background offload (`LARP_BG_ECORES`, decompression and in-world pipeline compiles) takes the processors outside the bound cores. With the 4 P + 8 E cores bound on a 388H, that is its 4 LP E-cores, which sat idle; elsewhere it is unchanged.
- **`LARP_CORES=fastest`** keeps upstream's behaviour (fastest cores alone, background work on the other classes).
- **Command-list translators sized by the cores off the low-power island** (`larp-gpu` `list/thin.rs`): 6 instead of 8 on a 388H, following the existing half-the-cores rule; unchanged on hosts without an island.
- Topology logic lives in `crates/larp-core/src/cpu.rs` (pure, unit-tested; shared with the launcher).

### Integrated GPUs (Intel Arc B390)
- **Fixed texture streaming budget collapsing on integrated GPUs:** the pager sized its streaming categories from `DedicatedVideoMemory`, which an Intel iGPU reports as its 128 MB firmware carve-out, cutting the title's categories to ~42 MB. UMA adapters (D3D12 `ARCHITECTURE1.UMA`) now count the system memory shared with them (`Host::adapter_memory`, `Host::integrated`).

### Look-preserving laptop profile
- **Launcher → Apply Laptop Profile** (Upscaling callout and PC Setup): from the GPU, installed memory and the primary screen's mode, keeps the look (Series S detail, hardware RT, 100 % draw distance / crowds / traffic, full textures with 32 GB of memory) and runs steadily on an Arc B390: output matched to 16:10 screens (1920×1200), XeSS Quality, XeSS FG 2× on a 30 fps base (a locked 60 on 60/120/240 Hz), Reflex off. NVIDIA laptops get the 16:10 output and texture sharpness on top of Apply Best RTX Setup. Logic in `launcher/src/laptopProfile.ts` (pure, tested).
- **Settings → Upscaling → Texture Sharpness with Upscaler** (`mipBiasMode`: off / matched = `LARP_MIP_BIAS=auto-soft` / strong = `auto`): textures keep the output resolution's detail while XeSS/FSR/DLSS render below it. The layer already had this, off by default; the launcher now offers it by name.
- **`LARP_MIP_BIAS` is runtime-only for the warm manifest:** it touches only descriptor-heap samplers, never a root signature's static samplers, so changing it never costs a warm start.
- **PC Setup:** integrated GPUs keep full textures from 28 GB of installed memory (`recommended_integrated_preset(ram_gb)`).
- The launcher reads the primary display's mode (`EnumDisplaySettingsW`) and installed memory.
- **`Start-VODKA-CoreUltra.ps1 -ApplyLaptopProfile`** brings the same profile to unpatched binaries (settings.ini and launcher-config.json, each backed up; the JSON is edited in place, value by value).
- The manual GitHub build workflow defaults to `-TargetCpu pantherlake`.
- **`VODKA-CoreUltra.exe`** (`scripts/core-ultra/exe/`, plain C without a C runtime, built with LLVM by `build.sh`): starts `vodka-launcher.exe` suspended, sets its affinity to the P- and E-cores before it runs, sets `LARP_CORES=free` / `LARP_THIN_THREADS`, offers the laptop profile once (through the script, `-NoStart -LogPath`), warns on battery; finds VODKA when kept elsewhere (its folder, the remembered one in `VODKA-CoreUltra.ini`, the folders around it, Downloads / Desktop / Documents / Games, else a file picker; only a folder with both `vodka-launcher.exe` and `vodka.exe` counts); `--info`, `--setup`, `--no-profile`, `--find`. Topology rules shared with `cpu.rs` in `topology.h`, tested by `topology_test.c`.
- The script's laptop profile also sets **`streamBudget`** for integrated Arc on unpatched binaries (8192 MB with 32 GB of memory, else a sixth of RAM), which sidesteps upstream's 128 MB "dedicated memory" streaming collapse.

### Arc B390 stability (GPU reset after the loading screen)
- **Laptop profile, Arc stability update:** `asyncCompute` and `useMfgUnlocker` off and `hdr = off` on integrated Arc. Async compute runs part of the frame on a second GPU queue with cross-queue fence waits; it is tuned and benchmarked on NVIDIA. The profile marker is now `VODKA-CoreUltra.profile-v2`, so a laptop that took the first profile is offered the update once.
- **`VODKA-CoreUltra.exe` reads VODKA's `crashes.log`** at each start. After an unseen GPU reset (`0x887A0005` / `0x887A0006` / `0x887A0007` in its newest entry), it offers the next step that has not been taken. First comes Windows' GPU timeout, raised from 2 s to 10 s (`TdrDelay`) and 20 s (`TdrDdiDelay`); this needs administrator approval and then a restart. Then stability level 1 (`LARP_ONE_QUEUE=1`), then level 2 (XeSS Balanced, textures one level down). The next run sets `LARP_D3D12_DRED=hw` so the reset's report names where the GPU stood. New switches: `--gpu-timeout`, `--undo-gpu-timeout`, `--restore`. The script gains `-FixGpuTimeout` and `-Stability 0|1|2`. Both work with VODKA 0.5.5 and 0.6.x: the switches it sets are not among the launcher's managed `LARP_` keys.

### Diagnosing the Arc B390's device removal
- **DRED data on every removal path:** when the device is gone before a submission's prelude gets a list (`no host list for the submission prelude`), the failure now carries `removal_data`: the page fault address and the allocations around it, plus the breadcrumbs. Before, this path exited with no report, even with `LARP_D3D12_DRED` set.
- **`rt: "off"` is kept by the launcher** and passed on as `LARP_RT=off` (rays trace against an empty TLAS, with no BVH builds). Upstream 0.6.3 migrates it to `hardware`. This makes it possible to tell whether a GPU faults in ray tracing.

### Ray tracing over unbuilt structures (`LARP_RT_UNBUILT`)
- **`LARP_RT_UNBUILT=skip`** stops the title's programs whose walks read console ray-tracing structures that nothing builds from being dispatched (`rt.rs`, `draw.rs`). Upstream warns and runs them. On the Core Ultra X9 388H's Arc B390, the GPU hung for good (`0x887A0006`) about half a second after six of them first ran, at the world's first frames. That happened with frame generation off, the replacement shaders off and one host queue. The default stays upstream's (`run`). `VODKA-CoreUltra.exe` sets `skip` on hybrid laptop chips, and the setting counts as runtime-only for the warm manifest.

### Unbuilt ray-tracing structures dropped on Intel and Radeon (`LARP_DROP_UNBUILT_RT`, from 0.7.0)
- **Backported from VODKA 0.7.0** (vodka-rdna 48c2cb4, SousaTrashBin 747eec1): a dispatch that traces a top level in the title's structure memory that has not been built yet is dropped. Before, it was bound to an empty TLAS. Programs that walk the console's structures, which nothing builds, are dropped too. Upstream enables this for Radeon only, where `Primary_GatherVBuffer_WithFar` (3592426e3e9142d8) "never ends" on an empty top level. This build also enables it for Intel (vendor `0x8086`), because a full DRED report from the Arc B390 (2026-12-13, `LARP_RT=off`) showed the GPU stopped inside the same barrier span. That span holds 3592426e3e9142d8 and `ScreenProbes_TraceRays_..._WithFar` (f22a76fcb967ee59), and the stuck command was dispatch 741447eb077ae6d3. NVIDIA keeps the empty-TLAS fallback.
- `LARP_DROP_UNBUILT_RT=1|0` decides. Otherwise this fork's `LARP_RT_UNBUILT=skip|run` decides, and otherwise the GPU vendor does. The log says which applies. Runtime-only for the warm manifest.
- `VODKA-CoreUltra.exe` 2.5 sets `LARP_DROP_UNBUILT_RT=1` on hybrid laptop chips. A stock VODKA 0.7.0 then gets the guard on an Arc too.

### Memory check (VODKA-CoreUltra.exe 2.3)
- Before every start, the exe writes a memory report to `logs\coreultra.log` in VODKA's data folder. It records RAM in use, the commit limit and how much is free, the `PagingFiles` setting, free space on the system drive, `TdrDelay` and the 8 programs using the most memory (summed by program name). When other programs hold over 9 GB of RAM, it names them and offers to check again. On 2026-12-12, two runs crashed in FSR frame generation at 96–99 % memory, while VODKA's own GPU memory stayed at about 2 GB.
- The frame generation offer now also comes when a page file change is pending, and the page file needs 24 GB free on the system drive instead of 40 GB.

### Memory and crash checks (VODKA-CoreUltra.exe 2.2)
- **Memory on hybrid laptop chips:** `LARP_PRELOAD_NO_DEPTH=drawn` and `LARP_PIPELINE_WORKERS=4`, unless already set. On a Core Ultra X9 388H with 32 GB, a first load made 95,636 pipelines and kept 12,699 in memory. Memory reached 99 % and FSR frame generation then failed (`0xC0000005` reading `0x0`).
- **Page file:** after any crash, if Windows' commit limit is under RAM + 16 GB, the exe offers a 16–32 GB page file on the system drive. This needs administrator approval and a restart, and only happens when 40 GB is free there. `--pagefile` and `--undo-pagefile` do the same by hand.
- **Crash kinds:** the crash check now tells GPU resets apart from faults inside FSR's or XeSS's frame generation. After the latter, it offers to turn frame generation off (`--fg-off`, `--fg-on`; script `-FrameGeneration Off`).

### Frame pacing
- **`LARP_SPIN_MARGIN_US`** (0 to 4000, default 1500 unchanged): optional smaller spin tail for laptops where the CPU and iGPU share one power budget.

### Launcher
- **CPU detection:** processor name, P / E / LP E core counts and the threads the game runs on, shown in the Play facts bar (`Core Ultra X9 388H · 4P + 8E + 4LP`).
- **Settings → Advanced → CPU Core Placement:** Auto (P + E on hybrid laptops) / P-cores only / Windows decides (`LARP_CORES`).
- **Intel Arc:** integrated Arc shows its shared memory instead of "0 GB VRAM"; **Apply Intel Arc Setup** (XeSS SR Balanced on iGPU / Quality on cards, XeSS FG 2×, Reflex off) replaces the FSR suggestion on Arc; PC Setup recommends Series S + Texture Detail −1 for integrated GPUs.
- **PC Setup → Processor cores** (which cores the game runs on) and **Laptop power** (on battery warning; Best performance power mode check with one-click fix).
- **`build-release.ps1 -TargetCpu pantherlake`** (also `arrowlake`, `lunarlake`, `meteorlake`, `native`) for personal builds tuned to one chip. Default stays `x86-64-v3`.
- **`scripts/core-ultra/Start-VODKA-CoreUltra.ps1`**: gives unpatched binaries the same core placement (launcher started on the P + E cores with `LARP_CORES=free`), plus power-mode and Intel Arc settings helpers.

## 0.7.1 - Particle fix, Linux launcher, shader preparation and stability

### Startup, streaming and audio
- Keep the previous complete texture visible if an in-place detail change runs out of GPU memory or fails to load every requested array slice. A complete later read can restore missing levels.
- Show a launcher hint when repeated zero-filled archive reads precede the matching game crash. Thanks to [sabir00311](https://github.com/skuza-oss/vodka/issues/1346) for the bridge report.
- Reject inconsistent or oversized save reads before returning data to the game. Thanks to [borxR](https://github.com/skuza-oss/vodka/pull/1324).
- Show the missing DLL and function in the launcher when a fatal import error stops Play. Thanks to [YCX81](https://github.com/skuza-oss/vodka/pull/1327).
- Stop before gameplay if Direct3D 12 initialization fails. The launcher reports the device error and distinguishes missing enhanced barriers from a failed capability query.
- Preserve the untouched end of an archive read when a verified retry returns fewer bytes than the failed decode.
- Reserve space for early game allocations on Windows and release it on demand. If Windows denies access to NVIDIA's model cache, skip Streamline initialization and keep DLSS upscaling available. Thanks to [DriifterSelf](https://github.com/larpcity/larp/pull/736) and timorjay (#979).
- Count uncompressed file reads against the streaming memory limit. Reuse bounded scratch buffers and command storage between requests. Thanks to [eyyun](https://github.com/larpcity/larp/pull/1544), [suicidal](https://github.com/larpcity/larp/pull/1984) and [erdtreefaithful](https://github.com/larpcity/larp/pull/339).
- Avoid dropping texture detail while the streaming pool is growing to meet demand. Read back only uploaded texture levels and slices, including when textures move. Skip optional cache cleanup when a streaming worker is busy. Thanks to Ki4o112 (#1199, #962).
- Keep audio decode commands in order, handle overlapping audio buffers and prevent invalid samples from contaminating reverb. Thanks to [JonasGMorsch](https://github.com/larpcity/larp/pull/3858) and [liam-mcelhaney122](https://github.com/larpcity/larp/pull/5132). Crackling on some SMT systems remains under investigation.

### Frame pacing and shader preparation
- Use the same graphics settings for Balanced shader preparation and Play when identifying warm pipelines.
- Keep offline WARP shader validation on the software device when loading draw history and cached shaders.
- Fix a compiler error in two replacement shaders on versions of DXC that reserve the name `matrix`. Thanks to [CreativeNa](https://github.com/skuza-oss/vodka/issues/1323) and [phantrieu2006-blip](https://github.com/skuza-oss/vodka/pull/1343).
- Keep separate lists of warm pipelines for up to eight configurations that share a cache. Switching back to a previous configuration can reuse its list. Thanks to [wh0am-i](https://github.com/skuza-oss/vodka/pull/1314).
- Keep translated shaders usable when the disk cache cannot save them. Prepare Shaders reports incomplete writes, and gameplay keeps the bytecode in memory until a matching copy is available on disk. Thanks to [@frizzynero](https://github.com/nerofrizzy) for the in-memory fallback in [Whiskey v0.1.1](https://github.com/nerofrizzy/Whiskey/releases/tag/v0.1.1).
- On NVIDIA GPUs under Windows, check for cold driver shader cache pages sooner when startup runs low on physical RAM. This leaves the cache files on disk intact.
- Resume preloading graphics pipelines when memory recovers so a brief dip in available RAM no longer pushes all remaining work into gameplay.
- Add [opt-in Frame Warp experiments](docs/frame-warp.md) for camera prediction, screen edges and DLSS frame generation. Frame Warp remains disabled by default. Thanks to [tomk134](https://github.com/tomk134/vodka-fw/tree/02792df2492a711c77b4903384f251dcb30741f6).
- Check for fragmented texture heaps sooner when the GPU approaches its placement limit. Thanks to Arkenoz (#1008).
- Preserve shader precision through divisions and their inputs when computing positions, depth or checks for nonfinite values. Adapted from Arkenoz (#1141).
- Skip redundant zero checks when scaling integer color channels in shaders. Thanks to Arkenoz for identifying the cost of these checks (#1065).
- Reuse buffer address limits across shader reads while keeping bounds checks on each offset.
- Keep the shader scan progress moving while workers process a full queue. Resume discovery when memory recovers, even if a busy driver has yet to finish a pipeline.
- Let rendering workers keep reading existing buffers while another worker allocates a new one. Recheck memory ownership before sharing it and keep alternate views alive while they are in use.
- Let shader workers resume as memory recovers even if other workers are still inside the driver. Report which pipelines are still pending during a long startup. Thanks to hodenbaer (#1201).
- Keep shader preparation controls and errors visible during setup. Check the shader cache subfolder before starting and flag empty scans or a completely failed pipeline pass as incomplete.
- Keep an explicit 40 FPS cap when the game requests a 60 Hz interval at startup or after a display change. Thanks to Anon0ne (#1073, #1023).
- Reset FSR history on the next successful frame after a missed upscale. Discard stale frame generation inputs when recording stops or a command list is reused. Thanks to ilovetoscam (#1143).
- Show when low available RAM or Windows commit capacity limits compilation workers during startup and shader preparation. The limit lifts as memory recovers (#1195).
- Preserve pipeline history after an interrupted write. Reuse warm pipelines when changing resource placement or command recording options. Thanks to Shweepsi (#1188), ilovetoscam (#1097) and mihalij (LarpCity #6192).
- Allow troubleshooting GPU copy allocations with `LARP_COPY_SLAB=0`. The default stays enabled. Thanks to [VGLALALA](https://github.com/skuza-oss/vodka/pull/1634).

### Controls and launcher
- Keep R and Ctrl separate when the Standard on-foot layout temporarily hides reload. The interaction prompt follows your existing binding. No binding reset is needed.
- Use the displayed keyboard buttons on the vehicle radial wheel without triggering lean or handbrake shortcuts.
- Clear scripted trigger pressure and unread keyboard and mouse taps after a brief focus loss, including when the game regains focus between input polls.
- Disable automatic on-foot layout changes in Controls or F10 if your custom bindings already account for the game's pad layout. Vehicle controls remain independent. Preserve quick map clicks when mouse messages arrive late. Thanks to hodenbaer (#1201, #1202, #218).
- Return control after closing F10 even if stick drift or an unrelated held key prevents neutral input. Keep blocking the closing press until release. Thanks to oVolkra (#1118) and chooranBaba (#1078).
- Release mouse buttons when the window misses a button-up event. Show the direct A binding before the sprint shortcut on shared prompts. Thanks to Kal0s-design (#1125) and the reporter of #1137.
- Edit the bindings Play actually uses, preserve Focus when saving older layouts and detect external edits before overwriting them. Thanks to Shweepsi (#1110, #1180).
- Wait for GPU detection when selecting an automatic frame generator. Correct unavailable multipliers and improve translated setup, shader and update messages. Thanks to Shweepsi (#1187, #1181, #1131).

### Radeon
- Add an opt-in check for five pixel shaders linked to Radeon device hangs. Set `LARP_KILLS_GO_ON=rdna-exclusions` to let discarded pixels exit early in those shaders. Thanks to [VGLALALA](https://github.com/VGLALALA/vodka-rdna/pull/63). Hardware validation is pending.
- Skip the car glass shader on RX 6000 during preparation and play to avoid a reported driver hang near the end of startup. Car windows may appear dark or flicker on affected cards. Selected RX 7000 cards keep the shader. Thanks to [VGLALALA and the vodka-rdna contributors](https://github.com/VGLALALA/vodka-rdna/releases/tag/v1.3.0).
- Apply the RDNA 3 shader defaults to the Radeon RX 7600M XT, whose device ID falls inside the older RDNA 2 range.
- Use more conservative lighting math on Radeon while keeping v0.7.0's default optimization passes on RX 9000 devices with IDs `7550` and `7590`. Use `LARP_AMD_FAST_FP=0` to force conservative math on those cards. Thanks to [VGLALALA](https://github.com/VGLALALA/vodka-rdna/pull/76) for identifying the device-specific behavior.
- Adjust shadow classification, animated geometry and ray-tracing updates. Adapted from [larp-amd via vodka-rdna](https://github.com/VGLALALA/vodka-rdna/commit/6b35050b130eefdf4b68892ef5d2a2736d383bab) and [LeagueRaINi's work](https://github.com/iceboerg00/larp-amd/pull/1026).
- Keep buffer views available while the GPU can still read them. Check buffer types and strides before loading data. Thanks to [lemonteaau](https://github.com/iceboerg00/larp-amd/pull/209) and [vodka-rdna](https://github.com/VGLALALA/vodka-rdna/commit/1d86ea3ea2bd69f633267c6d9b104220730f236f).
- Use per-lane resource selection in one shader on RDNA 2 to avoid a reported driver crash. Adapted from [Clancy](https://github.com/ka1qux/clancy-larp/tree/d2050385f5f13f4beded0bcc384a51bb8c446dd9).
- Add a facial animation shader for compatible Radeon Wave64 devices on Proton and Wine. Thanks to [iws322112](https://github.com/larpcity/larp/pull/183), [lanjak](https://github.com/larpcity/larp/pull/5459), [lucasreis1](https://github.com/VGLALALA/vodka-rdna/pull/51) and m0rsec for the matching source and RX 7900 GRE test (#1192). These Radeon changes still need hardware verification in VODKA.

### CPU and rendering
- Keep particle emitters matched to their own textures and positions on 32-lane GPUs by pairing single-wave compute shaders that update multiple group-memory counters in order, eliminating intermittent blinking and wrong-textured particle cards (such as flashing smoke plumes).
- Avoid a possible GPU hang when two halves of a compute wave reach different numbers of barriers in a loop. Keep the existing decal replacement available when those lanes cannot run together. Thanks to [brunofgmag](https://github.com/larpcity/larp/pull/4326), [lysergia25](https://github.com/larpcity/larp/pull/6131), [christopear](https://github.com/larpcity/larp/pull/6131#pullrequestreview-6313566458) and [Yahiake](https://github.com/larpcity/larp/pull/6509). This translator change refreshes the CPU shader cache once.
- Correct the layout of 3D textures that span multiple depth blocks, including cloud textures. Match the depth of each streamed mip level to its source. Thanks to [oVolkra](https://github.com/skuza-oss/vodka/pull/991) for the layout fix.
- Keep an existing complete 3D texture visible when a streaming request leaves part of its replacement unwritten.
- Keep submissions together when the game needs to read a texture back from the GPU. This targets exposure flashes. Thanks to CUWF (#1048).
- Preserve broader GPU memory access when combining barriers. Thanks to Adham (@DoMaBOY, #1320).
- Stop padded fog tiles from taking slots needed by visible tiles. Thanks to [geektechniquestudios](https://github.com/larpcity/larp/pull/2998) and [rinsrevenge](https://github.com/skuza-oss/vodka/pull/404).
- Add an opt-in test for sun-shadow tile flags with `LARP_SUN_TILE_PACK=1`. Thanks to [@frizzynero](https://github.com/nerofrizzy) for the packing correction in [Whiskey v0.1.1](https://github.com/nerofrizzy/Whiskey/releases/tag/v0.1.1). It remains off by default pending visual checks.
- Batch checks for overlapping memory writes and reuse command list storage during submission. Thanks to victorportelada for the batching idea (#1019).
- Size ray-tracing geometry for a full rebuild if an update no longer fits the previous layout. Recheck that the backing memory is available before building.
- Skip redundant buffer descriptor checks while keeping later writes visible. Batch adjacent reads of table constants when a single range check covers them safely. Adapted from [larp-amd](https://github.com/iceboerg00/larp-amd/commit/9fc9808c00c3ed28ab7eeccb53e10101b77e18b3), larp-amd-refined and [SnakeD's work](https://github.com/larpcity/larp/pull/5409).
- Combine repeated GPU checksum work without expanding the ranges copied back to memory. Release idle buffer copies in batches and reuse matching pipeline keys at startup. Thanks to [Xyzstk](https://github.com/larpcity/larp/pull/3392), [ExzoTikStyle](https://github.com/larpcity/larp/pull/6291), ZerefDragnee1l and [mlmarcus](https://github.com/larpcity/larp/pull/2905).
- Allow rendering workers to look up existing memory windows concurrently. Creation and invalidation stay serialized. Adapted from [Jardiim's work in Clancy](https://github.com/ka1qux/clancy-larp/commit/b51bd24aae2f928233ba80d99d30b49026e88532).
- Extend the optional direct-upload paths to the first write on supported hardware. Keep queued uploads when a copy is pending or the GPU cannot map the buffer. Adapted from Clancy's [buffer](https://github.com/ka1qux/clancy-larp/commit/b7352bf0) and [heap](https://github.com/ka1qux/clancy-larp/commit/25f21397) changes.
- Full and Balanced shader preparation now check the replacements selected for gameplay, including screen-effect settings. The original translations stay cached.
- Add two opt-in CPU settings for testing. `LARP_RECORD_PRIORITY=1` raises the priority of threads during render recording within the existing title priority cap. `LARP_TEXTURE_AT_CACHE=1` lets each worker reuse recent texture lookups. Both default to off. Thanks to [ka1qux](https://github.com/ka1qux/clancy-larp/commit/9be9ccfce900fce2cf2a6fd839461632db4b7141) and [Bud-Open](https://github.com/larpcity/larp/pull/1279).

### Water reflections
- Keep full-resolution coordinates when sampling previous water reflections and split large full-resolution dispatches at the GPU group limit. Thanks to PoolBoyVI for the history correction (#1285).
- Keep the scene color used by water separate from other render targets when the GPU memory budget allows. This targets colored dots near waterlines. Thanks to [Clancy](https://github.com/ka1qux/clancy-larp/commit/adae0edb2aa023db6ed8b7077fefecb594787cb6).
- Prepare the game's reactive mask for DLSS and restore its original state after upscaling or Ray Reconstruction. Adapted from [ZerefDragnee1l's work](https://github.com/larpcity/larp/pull/1558). Shimmer in bright nighttime reflections remains under investigation.
- Check the game's invalid-ray flag before using fallback colors and prevent overlapping writes in the full-resolution water pass. This targets bright fringes near water at night. Thanks to TibixDev ([larp-amd #720](https://github.com/iceboerg00/larp-amd/pull/720)).
- Correct the full-resolution water dispatch and tile coordinates at Ultra global illumination, and restore finite reflection ranges for the supported 1.0.2.1 build. Thanks to aqu1nex (#533), Nerr and sov87.
- Keep your shader cache. Shader translations rebuild once after this update. Compatible driver pipeline blobs can still be reused.

### Linux
- Launch from an x86-64 Linux desktop with a dedicated portable archive. Select Proton or Wine, configure graphics, check the installation, install the verified shader compiler and export recent logs. The game runtime still runs through Proton or Wine. Linux gameplay compatibility varies by GPU and driver.
- Prepare shaders from the desktop or terminal in Full, Balanced or Fast mode using the same prefix and cache as Play. The desktop reports skipped shaders and pipeline failures.
- Prefer recent GE-Proton installations across Steam and system directories, then Proton Experimental. Explicit `PROTONPATH` still takes priority. Thanks to HadesX23 (#1103) and XiRIseven (#204).

## 0.7.0 - Camera controls, background saves and experimental Radeon support

### Camera and launcher
- Resize the F9 performance overlay from Graphics or F10 → Picture to keep more of the HUD visible. Thanks to Christopher-Sundeby (#936).
- Accept both `vodka nv-profile` and `vodka nvprofile` so third-party launchers can use either spelling. Thanks to rinsrevenge (#906).
- Suggest verifying game files when repeated `packs.rpf` read failures immediately precede the matching crash (#927).
- Include the interface and tile padding when expanding Series X ultrawide back buffers. At 5440×1440 the output alone exceeded the old budget by 512 KiB (#940).
- Choose 3440×1440 directly in Resolution. VODKA applies the ultrawide fixes automatically. Thanks to pskocir (#933).
- F10 saves Reflection Quality changes for the next launch to avoid a live renderer reset reported before a crash (#931). Ultra remains available.
- Roll back to a previous stable VODKA release from Game & Paths. Verify the download and matching launcher and runtime before replacing files. If file replacement fails or Windows cannot start the new launcher process, the updater tries to restore the previous files.
- Choose Full, Balanced or Fast shader preparation. Show progress during discovery, explain incompatible processors, and offer optional GPU crash details.
- Adjust first-person FOV in Graphics or the F10 menu on the supported 1.0.2.1 game executable. Use Default for the original view. The slider uses horizontal degrees at 16:9.
- Manage native mods and detected VISE plugins and scripts from **Mods**. Check folder conflicts and disable native mods separately.
- Added shortcuts to repair Direct3D 12 or choose a supported game folder when startup fails. Opening the shader cache now waits for folder changes to save. Thanks to Altroo (#602, #634).
- Start on Play, review PC recommendations in the background, and find save imports and shader files directly from Game & Paths. Check required paths before preparing shaders.
- Use consistent switches, keyboard navigation and localized labels. Runtime recommendations follow graphics settings and flag files that need repair.
- Detect incomplete bundled shader packs, retain shader preparation results, and prevent multiple keys on single-key actions. Keep existing save locations and recognize more save folder layouts.
- Increased the default worker stack on Windows to prevent stack overflows during shader translation and gameplay. Thanks to rinsrevenge (#905).
- Scan large shader files in smaller chunks to limit memory use during preparation.
- Windows Setup now estimates its size from the packaged files, skipping scans of installed mods and caches. The updater writes all files before replacement and preserves files changed by another program during rollback.
- Release scripts check for NSIS early, handle bracketed checkout paths, restore unset build variables in PowerShell 7 and stop before pushing to the mirror if GitHub release lookup fails.

### Compatibility preview
- Added experimental Radeon support based on [VGLALALA/vodka-rdna](https://github.com/VGLALALA/vodka-rdna/tree/e096f26), with contributions from SousaTrashBin, ReVictory-RDNA3, shadow9owo and LarpCity. Shader preparation and play use the same adapter policy.
- Backported [reflection and ray tracing fixes](https://github.com/VGLALALA/vodka-rdna/pull/39) from [vodka-rdna v1.2.3](https://github.com/VGLALALA/vodka-rdna/tree/v1.2.3), including work by SousaTrashBin and frontier.
- Restored the [car glass shader](https://github.com/VGLALALA/vodka-rdna/pull/27) on selected RX 6000 and 7000 cards. It stays off by default on RX 9000 and unrecognized Radeon cards. Radeon texture remapping now waits for outstanding GPU copies.
- Added a [Radeon shader compiler safeguard](https://github.com/VGLALALA/vodka-rdna/commit/bbd26617eb06106b210224801d970312bcc14ff9) from iceboerg00 and vodka-rdna. On native Windows, certain read faults in `amdxc64.dll` during shader preparation or play now return a pipeline creation error. Affected effects may still be missing.
- Added experimental [Linux command-line support](linux/README.md) through Proton with umu or Wine with vkd3d-proton. A compute test passed on integrated Radeon graphics under Windows. Gameplay on Linux and Radeon still needs testing.
- CPU shader translations will rebuild once. Keep your existing cache so unaffected driver pipelines can be reused.

### Stability and controls
- Correct the allocation of local ray-traced shadow samples and the handling of shadow masks on GPUs that process 32 lanes at a time. These changes target grainy columns and square blocks in shadows.
- Prepare the Super Resolution fallback when Ray Reconstruction first succeeds and enough GPU memory is available. Discard old reflection inputs on a camera reset.
- Reduce repeated work when checking large NVIDIA shader-cache mappings, preparing graphics descriptors and waiting for command lists.
- Reuse GPU scratch buffers by size within the existing memory limit. Thanks to Altroo (#909).
- Release the audio mixer lock when no output is available. Thanks to SlyWater (#930) and larpcity/larp#211.
- Skip redundant Ray Reconstruction work and refresh its inputs when a complete set of render targets follows an incomplete one. Thanks to Altroo (#695).
- Limit how long upload requests wait for another thread to reserve memory. Thanks to otormund (#677).
- Control aircraft throttle with W/S and pitch with Shift/Ctrl. Press G for landing gear. Rebind these controls from the launcher or F10.
- Reuse command buffers and free pending uploads when a recording is discarded. Avoid reading a released resource when clearing a graphics descriptor (#910).
- Prevent delayed work from running on a newer request after the game reuses an asynchronous operation. Thanks to s3lverd (larpcity/larp#4913).
- Reduce repeated work when uploading data and looking up texture descriptors. Release excess temporary storage after large batches.
- Added an optional memory threshold for extra GPU copies. Thanks to dazacode (#919), larpcity/larp#1162 and Kelvaroq.
- Use smaller texture memory blocks when the GPU budget is tight. This reduces unused space without lowering texture detail.
- Identify crashes inside the AMD shader compiler during shader preparation when Windows reports the faulting module.
- Keep the original crash report when C++ exception details are missing or unreadable, or when the launcher closes its log pipe (#894).
- Include copy time and data volume in individual hitch reports to help investigate frame drops (#315).
- Prevent copied button prompts from reusing character IDs and handle cache folders with missing path components.
- Auto now accepts PlayStation input alongside idle controllers and sends vibration to one controller at a time. Thanks to rinsrevenge (#898).
- Hold and adjust LT and RT independently on the keyboard, including in single-trigger minigames. Use U for LT and O for RT. Add Alt outside detected trigger pairs. Thanks to joldibaev (#667) and fuloskop (larpcity/larp#1579) for the analog trigger work and ideas (#619, #650, #891).
- Driving and motorcycle prompts now account for handbrake, horn and lean bindings. On the standard layout, use **X** for controller X and **E + X** for Right + X. Space remains the handbrake (#920).
- When the launcher detects an existing TrueKeys installation, Play routes mouse input through the game window unless you chose a different route. Thanks to rinsrevenge (#400).
- Choose **Auto**, **Native** or **SDL** under **Controls → DualSense Controller → PlayStation input**. Try SDL if your controller stops responding (#862, #924). Thanks to Altroo (#635).
- Write saves on a separate worker so the game can keep rendering during disk writes. Save operations stay in order and report success only after the files are committed.
- Preserve old saves during migration, keep deleted slots from reappearing and rank imports by the newest readable save. F10 keeps unrelated settings and lets you retry failed saves.
- Limit background pipeline work when memory runs low, check memory separately for used and unseen pipelines, and wake workers that can run queued jobs. Count failed jobs so compilation can finish after a worker error.
- Shut down the game when its window closes or disappears to reduce crashes on exit.
- Apply mouse sensitivity shortcuts only after saving succeeds. Preserve edits made in the settings file.
- Log a warning when save storage or quota checks fail, without including file paths or player identifiers (#942).
- Check each listed save file before pruning an older version. Stop imports with unreadable save containers and show which ones need another backup (#886).
- Allow Shift to trigger repeated taps on foot when assigned to both Run and Auto-Sprint. Keep Enter available for menus.
- Follow the active controller layout for keyboard and mouse play. Keep menu confirmation separate and use N for the horn by default so leaning with Ctrl stays quiet.
- Respect zero Vibration & Haptics Strength and clear queued controller effects. Improve mouse input during long frames.
- Retry failed archive reads and recover short zlib trailers only when the full record and checksum verify. Thanks to ifaftertime for the report (#827).
- Fixed a cause of striped reflections when Global Illumination is set to Ultra. Thanks to MarkPorohnja (#902) and zeldapkmn (larpcity/larp#5225).
- Corrected ray start distances, shader rounding and texture detail queries for array textures. Thanks to Jaerin (#893).
- Extended the indirect lighting dispatch limit to cover native 4K. Thanks to jokinclown1 (#502), KleynArt (#601) and upstream LarpCity. Diagnostic builds flag oversized lighting requests when command lists are reused. Thanks to rinsrevenge (#904).
- Reduced memory use during pipeline preparation, removed redundant work, and fixed stale descriptor handling. Rewrote the tiled shadow shader to address runaway driver memory use on Blackwell. Older and unrecognized packs retain the workaround on Windows drivers 616.00 through 620.99. Thanks to ly05010419 (#939), jstBRA (larpcity/larp#5603) and KleynArt (#585).
- Improved save recovery, storage checks, audio fallback, Windows startup errors and ultrawide output handling. On the supported Series X 1.0.2.1 executable, enable the optional parachute recovery guard with `LARP_PARACHUTE_GUARD=1`.
- Improved driving input, short clicks, trigger minigames, and the accuracy of frame-time and frame-generation readouts.

### Contributors
- Shadow rendering, upscaler fallback and CPU optimizations adapted from Xmarc / recompdev's [Tequila v0.2.0](https://github.com/recompdev/tequila/tree/94e3ef884a2abf9ed48337ca2a23569587bf26ed). Thanks to Hoernchen (larpcity/larp#3958), megafist-dragon (#468), ZerefDragnee1l (larpcity/larp#3765) and vaststudios (#641, #669).
- Windows ultrawide tests — fromthemoonx (#564). Linux build testing — portastorta.
- Keyboard tap tests — mihalij (larpcity/larp#3596) and byburak3525 (larpcity/larp#3364). Camera research references — ChuangHoward902 and erfet.
- Keyboard flight controls — Altroo (#656) and rinsrevenge (#896).
- Deferred command recording and recycling — Altroo (#844, #889).
- Launcher translations and coverage tests (#842) and log attachment checks from #830 — kstaff123.
- Upload batching and descriptor lookups — Altroo (#758, #870) and parts of mpea3’s overlap handling (#435).
- Texture memory sizing — adapted from huesss (#793), with measurements informed by x0sman (#547) and the hospital report (#871).
- Paths, cache and decoder tests, prompt graphics and crash reporting — kstaff123 (#834, #835, #836, #837, #861).
- Installer, release scripts, updates and save recovery — kstaff123 (#828, #829, #858, #859) and SovietBearz0r (#848).
- Pipeline preparation and shutdown — kstaff123 (#857), Altroo (#743, #854), rinsrevenge (#385, #402) and vaststudios (worker scheduling from #670).
- Shader preparation, diagnostics and launcher fixes — v8816 (#805, #806), Altroo (#737, #804), MaybeMeibeMaybi (#819), rinsrevenge (#411) and kstaff123 (#838, #839, #840).
- Launcher, packaging and saves — Nickollasgarroio (#790), Yoshi-233 (#749, #752, #755, #776), Altroo (#600, #612, #613, #628, #634), druvrmenon (#788) and rinsrevenge (#399).
- Linux and graphics — XiRIseven (#204), freasy (#356), theolindqvistcode (#745, #746), justr4mzi (#527), KleynArt (#585, #591), Robilol (#598), Altroo and outcome (#651), adwen-007 (#729), rison1337 (#443), OmarAlaaeldein (#721), and vaststudios (#641).
- Pipelines and shaders — Altroo (#698, #701, #708, #716, #726, #765, #780, #783), Yoshi-233 (#754, #766, #767, #768, #771, #773, #774) and brunofgmag (#503).
- Input and stability — borxR (#802), LarpCity, aqu1nex (#528, #532), joldibaev (#667), Yoshi-233 (#769), Sans0001010 (#719) and bakdakonusuruz (#556). Some contributions were adapted or used for regression coverage.

## 0.6.3 - First menu input and reflections

- Fixed the first menu ignoring keyboard, mouse and controller input during startup compilation on supported builds. Thanks to the players who reported this in #756 and #781.
- Loading still waits for queued graphics work before gameplay. Unsupported builds retain the earlier startup check.
- Restored 16-pixel alignment for scaled DLSS to address lines on reflective surfaces (#807). At 3440×1440, Balanced now uses 2000×832 again. Native DLAA stays at the selected resolution.
- The shader pack is unchanged. Shader translation cache invalidation is 0%.

## 0.6.2 - Smoother aiming, Series S DLAA and Arabic support

### Smoother camera zoom
- Fixed a recurring hitch when zooming in to aim. The game now reuses recently decoded textures and avoids making rendering threads wait on unrelated texture updates.
- In our 11-zoom test on one PC, the median of the slowest frame per zoom fell from 62.8 ms to 45.1 ms. Over the full 44 seconds, frames slower than 60 ms fell from 14 to zero. We used the same 1080p DLSS Quality settings in both runs. Other causes of stutter can still occur.

### Easier setup
- The launcher follows your Windows display language on first use. Choose a different language in Settings → Game & Paths. Existing language choices stay in place.
- Added Arabic with a right-to-left layout. Translated more settings, PC checks, progress messages and buttons across all 13 launcher languages. Raw logs stay in their original language.
- Shortened setting descriptions. Moved detailed DLSS tuning and the sharpening filter to Advanced.
- Save imports check the new files before moving your saves and keep a backup. A blank `vodka-portable.txt` beside the launcher enables portable settings.
- PC Setup checks the game executable and counts pagefiles across drives. A declined administrator prompt is reported as a failure. The pagefile button changes only the pagefile.
- Crash notices preserve GPU error codes and distinguish internal errors from low video memory. The launcher can recover from a missing custom bindings file. It reloads settings if saving fails.

### Graphics and controls
- Texture streaming improvements include work by [s3lverd, LarpCity #4910](https://github.com/larpcity/larp/pull/4910), [qwe4559999, LarpCity #5400](https://github.com/larpcity/larp/pull/5400) and [MrHumanRebel, LarpCity #5698](https://github.com/larpcity/larp/pull/5698).
- Renamed Off to Game Default (TAAU). This keeps the built-in upscaler. Existing settings stay the same.
- Added experimental Series S DLAA through **2560×1440** with DLSS. If memory checks fail, the renderer uses Quality. Both profiles now use pixel-accurate DLSS sizes. The launcher previews each mode’s input resolution and F9 shows the actual input and output.
- Reduced memory use when saving pipelines and avoided unnecessary work when binding textures. The game can reclaim more video memory after switching DLSS modes. Frame generation now reports when it fails to restart.
- Addressed crashes involving texture data and simultaneous memory allocations. F9 now distinguishes video memory use, target and budget.
- Fixed vehicle radio and horn controls, controller prompts, duplicate controller input and mouse clicks when switching back to the game. Saved keyboard bindings reload during play.
- Keep your shader cache. This update invalidates 0% of translated shaders and leaves replacement shaders unchanged. The warm-start list refreshes for the new executable.

### Other fixes
- Shader preparation reports progress during discovery and skips unrelated files on the second pass ([Altroo, #690](https://github.com/skuza-oss/vodka/pull/690)). Existing shader and pipeline caches remain valid.
- The van door minigame now recognizes mouse movement without holding Alt ([joldibaev, #683](https://github.com/skuza-oss/vodka/pull/683)).
- PC Setup leaves shader removal to its own button. Cleanup and updates preserve notes, backups and unrelated files. The updater checks for missing or empty executables before writing files ([rinsrevenge, #398](https://github.com/skuza-oss/vodka/pull/398), [Altroo, #632](https://github.com/skuza-oss/vodka/pull/632) and [#637](https://github.com/skuza-oss/vodka/pull/637)).

### Development
- Added Windows checks for pull requests and local builds, parallelized replacement shader compilation and tightened release package checks. The launcher permits esbuild's install step with pnpm 11 ([rinsrevenge, #353](https://github.com/skuza-oss/vodka/pull/353)).

### Community contributions
Thanks to everyone who contributed fixes, translations and testing. This build adapts work from the following pull requests.

- Altroo — [#603](https://github.com/skuza-oss/vodka/pull/603), [#614](https://github.com/skuza-oss/vodka/pull/614), [#615](https://github.com/skuza-oss/vodka/pull/615), [#616](https://github.com/skuza-oss/vodka/pull/616), [#629](https://github.com/skuza-oss/vodka/pull/629), [#630](https://github.com/skuza-oss/vodka/pull/630), [#631](https://github.com/skuza-oss/vodka/pull/631), [#633](https://github.com/skuza-oss/vodka/pull/633), [#652](https://github.com/skuza-oss/vodka/pull/652), [#653](https://github.com/skuza-oss/vodka/pull/653), [#654](https://github.com/skuza-oss/vodka/pull/654), [#655](https://github.com/skuza-oss/vodka/pull/655), [#657](https://github.com/skuza-oss/vodka/pull/657), [#659](https://github.com/skuza-oss/vodka/pull/659), [#682](https://github.com/skuza-oss/vodka/pull/682), [#688](https://github.com/skuza-oss/vodka/pull/688)
- Anon0ne — [#664](https://github.com/skuza-oss/vodka/pull/664)
- aqu1nex — [#529](https://github.com/skuza-oss/vodka/pull/529)
- bangforyourbuck-sudo — [#467](https://github.com/skuza-oss/vodka/pull/467), [#472](https://github.com/skuza-oss/vodka/pull/472)
- Bauboy — [#558](https://github.com/skuza-oss/vodka/pull/558)
- cergo666 — [#313](https://github.com/skuza-oss/vodka/pull/313)
- ChildishKauai — [#692](https://github.com/skuza-oss/vodka/pull/692)
- Dark3581 — [#345](https://github.com/skuza-oss/vodka/pull/345)
- Excaliburcccc — [#276](https://github.com/skuza-oss/vodka/pull/276)
- Fentom — [#703](https://github.com/skuza-oss/vodka/pull/703)
- Kal0s-design — [#363](https://github.com/skuza-oss/vodka/pull/363), [#364](https://github.com/skuza-oss/vodka/pull/364)
- rinsrevenge — [#360](https://github.com/skuza-oss/vodka/pull/360), [#367](https://github.com/skuza-oss/vodka/pull/367), [#369](https://github.com/skuza-oss/vodka/pull/369), [#370](https://github.com/skuza-oss/vodka/pull/370), [#371](https://github.com/skuza-oss/vodka/pull/371), [#373](https://github.com/skuza-oss/vodka/pull/373), [#376](https://github.com/skuza-oss/vodka/pull/376), [#377](https://github.com/skuza-oss/vodka/pull/377), [#384](https://github.com/skuza-oss/vodka/pull/384), [#386](https://github.com/skuza-oss/vodka/pull/386), [#387](https://github.com/skuza-oss/vodka/pull/387), [#388](https://github.com/skuza-oss/vodka/pull/388), [#389](https://github.com/skuza-oss/vodka/pull/389), [#390](https://github.com/skuza-oss/vodka/pull/390), [#391](https://github.com/skuza-oss/vodka/pull/391), [#392](https://github.com/skuza-oss/vodka/pull/392), [#393](https://github.com/skuza-oss/vodka/pull/393), [#394](https://github.com/skuza-oss/vodka/pull/394), [#396](https://github.com/skuza-oss/vodka/pull/396), [#397](https://github.com/skuza-oss/vodka/pull/397)
- xiuyanawa — [#294](https://github.com/skuza-oss/vodka/pull/294)
- Zerohoon00 — [#281](https://github.com/skuza-oss/vodka/pull/281)

Additional thanks to megumiss for the original Simplified Chinese translation, SlickAmogus for alias-pool work, fromthemoonx for save import testing, and rtho782, deebsy and vMohammad24 for upstream texture and allocation fixes.

## 0.6.1 - Nightclub lighting and aiming stutter

- Fixed bright blocks in nightclub fog by restoring the original lighting shader. Updates also ignore the affected file left by 0.6.0 ([#663](https://github.com/skuza-oss/vodka/issues/663), [#675](https://github.com/skuza-oss/vodka/issues/675)).
- Reduced texture loading stalls that can cause frame drops when aiming or during gunfights ([#680](https://github.com/skuza-oss/vodka/issues/680)). Thanks to [iPixzl](https://github.com/iPixzl/larp/tree/ba78cbcbebeb9a236ac6ce1632a5e6ca3cdfb484) for the texture streaming work adapted for VODKA.
- Keep your shader cache. Only pipelines that used the affected shader need to rebuild.

## 0.6.0 - Frame pacing, streaming and cutscene transitions

### Rendering and memory
- VODKA keeps DLSS Super Resolution available while Ray Reconstruction runs. When the first upscale uses Ray Reconstruction and the GPU has enough spare memory, VODKA prepares the fallback early. This reduces the risk of a pause when a cutscene needs Super Resolution. The renderer still checks that lighting and surface data are current.
- Fixed a startup race that could discard previously used graphics pipelines. Lazy Pipeline Compilation now prepares compute pipelines and previously drawn graphics during loading to reduce the risk of the opening cutscene dropping into an unfinished world during a long stall.
- Previously drawn pipelines and shadow casters load ahead of gameplay while memory permits. The runtime checks free RAM and Windows commit headroom before retaining more. Some startup work may take longer in exchange for fewer pipeline builds during play.
- Added GPU texture detiling, sparse texture allocation on supported hardware and compaction under VRAM pressure. Released unused shader data after warmup and reduced redundant graphics barriers.
- Reduced heap creation during busy transitions by allocating textures in larger blocks when VRAM permits. Limited GPU detiling scratch space to 16 MiB. Bursts can fall back to CPU detiling. Optional texture compaction now checks memory pressure before inspecting heaps and skips busy streaming queues.
- Fixed copy-queue and texture mapping races, shoreline color fringes and invalid ray-tracing geometry. Updated the volumetric lighting shader.

### Scheduling and diagnostics
- Fixed a delay where waiting on a CPU fence could start graphics-device initialization before there was any GPU work to finish.
- Adjusted command-list translation priority and CPU power policy. On supported hybrid CPUs, background decompression and in-game pipeline workers can use a separate set of efficiency cores. Worker counts now account for the processors available to the frame threads.
- Added timing details for long frames and reasons for DLSS Frame Generation pauses. The timing fields can overlap across threads. See the README for tuning and troubleshooting.
- These changes target stalls. Results depend on scene, driver, available memory and cache state.

### Installation and cache
- Use **VODKA-Setup.exe** for a per-user Windows install or **vodka-win64.zip** for a portable install. Verify either download with **SHA256SUMS.txt**. Existing portable installations can continue using the launcher updater.
- **Keep your existing cache.** The shader translator is unchanged from 0.5.5. The new executable refreshes the warm pipeline manifest and changed shaders can rebuild affected pipelines. The first launch can take longer.

### Credits
Thanks to the upstream larp and LarpCity contributors, OceanDrive, DarlingLucia, rison1337 for the shoreline fix (#443), and Xmarc / [recompdev](https://github.com/recompdev/tequila) for Tequila's scheduling, pipeline retention and hitch diagnostics work. VODKA adapts those changes with its own memory limits and camera-data checks.

## 0.5.5 — Warm Pipeline Manifest, Red Smoke Compiler Fix, Ray Reconstruction Moiré Fix, 16:10, Languages & Launcher Polish

> **First launch after upgrading (~5–7 min one-time, >92% cache preserved):** Fixing the `narrow_guarded_selects` shader compiler bug triggers a one-time CPU DXIL re-translation and recompiles only the ~5% of pipelines (`~5,520` of `107,356`) whose DXIL actually changed — **over 92% of your existing D3D12 pipeline blobs remain cached on disk**. Every launch after that uses the new **Warm Pipeline Manifest** (`warm-manifest-v1.bin`) and completes startup in **~10 seconds**.

### Startup Speed & Pipeline Caching
- **Near-instant warm launches via `warm-manifest-v1.bin` (ported from `larpcity/larp`):**
  - Persists a validated mapping from title pipeline keys to on-disk blob hashes (`crates/larp-gpu/src/pipeline/manifest.rs`), skipping ~97% of already-cached graphics pipelines (`~104,665` of `107,356` in ~70 ms) without re-translating shaders or rebuilding host descriptions (`LARP_WARM_MANIFEST=0|1|verify`, default on).
- **Hide "Compiling pipelines" banner option (#223):**
  - Added **Hide Compiling Pipelines Banner** in **Settings → Graphics** (`LARP_HIDE_PIPELINE_BANNER=1`) to hide the top-of-screen banner while background compilation continues.

### Visual & Shader Fixes
- **Fixed red/orange smoke & explosions at night and indoors (#222 — huge credit to Heyguys34 for isolating `6a17862db2c70793` and the `FOLD` pass):**
  - Fixed a live-arm corruption bug in `narrow_guarded_selects()` (`crates/larp-shader/src/emit/bitcode/opt.rs`) where dead `select` instructions (`uses == 0`) mutated operands shared with live arms during the backward pass, stripping the `Texture3D` volumetric ambient Red channel on `ptfx_PS_alphathreshold_mv_uvdistort` and ~5,500 affected pipeline permutations.
- **Fixed bright screen-door moiré in DLSS Ray Reconstruction (PR #242 by @Jaerin):**
  - Preserved the signed normal-to-view dot product in `crates/larp-gpu/src/rr/convert.rs` and clamped `saturate(abs(NoV))` inside `EnvBRDFApprox2` so back-facing normals no longer collapse to grazing angles.
- **Cleaned retired shader overrides from the release package (#227):**
  - Excluded 13 retired `.dxil` files from `vodka-win64.zip` (now ships 163 active shaders instead of 176).

### Frame Generation & Display
- **Fixed `frame_generator = xess` in `settings.ini` silently falling back to DLSS FG (#265):**
  - `dlssfg::ask_generator()` now retains `3` (`xess`) and `xefg::asked()` falls back to `settings.ini` when `LARP_XESS_FG` is unset.
- **Cleaner DLSS-G re-arm & fewer sync-present mutex skips (#227):**
  - Split `dlssg_rearm()` into a clean two-frame `Off → On` transition to eliminate same-frame duplicate `slDLSSGSetOptions` calls.
- **16:10 resolutions & auto-ultrawide support (PR #233 by @SixEyedVixen):**
  - Added `3840×2400`, `2560×1600`, `1920×1200`, `1680×1050`, and `1280×800` presets with automatic `larp-ultrawide` scaling and proper UI plane backbuffer budgeting.
- **Dynamic Default resolution label (#227):**
  - Resolution dropdown now shows `Default (3840×2160 · Series X)` or `Default (1920×1080 · Series S)` dynamically based on the active console profile.

### Languages, Controls & Launcher Quality-of-Life
- **In-game Language selector + 12-language Launcher UI (#231, building on PR #137 by @megumiss):**
  - Added **Game Language** in **Settings → Game & Paths** (`LARP_GAME_LANGUAGE`, supporting all 13 title locales via `GetUserDefaultLocaleName` and `XPackageGetUserLocale`).
  - Added **Launcher Language** selector supporting 12 languages: English, Simplified Chinese, Traditional Chinese, Spanish, Portuguese (Brazil), French, German, Russian, Italian, Polish, Turkish, and Korean.
- **Auto-minimize launcher while playing:**
  - Automatically minimizes `vodka-launcher.exe` when the game starts and restores it on exit (default on; helps prevent WebView2 from interfering with NVIDIA Instant Replay / ShadowPlay).
- **Configurable Texture Retention Cache Budget in Launcher (#263):**
  - Exposed **Texture Retention Cache Budget (MiB)** (`LARP_KEPT_MIPS_MB`) under **Settings → Advanced** so 16–32 GB GPUs can keep more streamed texture mips resident in VRAM.
- **Right-stick minigame KBM prompts & control-enabled detection:**
  - Replaced `(R)` right-stick prompt glyphs in KBM mode with `Mouse` / directional mouse labels (`crates/larp-game/src/prompts.rs`) and upgraded `native_actions.rs` to check the title's per-control resolved enabled bit (`[control + 0x158] & 2`).

## 0.5.4 — 8 GB VRAM DLSS Frame Gen Hotfix, 32 GB Compile RAM Guard & PC Setup Pagefile Fix (No Shader Recompile)

Drop-in hotfix over `v0.5.3` with **zero shader or pipeline cache invalidation** (all `v0.5.3` compiled shaders and pipelines stay intact):

- **Fixed DLSS Frame Generation shutting itself off past ~7 GB VRAM on 8 GB GPUs:**
  - Accepted `sl::Result::eWarnOutOfVRAM` (`39`) in `slDLSSGGetState` alongside `slDLSSGSetOptions` (`dlssg_result_ok`). Previously, Streamline's non-fatal VRAM warning made `dlssg_state()` return `None`, causing the stuck-FG watchdog to shut off working DLSS Frame Generation every 90 frames.
- **Fixed physical RAM exhaustion / pagefile thrashing during startup pipeline compilation on 32 GB PCs (#239):**
  - `wait_for_commit_headroom` now monitors both virtual commit (`ullAvailPageFile`) and available physical RAM (`ullAvailPhys`), throttling extra bulk compile workers whenever either drops below 2 GiB until both recover above 3 GiB, and caps default 32 GB RAM worker concurrency at 8.
- **Fixed false PC Setup pagefile free-space warning when the pagefile is on a non-`C:` drive (#236):**
  - PC Setup now reads the actual configured drive(s) from Windows `PagingFiles` / `ExistingPageFiles` instead of always checking free space on `C:`.

## 0.5.3 — Stability, Mouse Smoothness, Visual Fixes, GPU Crash Prevention & Faster Startup Compiles

> **Partial pipeline rebuild on first launch:** The mirror makeup shader fix (`larpcity/larp` #3260 + #3261) triggers a quick one-time CPU DXIL re-translation and rebuilds ~6,000 affected pipelines through the GPU driver (~93% of existing pipeline blobs remain cached on disk). Startup worker scaling has also been upgraded to speed up that rebuild.

### Mouse & Camera Smoothness
- **Fixed mouse camera stepping/stutter at locked frame rates:**
  - Spawned a dedicated `HWND_MESSAGE` raw-input thread (`vodka-raw-mouse`, `RIDEV_INPUTSINK`) so raw mouse reports accumulate in real time instead of beating against the title's once-per-frame `PeekMessageA` pump (`LARP_MOUSE_RAW_THREAD=0` opt-out, automatic fallback).
  - Packed `(dx, dy)` into an indivisible lock-free `AtomicPair` and extended multi-camera latch sharing across the same engine tick (`ENGINE_TIME_MS`).
- **Fixed fast mouse-turn motion-vector breakup (#117 — ported from `larpcity/larp` PR #3362 / SASKOMANDO):**
  - Removed the title's ~330 deg/s camera turn-rate clamp (`0x87_52D4`, opt-out `LARP_TURN_LIMIT=1`) so DLSS/XeSS and Frame Generation get accurate motion vectors during quick flicks.

### Visual Fixes
- **Fixed mirror makeup turning faces dark and glossy (#199 — ported from `larpcity/larp` PRs #3260 + #3261 by @iPixzl):**
  - Routed compact pixel exports to the enabled `SV_Target` rows (`CB_SHADER_MASK`) and bounded the decoration blur's scalar table SRV reads so out-of-bounds reads return zero as on console.
- **Fixed blue/red/purple haloing & outlines around water and edges (#215 — ported from `larpcity/larp` #1816 by @hasmangreg & @ivorycrayon):**
  - Bounded host alias-pool overlaps to each pair's common console bytes scaled to host size (`LARP_ALIAS_OVERLAP_LIMIT`, default on).

### Stability, Crashes & GPU Device-Removed Prevention
- **Fixed GPU device-removed (`0x887A0005` / `0x887A0006`) & async-compute illegal state barriers (#206, #165, #220):**
  - Stopped `PreludeWork::Fills`, `card_constants_at`, and `own_use`/`own_back` from emitting graphics-only resource states (`GENERIC_READ`, `PIXEL_SHADER_RESOURCE`, etc.) on `D3D12_COMMAND_LIST_TYPE_COMPUTE` command lists, hardened compute enhanced-barrier sanitization, and added an **Async Compute Queue** toggle in **Settings → Advanced** (`LARP_ASYNC_COMPUTE=0` when off).
  - Ported 11 upstream stability fixes from `larp` / Clancy `v1.7.1`: cross-queue RT ordering (`rt_read`/`rt_write` in `Touch::meet`), `PERFORM_UPDATE` BLAS geometry/flag validation (`#5464`), owned `Shifts<B>` backing buffers + `VIEW_SLACK = 4096` for typed buffer views (`#5488`/`#5522`), post-refresh `HeapPass` stamp publication (`#5504`), relay-merge `write_mapped`/`take_stored` + off-lock shadow retirement (`#5122`/`#5470`), `wcheap` read-lock unlock guard (`#5466`), unaligned `Bytecode` reads in `create_stream` (`#5473`), `QueuedRequest` `IDStorageFile` lifetime pins (`#5461`), and `xasync` completion queue/routine retention (`#5490`).
- **Fixed pipeline compilation worker deadlock on low commit headroom (PR #209 adapted, thanks @Ioneelll):**
  - Moved `wait_for_commit_headroom` before popping work so workers `>= 2` never sleep while holding queued pipelines, exiting cleanly once bulk startup finishes (`COMMIT_LOW_BYTES = 2 GiB`, `RESUME_BYTES = 3 GiB`).
- **Faster & safer startup pipeline compilation (ported from `larpcity/larp`):**
  - Scales startup menu-hold workers up to 100% of logical cores capped by installed RAM (4 on 16 GB, 6 on 24 GB, 12 on 32 GB, 16 on 64 GB, 24 on >64 GB; extra burst threads exit once gameplay begins) and accepts `LARP_PRELOAD_THREADS` / `LARP_PRELOAD_CPU` alongside `LARP_PIPELINE_WORKERS`.
- **Fixed 8 GB VRAM FPS collapse after 15–20 minutes (#210 — PR #186 by @Pharex38):**
  - Restored `D3D12_RESIDENCY_PRIORITY_HIGH` on alias-pool heaps for `<10 GiB` GPUs (`LARP_RESIDENCY_ALIAS_POOL`, default on).
- **Fixed XeSS FG + NVIDIA Reflex sleeper contention (#224):**
  - Automatically pauses raw NVAPI Reflex while Intel XeSS Frame Generation runs its own XeLL pacer (`LARP_REFLEX_WITH_XEFG=1` opt-in override).
- **Fixed DLSS-G stuck recovery & out-of-VRAM error code (#205, thanks @ghosted111):**
  - Corrected `RESULT_WARN_OUT_OF_VRAM` from `24` (`eErrorExceptionHandler`) back to `39` (`eWarnOutOfVRAM`), fed persistent `dlssg_state() == None` failures into stuck-FG recovery, and logged `dlssg_rearm()` results.
- **Fixed MFG-Unlocker 3×/4× detection on RTX 20/30/40 (#198, thanks @ancodctrl):**
  - Detects loaded MFG-Unlocker DLLs so 3×/4× stays selectable on older RTX cards (`LARP_MFG_STREAMLINE_MOST=1` opt-out, while still honoring `stepped_down_max`).
- **Fixed live F10 frame-rate cap changes applying the previous value (#219, thanks @41437y):**
  - `apply_live_fps()` now applies the new interval immediately and guards against stale `SetFrameIntervalX` calls from the title during commit.
- **Fixed DirectStorage audio/streaming slowdown on busy CPUs (#185, thanks @zaafonin):**
  - Restored decompression worker priority to `THREAD_PRIORITY_NORMAL` (while keeping audio threads protected at `HIGHEST` / `TIME_CRITICAL`).
- **Slab backing for oversized ray-tracing BLAS (#158 — RT fix from PR #178 by @Jaerin):**
  - Added dedicated slab backing for oversized bottom-level RT acceleration structures while keeping `LARP_WAIT_PIPELINES` non-blocking by default.
- **Fixed 1 px-short borderless window when tearing is disabled (#207 — PR #196 by @endcerro):**
  - Stopped `LARP_NO_TEARING` and oversized swap chains from forcing the 1 px-short composed borderless mode (`LARP_BORDERLESS_COMPOSED=1` opt-in).
- **Cross-platform release zip entry paths (PR #179 by @endcerro):**
  - Release archives now use forward-slash `/` paths cleanly on Windows PowerShell 5.1.

## 0.5.2 — DLSS Frame Gen Pacing Fix, Explicit VSync, Deferred-List Crash Fix, RT Compaction, Weather Fix & Community PRs (No Full Shader Recompile)

Drop-in update over `v0.5.0`/`v0.5.1` with **zero shader-translator cache invalidation** (all `v0.5.0` compiled shaders stay intact; only the single particle light-atlas replacement shader `2561af9577c47289` recompiles):

- **Fixed DLSS Frame Generation pacing, camera jumpiness, random cut-outs & inflated FPS overlay (#156, #157, #161):**
  - Restored the proven Streamline 2-buffer swap-chain and tagging path (re-enabling RTX 50 hardware flip metering and eliminating the `v0.5.0` sync-present mutex sawtooth), with optional `LARP_SL_BUFFERS` (`2..=8`, default `2`).
  - Expanded the DLSS-G input copy ring (`COPY_SLOTS = 12`), persisted `slDLSSGSetOptions` step-down so Ada/Ampere cards never churn options per present, auto-promoted Reflex `Off -> On` while DLSS FG is active, disabled Streamline debug text, cleanly disabled DLSS-G during `ResizeBuffers`, and replaced fabricated generated-frame counts with a honest 5-present post-rearm grace window.
- **Explicit VSync toggle + Streamline DLSS-G VSync support (#145, thanks @thesedperson):**
  - Added a dedicated **VSync** toggle (`LARP_VSYNC=1`) beside **Allow Tearing** in **Settings → Graphics**.
  - Wired `is_vsync_support_available` from `slDLSSGGetState` and switched presents to `Present(1, 0)` when VSync is on and supported (including Streamline DLSS-G), logging `tearing`, `vsync`, and `sync_interval`.
- **Fixed background / minimized crash in `nvwgf2umx.dll` on deferred list threads (`0xC0000005`):**
  - Pinned every COM object pointer (`Pipeline`, `Resource`, `Heap`, `Signature`, query heaps, barriers, copy textures) recorded into deferred command lists (`thin.rs`) via `IUnknown::AddRef` until translation finishes or drops.
- **Fixed cars vanishing when shot/crashed & RT copy refusals (#158, #66, #164 — PR #154 by @NAJEMWEHBE):**
  - Preserved `Structure::compactable` across in-place RT acceleration-structure updates, kept custom user `LARP_*` environment overrides intact (#57), and added `pnpm` preflight checks to `build-release.ps1` (#128).
- **Fixed 32 GB RAM exhaustion during shader/pipeline compilation (#149, #129 — PR #153 by @NAJEMWEHBE):**
  - Bounded the pipeline blob writer queue (`min(256 MiB, commit_headroom / 8)`) with Condvar backpressure and shared a single D3D12 device across offline shader preparation.
- **Ray Reconstruction descriptor ring & tight-budget VRAM headroom (#114, #99 — PR #150 by @NAJEMWEHBE):**
  - Replaced per-frame `CreateDescriptorHeap` + destroy in RR G-buffer conversion with a persistent shader-visible descriptor heap ring, lazy optional guides, and reserved tight-budget VRAM headroom.
- **DLSS / CPU polish (#67, #88, #40 — PR #151 by @NAJEMWEHBE) & particle light-atlas `precise` restore (#106 — PR #152 by @NAJEMWEHBE):**
  - Monotonic `DLSS_MOST` (never transiently drops 4× on resume), non-finite/non-positive `pre_exposure` sanitization, direct `list7.OMSetDepthBounds` (no per-call `QueryInterface`), zero-alloc stack tag arrays in `streamline::tag()`, and restored 1,721 `precise` qualifiers on `2561af9577c47289.compute.hlsl`.
- **Automatic foreign `shader-replace` safety & PC Setup cleanup:**
  - Automatically falls back to the unreplaced translated shader if D3D12 refuses a root signature or PSO using a foreign/stale `shader-replace` override, and flags foreign shader packs in **PC Setup** with one-click **Remove foreign shaders**.
- **Experimental Dynamic Weather Fix (opt-in, off by default):**
  - Ported from `sov87/larp-weather-fix` & LarpCity PR #3715 (`@sov87`, `@maxdoorman`, GPL-3.0-or-later) with atomic 11-hook install and full rollback on partial failure. Enable under **Settings → Game → Dynamic Weather Fix (Experimental)** (`LARP_WEATHER_FIX=1`).
- **Launcher & XeSS UX polish:**
  - Clarified Intel's hardware 2× cap for XeSS Frame Generation on NVIDIA/AMD GPUs (3×/4× require Intel Arc), auto-clamped 3×/4× to 2× in the launcher for FSR and non-Intel XeSS, and removed the broken `Ray Tracing: Off` toggle (migrating legacy `rt: "off"` configs to hardware RT).

## 0.5.1 — Audio Crackling & Frame-Pacing Hotfix (No Shader Recompile)

Drop-in hotfix over `v0.5.0` with **zero shader-cache or PSO-cache invalidation** (all `v0.5.0` compiled shaders stay intact):

- **Fixed audio crackling regression on 6-core / busy CPUs:**
  - `placement::SetThreadPriority` now always preserves `THREAD_PRIORITY_TIME_CRITICAL` so the game's real-time audio mixer is never clamped down to `ABOVE_NORMAL` on `<=12T` CPUs.
  - Restored `THREAD_PRIORITY_HIGHEST` for `larp-apu` (Opus audio decode) and `larp-dsp` (FFT convolution reverb) on all CPUs so heavy render/translator threads never preempt audio.
- **Fixed frame pacing & micro-stutter across 30/40/60 FPS caps and 8C+ CPUs:**
  - Restored frame-cap `SPIN_MARGIN` from `250 µs` back to `1500 µs` (`1.5 ms`) to absorb Windows `sleep()` timer overshoot for smooth capped frame pacing.
  - Restored `larp-relay` (GPU submit) and `larp-land` (fence landing) worker priority to `ABOVE_NORMAL` on `<=12T` CPUs and full MMCSS `"Games"` on `>12T` CPUs instead of dropping them to `NORMAL`.
  - Ported LarpCity `#5602`: raised `fence_wait_detour` `WaitOnAddress` safety-net timeout from `1 ms` to `25 ms`, eliminating tens of thousands of spurious 1 ms OS timer wakeups per session.
  - Restored DirectStorage decompression workers to `BELOW_NORMAL` priority so streaming bursts never preempt frame submission or audio.

## 0.5.0 — Massive City CPU Speedup (+27%), Intel XeSS 3.0.2 (SR & FG), RTX 50 White Cutscenes Fix & NVIDIA Visual Overhaul

> **One-time shader recompile:** This release includes DXIL compiler optimizations and the RTX 50 auto-exposure fix, so your shader cache will rebuild once after updating (click **Prepare Shaders** before playing). All saves, settings, and runtimes stay intact.

### Major Performance (+27.1% CPU-bound City FPS)
Measured in symmetric alternating A/B runs vs `v0.4.15` on an RTX 3070 + 6C/12T CPU (Series S, RT Hardware):
- **City Spin (CPU-bound, 720p DLSS Ultra Perf):** `30.60 → 38.90 FPS` (**+27.1%**), 1% low `28.10 → 34.80 FPS` (**+23.8%**), median CPU frame prep `9.00 → 5.90 ms` (**−34.4%**).
- **City Spin (1080p DLSS Quality):** `28.70 → 31.20 FPS` (**+8.7%**), 1% low `26.00 → 28.70 FPS` (**+10.4%**), median CPU frame prep `9.60 → 5.10 ms` (**−46.9%**).
- **Prologue (GPU-bound, 1080p DLSS Quality):** `50.20 → 51.40 FPS` (**+2.4%**).
- **What's under the hood:**
  - Multi-threaded deferred command lists + true async compute queue enabled by default, batch-stealing `thin::submitted` with priority promotion, lock-free `HostHeap::make_from` / `resource::hosted` / `DONE_WAITERS`, and `WaitOnAddress` fence waits.
  - Zero-copy standing descriptor table fast path, `byte_views` SRV cache (~2,500 SRVs/frame), `HostList` MRU/dirty-mask tracking, minimal-span `SetRoot32BitConstants`, sharded barrier-aware heap-feed coalescing, O(1) wave-batched `mips_send`, and 128-byte unrolled AVX2 `safecopy`.
  - 6-core scheduler pack (bounded watch backoff, empirical 6-translator default, 4-class DirectStorage priority, ToolHelp32 D3D Background Thread throttling, `NtQuery` overlay telemetry) and 8 GB VRAM shield (cold-residency tuning + fixed `0x887A0001` illegal `SetResidencyPriority` on placed mips).
  - Shader compiler upgrades: OceanDrive `fold_simple_diamonds` + 4-lane descriptor loads, CFG simplification (`#3758`), parallel shader indexing, and cold-compile dedup (`#4434`).

### Intel XeSS 3.0.2 Super Resolution & Frame Generation (2×–4×)
- **Full Intel XeSS 3.0.2 support:** Works on **NVIDIA GPUs** as well as Intel/AMD. Includes **XeSS Super Resolution** and **XeSS Frame Generation (2×, 3×, 4×)** with **1-click Install XeSS** in the launcher (Play, Settings, and Runtimes, verified via pinned SHA-256).
- **Recommended Frame Generation:** In testing on NVIDIA GPUs, **XeSS Frame Generation** currently delivers the smoothest frame pacing and cleanest horizontal camera pans compared to DLSS FG and FSR FG.
- **Streamline DLSS-G overhaul:** Upgraded Streamline swap chains to 4 back buffers (`LARP_SL_BUFFERS`, default `4`), proxied direct command queue + DXGI factory, automatic NVIDIA Reflex On when DLSS FG is active, `use_markers_to_optimize = false`, `VALID_UNTIL_PRESENT` tagging, and validated camera/projection constants (`LARP_SLFG_NO_CAMERA=1` toggle) + Alt-Tab and map-screen auto re-arm (`#67`).

### Visual & Stability Fixes
- **RTX 50 white cutscenes / auto-exposure runaway fixed (PR #142 by @nuntax; fixes #39, #40, #54, #90, #115, #146):** Stops `narrow_raw_loads` from shifting leading components on wide `rawBufferLoad` calls, fixing solid-white 21:9 letterboxed cutscenes on Blackwell / 610.x drivers while keeping trailing-component trimming.
- **NVIDIA black objects, tree model swapping & flickering fixed (#109, #31, #63):** Retired 13 hand-written graphics-stage shader replacements that lacked the `#2811` `USER_ZERO` fix and added automatic stale-shader pruning during launcher updates (all 92 compute replacements remain active).
- **Unbounded commit charge during shader/pipeline compilation fixed (#129):** Throttles bulk pipeline compilation workers automatically whenever Windows available commit headroom runs low (plus `LARP_PIPELINE_WORKERS` override).
- **Ray-traced sunlight leaks indoors fixed (#66):** Applied `fast_trace_flags` only to TLAS ray queries instead of BLAS geometry.
- **Prevent display sleep & zombie headless window (#96, #121):** Keeps the display awake during gamepad play (`SetThreadExecutionState`) and exits cleanly if the game window handle is destroyed externally.
- **20-second stall stack dumps & clearer crash diagnostics (#122, #119, os error 1455):** Captures thread stacks at 20 s (before the title's 30 s watchdog kills the process), classifies `0xC0000005` watchdog exits and Windows pagefile OOM (`os error 1455`) accurately, and moves noisy `RT-HOST` messages off stderr (`#42`).

### New Launcher Controls & Polish
- **World & Performance sliders (applied live):** Draw Distance, Crowd Density, and Traffic Density under **Settings → Graphics** to cut CPU load in the city.
- **Allow Tearing toggle (#145):** Turn Off under **Settings → Graphics** (`LARP_NO_TEARING=1`) if you see horizontal tearing on non-VRR or hybrid laptop displays.
- **20 FPS cap option (#144):** Added `20` to FPS Cap choices (Play, Graphics, and F10 menu) for lower-end CPUs pairing a 20 FPS base with 2×/3× Frame Generation.
- **Subrender Workers clamped to 5–8 (#95):** Matches the runtime bitmask cap so selecting higher values never silently falls back to 5.
- **Launcher fixes:** Clear `Experimental` badges (`#79`), `dataDir` path warning (`#60`), fixed failure banner action buttons (`refineFailureNotice`), and merged community PRs `#74` (window restore) and `#82` (runtime download polish).

## 0.4.15 — Fixed v0.4.14 Package (Correct Game Executable)

- **v0.4.14 shipped an old `vodka.exe`:** the v0.4.14 download had the new launcher but a game executable from before v0.4.12. Ultrawide, DualSense triggers and haptics, DLAA / Ultra Quality, the City CPU Pack, the NVIDIA black-objects fix and the `mods` folder did not work, even though the launcher showed their options. This release ships the right `vodka.exe` with everything listed for 0.4.12–0.4.14. Update and everything works as described; no settings change is needed.
- **Release check:** both programs now carry a build ID, and the release script refuses to package an executable from any other build, so this cannot happen again. `vodka.exe` writes its build ID at the top of its log.
- **VI-Ultrawide credits** are back in `licenses\` (left out of the v0.4.14 zip).

## 0.4.14 — City CPU Pack (+7% FPS), DualSense Adaptive Triggers & Haptics, DLAA / Ultra Quality, Simple F9 Overlay

Drop-in update over `v0.4.13` with **zero shader-cache or PSO-cache invalidation**:

- **City CPU Performance Pack (+2.25 fps / +7.4% median in city A/B benchmark on RTX 3070, even larger on CPU-bound setups):**
  - **8-shard fed graphics heap (`#3859`):** eliminates global mutex contention across worker threads and copies upload bytes outside the lock.
  - **Pager refusal spin-loop backoff (`#3746`):** stops streaming threads from burning a full CPU core when VRAM budget saturates in the city.
  - **Intel `CLZERO` load-time binary patching (`#4648`):** replaces Xbox `clzero` zeroing loops with native x86-64 thunks on Intel CPUs instead of trapping via Windows VEH exceptions.
  - **Multi-threaded row-band texture detile (`#3635`):** splits large (>= 16 MiB) texture detiles across up to 4 threads.
  - **Faster decompression, audio & memory:** `libdeflate 1.27` (3x faster zlib), `libopus 1.5.2`, XMA 2-level O(1) VLC + `quant_table()`, and 256 MB arena page retention (`LARP_ARENA_KEEP`, default 256 MB).
  - **Direct GPU alias copies (`LARP_ALIAS_DIRECT`):** copies same-family aliased textures directly on the GPU; opt-in `LARP_ASYNC_COMPUTE=1` for true compute queue.
- **DualSense adaptive triggers, PS5 rumble, light bar & USB haptics (#48, #52, #55):** ported from LarpCity (`#1525`, `#840`, `#1380`, `#1672`) with launcher controls under **Controls** (adaptive triggers, trigger strength, light bar, USB haptics).
- **Native / DLAA and Ultra Quality upscaler modes (PR #46 by @endcerro):**
  - **Native / DLAA (1.0):** renders at full output resolution (DLAA on DLSS, Native AA on FSR). Series X only (hidden and safely clamped to Quality on Series S).
  - **Ultra Quality (0.77):** 1472x832 at 1080p, between Quality and Native, works on both profiles.
- **Simple F9 Performance Overlay:** pressing **F9** now cycles **Off → Simple** (compact 2-row corner HUD: FPS, frame-gen rate, frame time, and 1% low) **→ Full** (graph, lows, GPU, CPU, busiest thread, RAM, VRAM breakdown, pipelines) **→ Off**. `LARP_PERF_OVERLAY=mini` starts in Simple mode.
- **Controller tutorial pop-ups fix:** detects connected Xbox/XInput controllers at startup (matching PlayStation detection) so tutorial pop-ups show controller prompts instead of keyboard keys.
- **Smarter crash banner & launcher guard (#32):** GPU reset (`0x887A0005`) banners only suggest fixes not yet applied in PC Setup (with 1-click **Apply missing fixes** / **Open Graphics Settings** / **Open Logs Folder** buttons), and the launcher refuses to spawn `vodka-launcher.exe` recursively if mistakenly selected instead of `vodka.exe`.

## 0.4.13 — Ultrawide, CPU in the Overlay

- **Ultrawide support (#35):** new **Ultrawide** toggle in the Graphics page. With it on, the game renders at your monitor's own resolution (21:9 such as 3440x1440, 32:9 such as 5120x1440, or any other shape) with the HUD, menus and loading art laid out for it. This is [VI-Ultrawide](https://github.com/outcome/VI-Ultrawide) v0.1.9 by **outcome**, built into `vodka.exe`; thanks to outcome for it. Options (fixed resolution, FOV, HUD size) are in `ultrawide\uw-options.ini`. Off by default.
- **CPU in the performance overlay (F9):** VODKA's CPU use, the whole PC's, and the busiest thread as a share of one core (shown in orange from 90 %, where that thread limits the frame rate).

## 0.4.12 — Black Textures Fix, PC Setup, Mods Folder

- **Fewer black or flashing cars, faces, props and terrain on NVIDIA (#31, #36, #38):** ported LarpCity's fix (PR #2811) for an NVIDIA driver bug that hands some shaders an older draw's data, which got worse over a session and happens on every VRAM size. The shader cache is rebuilt once after updating.
- **New PC Setup page:** checks pagefile, NVIDIA shader cache profile, the GPU used on two-GPU PCs, hardware-accelerated GPU scheduling, driver, game files, controller remappers, overlays, RAM and disk, and the right settings for your VRAM (Series S; texture detail −2 on 6 GB cards). **Apply all recommended** fixes them in one go. Opens once on first start.
- **Import saves from LarpCity:** PC Setup finds LarpCity saves (or a folder you pick) and copies them in, backing up your VODKA saves first.
- **Mods folder:** `.dll` / `.asi` mods in `mods\` beside `vodka.exe` load before the game starts (ported from LarpCity; `.asi` files beside ViceHook are left to it; `LARP_NO_MODS=1` turns it off).
- **MFG-Unlocker menu no longer pops up on first start:** VODKA already configures it; open it with its hotkey when you need it.
- **Clearer crash messages:** `0xE06D7363` crashes now say what failed with a hint, and crashes while preparing shaders get their own advice (click Prepare Shaders again; it continues where it stopped).
- **NVIDIA only:** VODKA is now stated as NVIDIA-only. AMD users: please use LarpCity's AMD build.

## 0.4.11 — Series S at 4K Crash Fix

- **Series S no longer crashes at start with a 4K output (`0x80000003` at `+0x247af2d`):** switching the console profile to Series S after playing on Series X (which saves a 3840x2160 output), or choosing 4K on Series S, crashed the game right away. VODKA now sizes the title's back-buffer memory for 4K on both profiles.

## 0.4.10 — Update Mirror

- **Updates keep working when GitHub is down:** the launcher checks GitHub first and falls back to the mirror at [git.gtahub.st/skuza/vodka](https://git.gtahub.st/skuza/vodka) when GitHub cannot be reached or the download fails. Each download is still checked against the `SHA256SUMS.txt` of the release it came from.

## 0.4.9 — Foliage Vertex Explosion Fix

- **No more vertex explosions on palms, plants and ground cover (#16):** the four hand-written mesh shader replacements added in v0.4.6 (`adc5c689`, `89a62261` foliage, `a6a6702e` ground cover, `b7a81f5b` PBR mesh) are no longer shipped, and `vodka.exe` skips them even if an older copy is still in `shader-replace\` (the launcher update only adds files); the layer's own translated shaders are used for them again. The foliage ones mixed up meshlets in packed groups, so some triangles joined vertices from the wrong meshlet. Thanks to @dliedke for narrowing it down.

- **Clearer crash message (#12, #15):** when VODKA itself stops on an internal error, the launcher now says so and shows where, instead of blaming VRAM, the pagefile or the GPU choice.

## 0.4.8 — Borderless Letterboxing on 16:10 & Ultrawide, Community & Support Links

- **Borderless fullscreen keeps the picture's shape (PR #22 by @SixEyedVixen):** on monitors that are not 16:9 (16:10 such as 2560x1600 or 1920x1200, ultrawide such as 3440x1440), borderless mode no longer stretches the 16:9 picture. The game window is sized to the picture and centred, with black bars over the rest of the monitor; the bars hide when the game is minimized and follow the window to another monitor or after a display or scaling change. 16:9 monitors behave as before. `LARP_BORDERLESS_STRETCH=1` brings back the stretched picture. Not applied under Wine.
- **Launcher:** new **Join Fluxer** (VODKA community server) and **Support VODKA** (Ko-fi) buttons at the bottom of the sidebar, above the version card. They open in your default browser.
- **README:** links to the [VODKA Fluxer server](https://fluxer.gg/KWtkSeP9) and [Ko-fi](https://ko-fi.com/skuza).

## 0.4.7 — AMD RX 9070 XT `amdxc64.dll` Crash Fix, Async Opus/DSP Audio Crackling Cure, O(1) XMA Cursor & Fixed Launcher Crash Log Reader

Drop-in stability & audio hotfix over `v0.4.6` built with **Fat LTO (`x86-64-v3`)** and `vodka-launcher.exe` `0.4.7`:

- **AMD RDNA4 / RX 9070 XT `amdxc64.dll+0x861b9f` Crash Fix (Issue #8, LarpCity `#1723`):**
  - `getDimensions` on descriptor-heap buffers now uses a dedicated non-uniform handle (`size_view_handle` in `lower.rs`), `merge()` keeps uniform and non-uniform heap-handle indices apart (`heap_index_kinds` in `opt.rs`), and `fold_uniform_wave_reads` no longer clears `nonUniformIndex` on handles feeding `getDimensions`. Fixes the repeatable `0xC0000005` (`read 0x8`) crash in `amdxc64.dll` during shader compilation on RX 9070 XT (Adrenalin 25.x / 26.x).
- **Audio Crackling Fix — Async Opus Decode & DSP Reverb + O(1) XMA Reads (Issue #7, LarpCity `#3858` & `#3828`):**
  - **Async Opus & DSP Convolution (`apu.rs`, `dsp.rs`, `LARP_AUDIO_ASYNC`, default on):** Moves Opus packet decoding (`1..=4` `THREAD_PRIORITY_HIGHEST` workers) and 1024-frame FFT convolution reverb (`1..=2` `THREAD_PRIORITY_HIGHEST` workers) off the title's real-time audio mixing thread, preventing audio crackles during frame pacing or streaming spikes.
  - **O(1) Sequential XMA Frame Cursor (`xma.rs`, `audio.rs`):** Adds `PacketCursor` to carry the within-packet frame index across sequential XMA reads instead of rescanning from `first_frame_bit` on every frame (`O(N^2)` → `O(1)`).
- **Fixed Launcher Crash Log Lookup (`launcher/src-tauri/src/process.rs`, Issue #9):**
  - Fixed `read_recent_crash_tail` resolving `data\data\7952987A\crashes.log` instead of `data\7952987A\crashes.log`, so exact `0x80000003` offsets (like `+0x2237178` missing/corrupt `appdata0.rpf`) and faulting DLLs are now diagnosed reliably.

## 0.4.6 — Live Mid-Game KBM/PS5/Xbox Button Prompts, Native PS5/DS4 Controller Support (No SDL3 Needed), Crash Diagnostics & LarpCity Stability/Streaming PRs (0% Shader & PSO Cache Impact)

Drop-in update over `v0.4.5` with **0% DXIL shader-cache and 0% PSO-cache invalidation** (all cached shaders, pipelines, saves, settings, and runtimes stay intact). Built with **Fat LTO (`x86-64-v3`)** and `vodka-launcher.exe` `0.4.6`:

- **Live Mid-Game Auto-Switching Button Prompts (`Prompts = auto` — KBM ↔ PS5 ↔ Xbox, ported from LarpCity `#3135`):**
  - Embeds PC key caps, PlayStation symbols, and stock Xbox icons together into a single live Scaleform icon movie (`larp_live.LiveIcon`) with an `ApplicationDomain.getDefinition` detour, so **every prompt already on screen** (HUD, instructional buttons bar, weapon wheel, map, settings, doors, vehicles, QTEs) switches live on the very next frame based on the last active input device, with stick-drift filtering and a 4-count raw mouse motion threshold so bumping the desk doesn't flip prompts.
- **Native Windows HID PlayStation Controller Support (`gameinput/playstation.rs`):**
  - DualSense, DualSense Edge, DualShock 4, and Sony Wireless Adapter now work out of the box over **USB and Bluetooth** with **zero `SDL3.dll` required** (automatically falls back to native HID whenever SDL3 is not installed or doesn't claim the pad), fixing "No controller input" reports on PS5/PS4 pads.
- **Ported LarpCity Stability & Streaming PRs:**
  - **`#3033` (`fence.rs`, `queue.rs`):** Held queue `Wait`/`Signal` entries now retain a COM reference (`FenceRef`), preventing `0xC0000005` use-after-free crashes when a fence is released while queued.
  - **`#3951` (`dstorage.rs`):** Per-worker `ReOpenFile` handle pool eliminates Windows `FILE_OBJECT` lock serialization across storage workers (~4× faster parallel archive reads during loading and driving).
- **Friendly Crash Diagnostics in VODKA Launcher (`launcher/src-tauri/src/process.rs`):**
  - Automatically reads `data\7952987A\crashes.log` on non-zero exit and displays plain-English causes & fixes for `0xC0000005`, `0x887A0005`/`0x887A0006` (GPU device removed), `0xC0000409` (`WaterTarget`/iGPU/pagefile), `0x80000003` (exact `+0x...` game assertion offsets), and exit `78` (unsupported GPU).
- **Known Issue:**
  - **Glass RT reflections (#5):** Jason's body/clothes are missing in glass ray-traced reflections (only hair/cap/beard silhouette appears); tracked in [#5](https://github.com/skuza-oss/vodka/issues/5).

## 0.4.5 — HDR10 Output, Ray Tracing Off Moved to Advanced & Missing `shader-replace` Pre-Launch Guard (0% Shader & PSO Cache Impact)

Drop-in update over `v0.4.4` with **0% DXIL shader-cache and 0% PSO-cache invalidation** (all cached shaders, pipelines, saves, settings, and runtimes stay intact). Built with **Fat LTO (`x86-64-v3`)** and `vodka-launcher.exe` `0.4.5`:

- **HDR10 Output (`hdr = on` / `LARP_HDR=1`, ported from Darner/bandaid):**
  - Queries Windows HDR display luminance via `IDXGIOutput6` (`XDisplayTryEnableHdrMode`), sets `DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020` + HDR10 static metadata on 10-bit swap chains, and falls back cleanly to SDR when Windows HDR is off.
  - Handles two-plane HDR10 presentation (Series S HUD plane over HDR10 scene) with sRGB→BT.2020→PQ UI conversion at configurable paper white (`LARP_HDR_PAPER_WHITE`, default 150 nits), PQ-encodes the in-game `F9`/`F10` overlays, and wires `TRANSFER_PQ` into FSR Frame Generation.
  - Selectable via **VODKA Launcher** (**Settings → Graphics → HDR10**), the in-game **F10 → Picture** menu, `settings.ini` (`hdr = on | off`), or `LARP_HDR=1`.
- **Moved Ray Tracing Off to Advanced (`launcher`):**
  - Removed **Ray tracing** from the **Play** screen Quick Settings and moved it to **Settings → Advanced** with a clear warning, since the title relies on hardware RTGI/reflections and turning RT Off causes broken indoor lighting and blown-out bloom.
- **Friendly Missing `shader-replace` Pre-Launch Check (`launcher`):**
  - Validates that the `shader-replace` folder exists beside `vodka.exe` before launching and shows a clear message telling users to extract the full `vodka-win64.zip` archive instead of failing with exit code 1.

## 0.4.4 — Redesigned VODKA Launcher UI (Downhill Revived-Style Shell, Archivo Typography & Interface Scaling) (0% Shader & PSO Cache Impact)

Drop-in launcher update over `v0.4.3` with **0% DXIL shader-cache and 0% PSO-cache invalidation** (all cached shaders, pipelines, saves, settings, and runtimes stay intact; `vodka.exe` runtime is identical to `v0.4.3` Fat LTO `x86-64-v3`):

- **New Downhill Revived-Style Launcher Shell (`launcher/src/shell.css`, `main.ts`):**
  - Clean sidebar rail with the VODKA wordmark and a persistent footer bar holding live status, **Prepare Shaders**, and the **Play / Stop** button.
  - Bundled **Archivo** webfont (`archivo-latin.woff2` / `archivo-italic-latin.woff2`, SIL OFL) and rebuilt layout strictly using the 14 existing theme tokens so every color theme continues to sync seamlessly.
  - Redesigned **Play** screen quick-settings rows, live FPS/stats panel, unified page headers, and cleaner **Settings** tab bar.
- **Interface Size / WebView Zoom (`Appearance → Interface size`):**
  - Added live UI scaling powered by Tauri's `getCurrentWebview().setZoom(...)` (with `core:webview:allow-set-webview-zoom` capability) and updated default window dimensions (`1040×700`, minimum `820×560`, dark `#0c0b0a` background on startup to prevent white flash).

## 0.4.3 — HDR-Safe AMD RCAS/CAS Sharpening (Replacing NIS) + Native Hybrid Rockstar PC Keyboard & Mouse + PC Key-Cap Prompts (0% Shader & PSO Cache Impact)

Drop-in update over `v0.4.2` with **0% DXIL shader-cache and 0% PSO-cache invalidation** (all cached shaders, pipelines, saves, settings, and runtimes stay intact). Built with **Fat LTO (`x86-64-v3`)**, `_Mtx_init_in_situ` verified, `384/384` unit tests passing, and `vodka-launcher.exe` `0.4.3`:

- **HDR-Safe AMD RCAS & CAS Sharpening (`larp-gpu/sharpen.rs`, replaces NVIDIA NIS):**
  - Dropped NVIDIA NIS (`nis/` removed) and added native compute shaders for **AMD FidelityFX RCAS** (default — analytical anti-ringing lobe bounds + single-pixel denoise damping for RT/DLSS) and **AMD FidelityFX CAS** (3×3 contrast-adaptive micro-contrast), selectable live via **VODKA Launcher** (**Settings → Upscaling & Frame Gen**), the in-game **F10 overlay**, `settings.ini` (`upscaler_sharpener = rcas | cas`), or `LARP_SHARPENER`.
  - Both shaders wrap linear pre-tonemap HDR in a hue-preserving perceptual Reinhard transform with a local neighborhood radiance ceiling, eliminating NIS's dark halos, shimmering midtones, and bloom blowups.
  - Default upscaler sharpening is now subtle **`0.2` HDR-safe RCAS** (`Auto (0.2)`), easily adjustable (`0.1`–`1.0`) or disabled (`Off`) live.
- **Native Hybrid Rockstar PC Keyboard & Mouse Support (ported from `CNF-Mouse-Keyboard`, `Night6767/NativeKeyboardandMouse`, `Darner`, and `larpcity/larp`, GPL-3.0-or-later):**
  - **Surgical Native RAGE Action Bridge (`larp-hle/native_actions.rs`):** Scroll-wheel weapon switching (`WheelUp`/`WheelDown` on foot and in Weapon Wheel, leaving Map zoom & Menus untouched), `H` headlights without ducking, `G` quick-throw / detonate explosives, `X` swap camera shoulder while aiming (suppresses jump), `Ctrl` underwater dive, `RMB` car/boat drive-by aim without braking or opening Weapon Wheel, and **0 ms** instant minigame right-stick detection (lockpicking, hotwiring, fishing).
  - **Per-Seat Driving, Boats, Aircraft & Smart Camera Auto-Center (`larp-hle/vehicle.rs`, `mouselook.rs`):** Land vehicles (`W`/`S` gas/brake, `Shift`/`Ctrl` lean, `Space` handbrake, `LMB` fire, `RMB` aim), boats (`Space` stays boat-to-boat jump), Cinematic Camera (`Space` Auto Drive, `LMB`/`RMB` speed), aircraft (`Q`/`E` rudder yaw, `Space` fire), wheelchair detection, and `VehicleAutoCenter = auto` (1.5 s GTA V PC free-look hold, `F8` cycles live).
  - **PC Keyboard Key-Cap & PlayStation Button Prompts (`larp-game/prompts.rs`, `Prompts = auto`):** Replaces on-screen Xbox icons with crisp vector PC key caps dynamically matching `bindings.ini` (switchable to `auto`, `keys`, `xbox`, or `playstation`).
  - **Live `F10 → Controls` Editor & Upgraded Launcher Keybinds Tab (`menu.rs`, `bindings.rs`, `launcher`):** Live in-game rebinding (including `Mouse1`–`Mouse5` and `CapsLock`) with atomic saves, `0xE000` extended scan codes, Settings header/separator hover skip & scroll-edge clipping, controller coexistence without stationary mouse stealing focus, automatic default `bindings.ini` creation, and `Classic` in-game controller scheme reminders.

## 0.4.2 — Borderless Fullscreen Default, Window Modes & Alt-Tab Pipeline Compilation Fix (0% Shader & PSO Cache Impact)

Drop-in update over `v0.4.1` with **0% DXIL shader-cache and 0% PSO-cache invalidation** (all cached shaders, pipelines, saves, settings, and runtimes stay intact). Built with **Fat LTO (`x86-64-v3`)**, `_Mtx_init_in_situ` verified, `274/274` unit tests passing, and `vodka-launcher.exe` `0.4.2`:

- **Window Modes (`Borderless Fullscreen` default + `Windowed`) — ported from `larpcity/larp` (`#116`, `#804`, `#1650`, `#2533`):**
  - Launches into **Borderless Fullscreen** by default with Direct Flip / Independent Flip (MPO), G-SYNC/VRR support, and instant Alt+Tab.
  - Added **Window mode** (`Borderless` | `Windowed`) to the **VODKA Launcher** (**Settings → Graphics**), the in-game **F10 overlay** (live switching, `When::Now`), `settings.ini` (`display_mode`), and `LARP_DISPLAY_MODE` env var, while keeping **Alt+Enter** instant toggling in sync.
  - Added **Per-Monitor DPI v2** borderless placement (`PerMonitorDpiAwareness`) so 125%/150%/200% Windows scaling places borderless windows at exact physical monitor pixels, plus oversized-swapchain / Composed Flip `WM_ACTIVATE` topmost Z-order handling so Alt+Tab never gets trapped behind the game.
- **Fixed Alt-Tab Pipeline Compilation Slowdown on Windows 11 (`larp-hle/runtime.rs`, `larp-gpu/pipeline/make.rs`):**
  - Opted the process out of `PROCESS_POWER_THROTTLING_EXECUTION_SPEED` (Windows 11 EcoQoS / background CPU throttling) in addition to `PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION`.
  - Opted `larp-pipelines-*` compile workers out of `THREAD_POWER_THROTTLING_EXECUTION_SPEED` and kept them at `THREAD_PRIORITY_NORMAL` during bulk startup/loading pipeline compilation (`HOLD` / `AT_PHASES`), automatically dropping back to `THREAD_PRIORITY_BELOW_NORMAL` once gameplay begins so Alt-Tabbing to a browser no longer starves pipeline builds.

## 0.4.1 — Fixed Warm-Start & Startup Blocky Shadows + DLSS Ray Reconstruction Car-Window & Denoiser Fixes (0% Shader Cache Impact)

Drop-in update over `v0.4.0` with **0% DXIL shader-cache invalidation** (all 25,689 translated shaders stay cached; static-sampler PSO blobs re-save once on first launch via NVIDIA's driver cache). Built with **Fat LTO (`x86-64-v3`)**, `_Mtx_init_in_situ` verified, `211/211` `larp-gpu` + `larp-game` unit tests passing, and `vodka-launcher.exe` `0.4.1`:

- **Warm-Start Blocky Shadows & Scrambled Static Samplers Fix (ported `larpcity/larp` `#1858` + `#3431`):**
  - Added [samplers.rs](crates/larp-gpu/src/pipeline/samplers.rs) priming all **27** static samplers in a fixed deterministic order right after `D3D12CreateDevice` on Windows NVIDIA and hashing their hardware table places into PSO blob names — permanently fixing warm-start blocky shadows and sampler mismatches across launches.
- **First-30s Blocky / Missing Shadows Fix (`pipeline/host.rs`):**
  - Kept depth-only shadow-map / static shadow-cache passes (`NumRenderTargets == 0`) synchronous while leaving depth-tested color world geometry (`NumRenderTargets > 0`) asynchronous, preventing dropped shadow casters during initial shadow-cache population.
- **DLSS Ray Reconstruction Car-Window Red Artifact & Shadow Grain Fix (`run.rs`, `larp-game`, `dlss.rs`, `rr.rs`, `rr/convert.rs`):**
  - Stopped automatically disabling the title's shadow and reflection spatial denoisers under `ray_reconstruction = on` (eliminating red/salmon car-window reflection blotches, stationary shadow grain, and `-16%` to `-34%` reflective-scene GPU regressions; `LARP_TITLE_DENOISERS=0` / `=reflections` kept as opt-in switches).
  - Wired `DLSS.Input.Bias.Current.Color.Mask` into DLSS Ray Reconstruction (preferring the title's reactive transparency mask with a computed `R8_UNORM` bright-specular reactive fallback).

## 0.4.0 — Open-World Performance Sprint (+19.7% City FPS vs LarpCity v1.2.6-rc.2), DLSS Ray Reconstruction, Lock-Free Recording & Water Foam Fix

Major performance, visual quality, and correctness release built with **Fat LTO (`x86-64-v3`)** and `_Mtx_init_in_situ` verified:

> **Note:** Because `v0.4.0` includes the `#3145` DXIL optimizer and water-foam shader fixes, shaders will re-translate once on first launch (or ahead of time via `vodka.exe prepare-shaders`). Your saves, settings, and runtimes are untouched.

- **Open-World CPU & GPU Performance Sprint (`larp-gpu`, `larp-formats`, `larp-hle`, `apps/larp`):**
  - **Lock-Free Recording & Sharded Hot Maps (`subrender.rs`, `draw.rs`, `list.rs`, `passes.rs`, `texevents.rs`):** Sharded hot lookup maps, cached `DispatchMesh` List7 recording paths, and eliminated recording-thread mutex contention — cutting dense open-world City CPU frame prep by **38.1%** (`3.9 ms` vs `6.3 ms` on `LarpCity v1.2.6-rc.2`).
  - **GPU Queue Overlap & Coalesced Uploads (`host.rs`, `heapfeed.rs`, `fence.rs`, `mips.rs`):** Coalesced graphics uploads, early copy-fence dispatch, deferred detiling, `mimalloc` global allocator, **AVX2 BCPack** texture decompression, and 2-worker XMA audio decoding (`#2458`).
  - **DXIL Shader Optimizer (`larpcity/larp` `#3145`, `#3096`, `#3121`, `#1965`):** Multi-pass bitcode optimizer (`opt.rs`) + updated hand-written compute shader replacements (`111` signed `.dxil` total, including `b1317a69b11072be`).
- **DLSS Ray Reconstruction & RTX 20/30 INT8 Acceleration (`larp-gpu`, `vodka-launcher.exe` `0.4.0`):**
  - Ported **DLSS Ray Reconstruction** (`PR #930`, `rr.rs` + G-buffer conversion) and RTX 20/30 **INT8 DLSS-G acceleration (`dlssg_sm86`)** with full launcher & `scripts/get-runtimes.ps1` support.
- **Expanding Water Foam Bug Fix & Upstream Water/SSR Fixes (`larp-shader`):**
  - **Water Foam Simulation Fix (`bitcode.rs`, `lower.rs`):** Guarded `v_mul_legacy_f32` (`0.0 * ±Inf` / `0.0 * NaN` always returns `0.0`), expanded `strict_fp_insts()` across the full backward dataflow cone of `dx.op.isSpecialFloat.*` / `ORD` / `UNO` and non-finite producers/consumers (`ShallowWaterSim:CS_SweepX/Y/Sweep`, `PS_FoamIntensity`, `PS_InteractionFoam`), and preserved the `< 1.0` clamp in `fract()` under `fast_fp` (`ShallowWaterSim:CS_AdvectionStep`) — fixing the expanding white foam band covering open water.
  - **Upstream Water/SSR Fixes:** Ported `larpcity/larp` `#3251` (`rcp_quantized`/`rcp_rounded`, fixing 4×4 water/glass SSR squares on NVIDIA) and `#3531` (`CS_CullWaterPatchesUsingCalmingInfo` + plane-shot idle LDS read fault). All `148/148` `larp-shader` unit tests pass.

### Benchmark Summary (`v0.4.0` vs `LarpCity v1.2.6-rc.2` — Back-to-Back Warm Runs)
Measured on **RTX 3070 8 GB + Ryzen 5 7600**, Xbox Series S preset, **1920×1080 DLSS Quality (Preset K)**, **Hardware Ray Tracing ON**, **Native / Frame Generation OFF**, 8 workers, `-NoCardTimes`:

| Benchmark | **VODKA v0.4.0** | LarpCity `v1.2.6-rc.2` (`06c7b857`) | Gain |
| --- | ---: | ---: | ---: |
| **City — Median (120 s open world)** | **`30.4 fps`** (`33.0 ms`) | `25.4 fps` (`39.4 ms`) | **+19.7%** (`+5.0 fps` / `-6.4 ms`) |
| **City — Matched Draws (`8.4k–9.1k`)** | **`29.8 fps`** | `26.0 fps` | **+14.6%** (`+3.8 fps`) |
| **City — 1% Low (p99 frametime)** | **`23.4 fps`** (`42.8 ms`) | `20.4 fps` (`49.1 ms`) | **+14.7%** (`+3.0 fps`) |
| **City — CPU Frame Prep** | **`3.9 ms`** | `6.3 ms` | **-38.1%** (`-2.4 ms`) |
| **Prologue — Median (best of 2 `rc.2`)** | **`47.0 fps`** | `43.2 fps` | **+8.8%** (`+3.8 fps`) |
| **Prologue — 1% Low (p99 frametime)** | **`36.2 fps`** | `33.0 fps` | **+9.7%** (`+3.2 fps`) |
| **Prologue — Peak VRAM** | **`6,122 MB`** | `6,414 MB` | **-292 MB** |

## 0.3.2 — Phone/Map/Shirt Streaming Fix, DLSS MIP Bias, Boxon CPU/Bandwidth Turbo, First-Person View & DualSense Touchpad (0% Shader & PSO Cache Impact)

Drop-in update over `v0.3.1` with **0% shader-cache and 0% PSO-cache invalidation** (keeps your entire warm shader/PSO cache, saves, settings, and runtimes). Built with **Fat LTO (`x86-64-v3`)**, `_Mtx_init_in_situ` verified, and **234+ unit tests passing**:

- **Phone/Map Stall & Stuck Low-Res Shirt/Textures Fix (`larpcity/larp` `#2411`, fixes `#2026` & `#2062`):**
  - Preserves the native `3977 MB` total streaming pool on 8 GB GPUs while still scaling category targets (`2416 MB`), reserves large-block costs before allocation, and allows existing small-page slots to be reused at the budget limit — fixing black/delayed in-game phone & map screens and character clothing/world textures getting stuck blurry.
- **Automatic DLSS/FSR Texture Sharpness (`larpcity/larp` `#2018`, `LARP_MIP_BIAS`):**
  - Applies NVIDIA's official `log2(render_w / display_w) - 1.0` sampler LOD bias (`auto`, `auto-soft`, or explicit float; `LARP_MIP_BIAS=0` to disable) while DLSS/FSR is active so textures stay crisp under DLSS Quality.
- **Black Phone Photos & Heap Leak Fixes (`larpcity/larp` `#2259`, `#1836`, `#1903`):**
  - Brackets `copy_into_block` readbacks with `COPY_SOURCE` Enhanced Barriers (fixing black in-game phone camera photos on AMD), evicts per-heap caches when descriptor heaps are destroyed (`#1836`), and computes F9 1%/0.1% frame-time lows consistently in O(N) (`#1903`).
- **City CPU, Write-Watch & Copy-Queue Turbo (`Androtim/MiniXS` `#482` / `CaullenOmdahl/Boxon` + `larpcity/larp` `#1066`, `#1073`, `#1161`, `#1566`, `#1602`, `#1926`, `#2158`, `#2159`, `#2167`):**
  - 64-way address-striped `watch.rs` (`JOURNALS[64]`, `WRITE_WATCH_LOCKS[64]`, two-level lock-free `PUBLISHED` bitmap, off-lock VEH block opening) + single-pass mapped-view alias lookup (`#1926`).
  - 4 KiB sub-page dirty tracking (`LARP_DIRTY_4K`) + 2 MiB `cold_skip` (`LARP_COLD_SKIP`) cutting shadow upload bandwidth, plus hybrid 1.5 ms frame-pacing spin tail (`frame.rs`) and dynamic `avrt.dll` MMCSS `"Games"` worker boost (zero static import).
  - Early copy-fence signaling during prep (`#1161`), preordered disjoint copy streaming (`#1066`/`#1073`), coalesced `heapfeed` copy regions (`#1602`), seqlock `finals` bounds (`#1566`), sorted-cursor RT instance scan (`#2167`), and retained allocator/query capacities (`#2158`/`#2159`).
  - **Measured gains (even before Fat LTO):** Prologue 1% low jumped to **`36.70 fps`** (new all-time record, **+11.30 FPS vs v0.2.2**), `3000–4500` draws broke **`40.70 fps`**, `cpu_med` hit **`2.90 ms`**, and City `7000+` draws 1% low jumped to **`27.60 fps`** (with `LARP_CARD_TIMES=1`).
- **HLE Stability & QOL Pack (`larpcity/larp` `#86`, `#2151`, `#2215`, `#2217`, `#2287`, `#2392`, `#2485`, `#2514`):**
  - **First-Person View Toggle (`#86`):** Toggle first-person camera via **`F7`**, the **`F10` menu**, or `LARP_FIRST_PERSON=1` (diagnostic capture moved to `F6`).
  - **DualSense / DualShock 4 Touchpad (`#2485`):** Touchpad click now maps cleanly to `VIEW` (camera/interaction).
  - **Keep Compiled Pipelines on Exit/Restart (`#2514`)**, zero-alloc keyboard polling (`#2151`), `ID3D12Fence::SetEventOnCompletion(NULL)` blocking (`#2215`), `XTaskQueueTerminate` & `XAsyncGetStatus` race fixes (`#2217`/`#2287`), and `xmem` placeholder joins (`#2392`).

## 0.3.1 — Black Close-Up Terrain & Streamed Texture Fixes (0% Shader Cache Impact)

Fixes black ground/terrain textures appearing up close (and intermittent black placed-texture slots) with **zero shader-cache invalidation**:

- **First-Filled Mip Level View Clamping (`LARP_FILLED_LEVELS`, default ON; `=0` to disable) — ported from `DropItLikeItsHot` (`RicerBoy/DropItLikeItsHot`) / `larpcity/larp` `#764`:**
  - When a placed texture's finer mip levels (`mip 0`/`mip 1`) have unmapped pages that would otherwise sample as zeros (rendering normal from afar on coarse mips, then black up close), views now clamp to the first mip level whose bytes are all present (`shown_from`) and re-check every 8 frames (`filled_watch`) to automatically upgrade the slot once finer mips arrive.
- **Placed Descriptor Remake & Pending Heap Queue Fix — ported from `larpcity/larp` `#939` + `Androtim/MiniXS` `#469` / `#471`:**
  - Fixes a `normalize_placed_desc()` interaction where re-placing a texture of the same shape at the same address reused the prior normalized descriptor key, causing `mirror` / `texture_drain` to skip rebuilding the D3D12 SRV before `unmake_shown` nulled the old texture's slot (black squares/ground patches).
  - `placed_record()` and `texture_drain()` now force `descriptor::remake()`, and `remake()` shares `with_host_or_pending()` so slots written before a shader-visible heap materializes are queued in `heap.pending` instead of silently dropped.
- **DirectStorage Unrun Mip-Read Cleanup — ported from `larpcity/larp` `#2231`:**
  - Calls `larp_gpu::mips::landed(into, false)` whenever unrun mip reads are dropped in `close_lane` or early-return `queue`, preventing leaked transient mip buffers and stuck `reads_pending` state.

## 0.3.0 — Major FPS & 1% Low Overhaul, Audio Crackling Cure, RAM/VRAM Leak Fixes, Fat LTO + PGO & Themed Overlays

Massive performance, stability, audio, memory, and UX release built with **Fat LTO + real Prologue/City Profile-Guided Optimization (`x86-64-v3`)**, integrating verified fixes from upstream `larpcity/larp` (GPL-3.0-or-later) and **GIMZZY v3.0.0** (GPL-3.0-or-later):

- **Audio Crackling Cure (`larp-hle` — ported from GIMZZY v3.0.0):**
  - Elevated the XMA decoder thread to `THREAD_PRIORITY_TIME_CRITICAL` with Windows MMCSS `"Pro Audio"` registration (`critical=true mmcss=true`) and preserved Windows wake priority boosts (`LARP_PRIORITY_BOOST=keep`).
  - Enabled x86_64 MXCSR Flush-to-Zero + Denormals-Are-Zero (`0x8040`, default ON; `LARP_DENORMALS=keep` to opt out) on all title and audio threads to eliminate denormal CPU spikes.
  - Added a 60 ms decoded-ahead XMA lead buffer, pooled `(VecDeque<i16>, Vec<i16>, Vec<u8>)` audio scratch wired to VODKA's `xma::read_frame_into()`, non-blocking `try_lock()` instant refill in `advance_read()` (with ring wrap fix), 50 ms `dry_since` underrun hold + `refill` resume, and pooled `OpusDecoder` instances in `apu.rs`.
- **RAM & VRAM Leak Fixes + Hitch Elimination (`larp-gpu`, `larp-hle` — GIMZZY v3.0.0 + upstream `#1017`, `#1403`, `#1549`, `#1585`, `#1717`):**
  - Added NVIDIA DXCache working-set trimmer (`drivercache.rs`, `LARP_DRIVER_CACHE_TRIM`, default ON) using `VirtualUnlock` — reclaimed up to **2,992 MB (~3.0 GB)** of system RAM working set in live open-world runs.
  - Added non-blocking `sweepfree` retirement (`LARP_SWEEP`, `LARP_BURY_LAG=64`) eliminating multi-second GPU settle hitches, and `cardwait` (`LARP_CARD_WAIT`) with 1 s wait slices and device-removal watchdog.
  - Gated diagnostic `PLACED_RAW`/`PLACED_TWINS` tables behind `#[cfg(feature = "diagnostics")]`, normalized placed descriptors with an unconditional 1M ownerless cap, and added a lock-free epoch-validated per-frame placed-view shape ring (`LARP_VIEW_SHAPES`).
  - Ported size-segregated texture heaps (`#1017`, preserving VODKA's 32 MiB compact mode), 16 MiB GPU-owned copy slabs (`#1717` `ownedslab.rs`), 4-arena idle staging cap (`#1403`), DirectStorage RAM-capped workers & exact 48-byte store keys (`#1549` + GIMZZY `dstorage/store.rs`), and BCPack/XMA/Opus/DSP scratch reductions (`#1585`).
  - Peak Prologue VRAM dropped by **>1.0 GB** (`7428 MB` → **`6415 MB`**); City open-world peak VRAM sits at **`5867 MB`** on RTX 3070 8 GB with Hardware RT ON.
- **CPU, GPU, DXR & Compute RT Performance (`larp-gpu`, `larp-formats`, `shaders/replace`):**
  - Optimized **81 compute-only RT & shadow HLSL replacements** (removed release `u252` counter atomics in all 6 `RaytraceVBuffer` shaders — dropping the #1 RT shader `6d7fe7745ab9c6d8` from `1.442 ms peak / 0.425 ms avg` to `< 0.10 ms`; added 253 `RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES` flags across 48 `RayQuery` shaders; kept all vertex/mesh/pixel `SV_Position` untouched). All 110 `.dxil` validated with Windows SDK `dxil.dll`.
  - Ported `#1444` 2 MiB VRAM `LiveSlab` + `RwLock` fast path + `INSTANCES` `Load4` + scoped UAV barriers, plus `LARP_RT_FAST_TRACE` (`PREFER_FAST_TRACE` for TLAS & static BLAS).
  - Ported scoped Enhanced `D3D12_BUFFER_BARRIER`s, `#1477` 64→1 group-aggregated clamp atomics, `#1437`/`#1447`/`#1459`/`#1526`/`#1713`/`#1716` (CLOCK-pinned RTV/DSV cache, seqlock `regions.rs`, `OnceLock` plans, macro-tile LUT detile/tile), `#1712` pre-decoded `[u64; 4]` records & lock-free `mirror_sampler_fast`, `#1432` chunk-stealing `WideBatch`, `#1400` `IN_AIR` fast path, `#1700` single-pass store classifier, `#1640` non-blocking quad-mask base-PSO fallback, and `#1684`/`#1719` sharded parallel PSO blob writers + 256-bucket `DiskIndex` (**world entry dropped from `52.4 s` → `42.4 s`**).
  - Ported GIMZZY `sendprep` (`LARP_SEND_AS_PREPARED`, splitting heavy submissions into up to 3 dependency-closed groups for up to **1.29 ms/frame** of CPU/GPU overlap and **+4–7 FPS 1% low**), `placeline` (`LARP_PLACE_MOVE`, promoting hot spilled read-only shadows back into VRAM up to 64 MiB/frame), and `cullfirst` (`LARP_CULL_FIRST`, preventing depth-pyramid/culling PSO skips).
- **Shader Translator & Correctness Fixes (`larp-shader`, `larp-gpu`, `larp-hle`):**
  - Ported GIMZZY `meshexact`/`meshcounts` (`LARP_MESH_EXACT`, exact `setMeshOutputCounts`), `interphigh` (`LARP_INTERP_HIGH_HALF`, fixing `v_interp_p2_f16` high half/clamp/omod), and `f16native` (`LARP_F16_NATIVE`), plus upstream `#1092`, `#1140`, `#1769`/`#1874`, `#1860`, `#1837` (signed overflow SCC), and `#1465` (barrier widening guard).
  - Ported `#1418` purple-outline NaN/visibility guards (`7c649c422f6208e4`, `b96880482a17f632`, `c4183d3cbee28e8e`) and 9 upstream stability/correctness fixes (`#1436` thick 3D mip layout, `#1127` APU checked bounds, `#1864` null staged SRVs, `#1755` `stage::changed`, `#1735` slot recycle race, `#1820` typed buffer validation, `#1818` neutral gray waiting texture fallback, `#1774` readback seqlock race, `#1679` zero-alloc replacement hash lookup).
- **Themed In-Game Overlays & Launcher UX (`vodka-launcher.exe` `0.3.0`):**
  - Synchronized all 3 in-game overlays (`F9` performance HUD, `F10` menu, Compiling Pipelines banner) to the launcher's active palette via `LARP_OVERLAY_THEME` (default Ember dark + orange).
  - Moved Palette Studio into **Settings → Game & Paths**, added an interactive **Settings → Keybinds** tab backed by `bindings.ini` (`bindings.rs`), and added a Lazy Pipelines visual-stutter warning.
- **Fat LTO + Profile-Guided Optimization (`vodka.exe`, `x86-64-v3`):**
  - Built with `lto = "fat"`, `codegen-units = 1`, and a merged `9.71 MB` LLVM PGO profile (`31,246` functions, `539B` counter hits) trained across both Prologue and dense 7000+ draw City — delivering an extra **+4.10 FPS median / +4.50 FPS on `500–2000` draws / −0.50 ms CPU prep** on top of Round 3.5 thin-LTO, with `_Mtx_init_in_situ` verified for full VC++ Redistributable compatibility.

### Benchmark Summary (`v0.3.0` — RTX 3070 8 GB + Ryzen 5 7600, 1080p Series S, DLSS Quality, Hardware RT ON, Native / No FG)

- **Apples-to-Apples Same-Path `v0.2.2` → `v0.3.0` (`LARP_CARD_TIMES=1`, `-Fast`):**
  - Overall Median: `38.70` → **`50.00 fps` (`20.00 ms`, +29.2% / +11.30 FPS)**
  - Overall Mean: `39.67` → **`47.14 fps` (+7.47 FPS)** · 1% Low: `25.40` → **`33.40 fps` (+31.5% / +8.00 FPS)**
  - CPU Prep Median: `6.20 ms` → **`3.00 ms` (>2× faster)** · `500–2000` draws: `49.50` → **`55.70 fps`** · `3000–4500` draws: `30.20` → **`37.60 fps`**
- **Full 120 s Prologue (`-NoCardTimes`):** `49.70 fps` median, **`47.11 fps` mean**, `55.20 fps` (`500–2000`), `38.60 fps` (`3000–4500`), `36.90 fps` (`4500–7000`), **`42.4 s` world entry (−10.0 s vs v0.2.2)**, **`6415 MB` peak VRAM (−1,013 MB vs v0.2.2)**.
- **Full 120 s City (`-NoCardTimes`, 7000+ draws):** **`33.00 fps` median**, **`32.96 fps` mean**, `37.70 fps` (`3000–4500`), `33.10 fps` (`4500–7000`), `32.00 fps` (`7000+`), **`48.4 s` world entry**, **`5867 MB` peak VRAM**.

## 0.2.2 — NVIDIA Shadow, Water & Reflection Fixes + GPU/CPU Perf Pack

Ported battle-tested shadow, graphics, ray-tracing, and CPU/GPU performance fixes from Community Enhanced larp (`gamingwithhomie/larp`, GPL-3.0-or-later):

- **Tiled Sun, Hair & Local-Light Shadow Fixes (`#432`, `#1249`, `1903165`, `b7a19c6`, `eae4837`, `11db1ac`, `4e4e005`):**
  - Fixed 16×16 blocky/staircase local-light shadows (`CS_ShadowRenderTiledMiscCB`) and dark square sun/hair shadows on 32-lane NVIDIA GPUs (`9` `CS_ShadowRenderTiled*` programs now translate in exact wave-exchanged form with `LOOPS_OPEN` + Darner's `CS_TransmissionVolumetrics_Tiled` stall guard).
  - Fixed `R32_UINT` shadow classifier UAV typing, cascade tile-list scalar `UINT` SRV reads (`191ecaed66eea3b1.compute.hlsl`), and heap-picked buffer atomics on typed `R32_UINT`/`R32_SINT` views.
- **Water Mosaic, Car/Window Reflections & Shader Correctness (`#1090`, `#1293`, `#1347`, `#1691`):**
  - Added hand-written `1aa247ed3653b616.compute.hlsl` (`CS_TransmissionVolumetrics_GenerateTiles`) fixing the dark water tile mosaic near lights on NVIDIA (110 replacement shaders total).
  - Fixed approximate wave32 reflection/probe/shadow passes (`CS_GenerateShadowMasks*`, `CS_DeferredFallback_*`, `CS_Gather_Reference`, `CS_ResolveVBuffer_Voxels`, `CS_IrradianceCache_Shade*`, `CS_TV_Tiled*`) for cleaner vehicle paint and glass reflections.
  - Emitted `textureLoad.i32` for integer `image_load` views and widened/non-uniformed scalar descriptors joined across per-lane skips.
- **Ray-Tracing Stability & Performance (`7e0a7f0`, `d6fd4bf`, `#1690`):**
  - Added `RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES` to translated `RayQuery` calls for faster hardware triangle traversal.
  - Stripped `ALLOW_COMPACTION` on in-place BLAS updates to prevent NVIDIA `Xid 109` / 10 s `CardWait` hangs.
  - Guarded heap-indexed RT light records with `SHIFT_STRUCTURE` (`shows_structure`) to prevent RDNA 2 world-entry crashes.
- **GPU/CPU Hot-Path Optimizations (`#1587`, `#1576`, `#1683`, `#1223`, `#1642`):**
  - Zero-allocation write-watch clean-guard scan, binary-searched ahead runs, and single-block VEH fast path (`watch.rs`).
  - Stamped prefix cursor in `slotfree.rs` eliminating $O(N^2)$ deferred-free rescans.
  - In-place resting-block settlement in `pager.rs`, lock-free `peek_host_pipeline()` for read-only draw probes, and symmetric dual-CCD L3 domain pinning in `placement.rs`.

## 0.2.1 — Zero-Stutter Async PSO Compilation, Auto `nvprofile` & Series S TAAU Fallback

- **Async Geometry / Shadow / Depth-Only / Quad-Mask PSO Compilation** *(ported from OceanDrive by SpaYco)*: Non-lasting depth-tested world geometry, depth-only/shadow, and quad-mask geometry pipelines now compile asynchronously on background workers instead of stalling the render thread, eliminating almost all mid-gameplay shader-compilation stutters while keeping compute, bake, fullscreen lighting, post-processing, and UI passes synchronous. Set `LARP_WAIT_PIPELINES=1` to force synchronous compilation for deterministic benchmarks.
- **Slow PSO Stall Telemetry:** Any remaining synchronous `wait_for` pipeline stall `>= 50 ms` now logs its duration, kind (`compute`, `bake`, `graphics_depth`, `graphics_no_depth`), render-target count, and whether it compiled inline.
- **Automatic NVIDIA Shader-Heap Profile (`nvprofile`) on Play:** On NVIDIA GPUs, `vodka-launcher.exe` now silently ensures the driver shader-heap profile is registered for `vodka.exe` before launching (prompting UAC once only if administrator permission is needed, and continuing cleanly if declined).
- **Series S Native TAAU Fallback:** Hooks `frame_upscaler_pick_mode` even when DLSS/FSR is off or unavailable so Series S cleanly falls back from `FFX_FSR4` to the title's native TAAU instead of stalling or failing on unsupported Xbox FSR4 shaders.

## 0.2.0 — Auto-Updater & `vodka.exe` Rename

- **GitHub Releases Auto-Updater:** `vodka-launcher.exe` now checks `skuza-oss/vodka` GitHub Releases automatically on startup (plus a manual **Check updates** button in the sidebar footer). When a newer release is available, clicking **Update & Restart** downloads `vodka-win64.zip`, verifies its SHA-256 digest against `SHA256SUMS.txt`, updates `vodka.exe`, `shader-replace/`, `scripts/`, and self-replaces `vodka-launcher.exe` atomically while preserving saves (`data/`), `settings.ini`, shader caches, and installed runtimes.
- **Renamed Core Executable to `vodka.exe`:** Renamed the core runner binary from `larp.exe` to `vodka.exe` across Cargo packaging, release builds, and the launcher UI. Existing `launcher-config.json` files pointing to `larp.exe` automatically migrate to `vodka.exe` on load.

## 0.1.1 — Heat Haze Toggle, App Icon & MSVC Compatibility Fix

- **Heat Haze Toggle (`heat_haze` / `LARP_HEAT_HAZE=0`):** Added an experimental **Heat Haze** toggle in **VODKA → Settings → Graphics → Post-Processing & Screen Effects**, `settings.ini`, and the in-game `F10` menu. Patches the 4 `PS_EarlyComposite_HeatHaze_*` pixel shaders and 2 `CS_*ApplyDiffusionInScattering_HeatHaze` compute shaders to take their built-in zero-heat-haze paths — skipping heat shimmer distortion, motion-vector perturbation, and 6–8 spherical noise texture samples per pixel while keeping sky and atmospheric in-scattering intact.
- **Fixed `0xc0000005` in `MSVCP140.dll!_Mtx_lock` on older VC++ Redistributables:** Compiled `D3D12MemAlloc.cpp` with `_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR` so `larp.exe` initializes `std::mutex` safely on every Visual C++ 2015–2022 Redistributable version (`< 14.40` and `>= 14.40`).
- **VODKA `V` App Icon:** Replaced the launcher executable icon with a multi-resolution (`16×16`–`256×256`) Ember dark + orange `V` icon.

## 0.1.0 — VODKA (by skuza)

First standalone Windows x64 release of **VODKA**. It includes an x86-64-v3 core binary (`larp.exe`), the custom-titlebar **VODKA** Tauri v2 desktop launcher (`vodka-launcher.exe`) with the default dark + ember-orange theme, 109 compiled replacement shaders, a SHA-256 manifest, and a verified runtime downloader (`scripts/get-runtimes.ps1`).

| Sprint | Changes |
| --- | --- |
| 1 | Removed recurring draw, barrier, and range allocations, reduced lock and COM traffic, and added 1080p output and DLSS controls. |
| 2 | Coalesced copy-queue drains, reduced descriptor allocation overhead, cached root signatures, and added integer-range DXIL optimizations. |
| 3 | Hoisted redundant descriptor operations, vectorized raw buffer loads, simplified sampler and lane operations, and added depth-of-field and foliage replacements. |
| 4 | Bypassed a redundant geometry-shader path, deferred state replay, and improved depth-twin and barrier handling. Added fast-math and native DXIL operations where applicable. |
| 5 | Coalesced command lists and batched ray-tracing BVH barriers. Widened more raw loads and added native SM 6.6 replacements for classification, terrain, and deferred lighting. |
| 6 | Coalesced maintenance lists, reused ray-tracing work, and made NIS sharpening zero-copy. Added native floating-point class tests, fold optimizations, and post-processing and foliage replacements. |
| 7 | Extended copy-back coalescing and read-only depth-twin synchronization. Removed redundant bitcasts, widened more loads, and added native SM 6.6 replacements for mesh and global illumination shaders. |
| 8 | Coalesced trailing copy-back and comparison work, tightened depth-twin subresource synchronization, and trimmed a 128 MiB spare DEFAULT heap. Added guarded select elimination and further Wave32 replacements for material masks, pedestrian meshes, cloud, and hair shaders. |
| Release Polish | Fixed `DepthFunc = EQUAL` Z-fighting black spots on character skin/clothing below the neck by keeping RDNA2 unfused `v_mad_*` / `v_mac_*` as separate `fmul + fadd` (disabling `FMad` contraction and LLVM `fast` `UnsafeAlgebra` flags in `larp-shader`, and using exact `precise` unfused `SV_Position` math in `ped_mesh_common.hlsli`). Restored `precise` qualifiers on the 83 stock RT/compute replacement shaders. Added `larp prepare-shaders` for offline disk cache prewarming with live progress output. Built the player-first minimal monochrome Tauri v2 launcher with instant auto-save, clean underline settings tabs, contextual option dimming, quick graphics controls on Play, built-in **Universal MFG-Unlocker v1.7.3** (`dashdogy/MFG-Unlocker`) for native RTX 20/30/40 Streamline DLSS Frame Generation + Reflex, live palette studio, and verified runtime manager. Fixed `LARP_CAPTURE` (`note_gpu_work`) so full-res 1080p PNG captures work reliably. |
| Community Fixes | Ported 16 verified stability, accuracy, VRAM, and performance fixes from [gamingwithhomie/larp](https://github.com/gamingwithhomie/larp): save-slot recovery & identity checks (`d522834`, `4a13f4b`), unfilled indirect draw/mesh record guards (`037e2b7`), rebound descriptor stride-table lifetime retention (`a3eef66`), GPU-owned buffer copy synchronization (`c2821e4`), disjoint GPU write-range readback preservation (`eb7ea1f`), byte-exact BC7 dictionary index decoding (`7aecddd`), `Wait32BitValueX` guest mask enforcement (`7f6b7a3`), Chapter 1 boat/binoculars view-finish hang fix (`cf2ef8f`), per-submission buffer upload deduplication (`a7b8618`), auto-lowered stream budget on `<10 GiB` GPUs (`a086408`), earlier unused mip & idle upload arena reclamation (`e159429`), 64 MiB shadow snapshot pool cap with lock-free drops (`ed3d31d`), `RwLock` on RT structure map + cached `empty_gpu`/`counts_gpu` addresses (`da4376e`), hoisted 3×4 transform loads in the RT `TRIANGLES` compute shader (`8a84753`), and idle `query::drawn` fast-path + diagnostics-gated `halves` atomics (`de3ab30`). |

| Post-Processing | Ported experimental post-processing screen-effect toggles from Darner `v2026.12.04.01` / VIda / ZiZc3 VI-Patch & `gamingwithhomie/larp` PR #591: **Depth of Field** (`depth_of_field`), **Vignette** (`vignette`), **Aim & Speed Vignette** (`aim_vignette`, build 1.0.2.1), and **Dark Screen Edges** (`dark_edges`), with per-program shader cache keying (so only the ~10–13 modified shaders re-translate when toggled off), composite shader-replacement bypass when stripped, in-game `F10` menu entries, and dedicated **Post-Processing & Screen Effects** toggles in **VODKA → Settings → Graphics**. |

D3D12 submissions fell from **152.5 to 78 command lists per frame**. Level 1–5 DXIL compiler optimizations removed **more than 28,000 static DXIL instructions** from the benchmark shader corpus.

### Benchmark Summary (Prologue Cutscene — RTX 3070 8 GB, 1080p, Series S, DLSS Quality, Hardware RT ON, Native / No FG, 8 workers, Warm Cache)

- **Original `cnf` v2 (`ce75e9b`):** `40.20 fps` median (`25.60 ms`), `36.34 fps` mean, `60.5 s` load, `7511 MB` peak VRAM.
- **VODKA Final (`x86-64-v3`):** **`49.70 fps` median (`20.10 ms`, +23.6%)**, **`45.59 fps` mean (+25.5%)**, **`52.4 s` load (-13.4%)**, **`7428 MB` peak VRAM (-83 MB)**.
  - `500–2000` draws: `43.80` → **`52.50 fps`** (+19.9%)
  - `2000–3000` draws: `32.70` → **`47.90 fps`** (+46.5%)
  - `3000–4500` draws: `27.60` → **`35.90 fps`** (+30.1%)
  - `4500–7000` draws: `31.50` → **`35.90 fps`** (+14.0%)

The project is GPL-3.0-or-later and credits VIctory, XCL, Darner, larp (CNF build), and community contributors in the [README](README.md). The source and release archives contain no game files, game code, game assets, or proprietary SDK binaries. See [LICENSE](LICENSE) for the distribution terms.
