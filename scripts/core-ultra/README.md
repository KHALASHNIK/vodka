# VODKA on Intel Core Ultra laptops: tuning pack

For laptops with an **Intel Core Ultra X9 388H** (and other Panther Lake / Arrow Lake H chips) running the official **VODKA 0.5.5 or 0.6.x** files you already have (no rebuild, nothing installed), or the Core Ultra build.

## Why

Official VODKA pins the whole game to the processor's fastest cores. A Core Ultra X9 388H has:

| Cores | Count | Shares the 18 MB L3? | Good for game threads? |
| --- | ---: | --- | --- |
| Cougar Cove P-cores (5.1 GHz) | 4 | yes | yes |
| Darkmont E-cores (4.0 GHz) | 8 | yes | yes |
| Darkmont LP E-cores (3.7 GHz, low-power island) | 4 | **no** | no |

So official VODKA runs every game thread on 4 cores while 8 capable E-cores sit idle. This pack starts VODKA on the **12 P- and E-cores** and keeps it off the LP E-cores.

## Use

1. Extract this zip anywhere: into your VODKA folder, or its own folder (on the Desktop is fine). Your own `vodka.exe` and `vodka-launcher.exe` stay as they are.
2. Close VODKA if it is open, then double-click **`VODKA-CoreUltra.exe`**. If it isn't in your VODKA folder, it finds VODKA (beside it, in Downloads, Desktop, Documents or a Games folder) and asks you to confirm, or asks you to pick `vodka-launcher.exe`; it remembers the answer in `VODKA-CoreUltra.ini`. Use it instead of `vodka-launcher.exe` from now on: pin it to Start or make a desktop shortcut to it.
3. The first time, it offers the **laptop profile** (below). Yes applies it, backs up your settings, sets Windows to Best performance and starts VODKA. No just starts VODKA.
4. Press **Play** in the launcher as usual.

Windows SmartScreen may say it "protected your PC" the first time, because the program is new and unsigned: **More info → Run anyway**. Its full source is in `source-VODKA-CoreUltra\` (build it yourself with `build.sh` and LLVM if you prefer).

`VODKA-CoreUltra.exe` options (from a shortcut's Target, or a terminal):

| Option | What it does |
| --- | --- |
| `--info` | Shows the cores it found and what it will do; starts nothing. |
| `--setup` | Offers the laptop profile again (after a driver update, a new screen, more RAM). |
| `--no-profile` | Never offers the profile; just starts VODKA tuned. |
| `--find` | Chooses the VODKA folder again (you moved VODKA, or have two copies). |
| `--gpu-timeout` | Offers the longer GPU timeout now (see below). |
| `--undo-gpu-timeout` | Puts Windows' GPU timeout back to its defaults (2 s / 5 s). |
| `--restore` | Back to stability level 0: the full-quality profile. |
| `--xess` / `--fsr` | The laptop profile with XeSS, or back to FSR (the default). |
| `--fg-off` / `--fg-on` | Frame generation off (a steady 30 fps) or back on. |
| `--pagefile` / `--undo-pagefile` | Offers the 16–32 GB page file now, or lets Windows manage it again. |

What it does every time: reads your processor's layout, starts `vodka-launcher.exe` restricted to the P- and E-cores *before its first instruction* (the launcher and the game inherit that), and sets `LARP_CORES=free` and `LARP_THIN_THREADS` for that launch. It warns you if the laptop is on battery. On a processor that doesn't need it (8+ P-core threads), it starts VODKA unchanged.

Always start VODKA through `VODKA-CoreUltra.exe`: VODKA keys its warm-start pipeline list on the `LARP_` settings a launch had, so switching between it and the plain launcher makes the next load build more pipelines.

## Memory on a 32 GB laptop

The Arc B390 has no memory of its own: the game, the GPU's textures and the Intel driver's compiled shaders all share the laptop's RAM. On a first load VODKA makes every pipeline the game has used before (about 95,000), 8 at a time, and keeps about 12,700 in memory. On 2026-12-12 that filled Windows' 39 GB (32 GB RAM plus a 6 GB page file) and the game crashed with memory at 99 %. On a hybrid laptop chip, `VODKA-CoreUltra.exe` therefore sets two of VODKA's own switches. `LARP_PRELOAD_NO_DEPTH=drawn` keeps only the pipelines the game has drawn. `LARP_PIPELINE_WORKERS=4` makes 4 at a time. A value you set yourself wins.

Before every start, it measures memory and writes a report to `%APPDATA%\app.skuza.vodka\logs\coreultra.log`, beside VODKA's own logs. The report covers RAM in use, how much Windows can promise, the page file setting, free disk space, the GPU timeout and the programs using the most memory. When other programs already hold over 9 GB, it names them and offers to check again once some are closed.

After any crash, it also offers a 16–32 GB page file when Windows can promise less than RAM + 16 GB. It checks that the system drive has 24 GB free first, and if not, it says so. The page file needs administrator approval and then a restart.

The Intel driver keeps its compiled shaders per program location, so leave the `vodka` folder where it is: moving it makes the next load compile everything again.

## If the game crashes after the loading screen (GPU Driver Reset, 0x887A0005 / 0x887A0006)

`VODKA-CoreUltra.exe` reads VODKA's `crashes.log` each time it starts. After a run that ended in a GPU reset it offers one step at a time, in this order:

1. **Keep this build.** The launcher's "Update & Restart" banner replaces the Core Ultra build (`core-ultra-0.7.0`, with the Intel fixes) with the plain release. Update the **Intel graphics driver** instead (Intel Graphics Software, or intel.com → Intel Arc Graphics – Windows; 32.0.101.9175 or newer).
2. **The GPU timeout.** Windows resets any GPU whose work runs longer than 2 seconds (TDR). The B390 shares the laptop's memory and power with the processor, and the first frames in the world (ray-tracing structures for the whole city, new mesh pipelines) can take it longer, though nothing is broken. Yes raises the limit to 10 s (`TdrDelay`) and 20 s (`TdrDdiDelay`) under `HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers`; Windows asks for administrator approval, then restart Windows. A real fault is still caught, just later. Undo: `VODKA-CoreUltra.exe --undo-gpu-timeout`.
3. **Stability level 1**: the game's compute work runs on the graphics queue (`LARP_ONE_QUEUE=1`) instead of a second queue. No change to the picture; a little less speed in busy scenes.
4. **Stability level 2**: level 1, plus Balanced upscaling and textures one level down.

The run after each GPU reset also records where the GPU stopped (`LARP_D3D12_DRED=hw`, hardware breadcrumbs) in `crashes.log`, so the shader or command at fault can be found. `--restore` goes back to level 0 when a VODKA or driver update has fixed things.

### Without the .exe

`Start-VODKA-CoreUltra.cmd` does the same through PowerShell; put it in your VODKA folder (or pass `-LauncherPath`). If Windows marks the files as downloaded: right-click → Properties → **Unblock**. Options (after the `.cmd`, or running the `.ps1`):

| Switch | What it does |
| --- | --- |
| `-DryRun` | Shows the cores it found and what it would do; changes nothing. |
| `-BestPerformance` | Sets Windows' power mode to Best performance (the CPU and Arc GPU share one power budget). |
| `-ApplyLaptopProfile` | Settings that keep the look and run steadily, worked out from your GPU, memory and screen (see below). `settings.ini` and `launcher-config.json` are backed up first and only the listed values change. (`-ApplyIntelArcSettings` does the same.) |
| `-Placement PCoresOnly` | Starts VODKA unchanged (its own placement). |
| `-NoStart`, `-LogPath <file>` | Apply without starting; write a log (what the .exe uses). |

## What to expect

- **First launch the tuned way is slower once.** VODKA's warm pipeline manifest is keyed by its `LARP_*` environment variables, so the first start with `LARP_CORES=free` rebuilds it: no shader recompile, just a slower first load. After that, starts are fast again, **as long as you keep launching through `VODKA-CoreUltra.exe` (or the script)**. Launching the launcher directly in between flips it back.
- The log (Console tab) shows `thread placement: LARP_CORES=free; nothing is bound` and the game runs only on the 12 processors the script names (Task Manager → Details → right-click `vodka.exe` → Set affinity shows them ticked).
- **Plugged in + Best performance** matters as much as anything here: on battery or in Balanced the 388H and its Arc B390 share far less power.

## The laptop profile (Arc B390, integrated)

Look first, then a steady frame rate. What `-ApplyLaptopProfile` sets, and why:

| Setting | Value | Why |
| --- | --- | --- |
| Console profile | Series S | The console whose GPU budget the B390 matches; Series X asks for far more GPU. |
| Ray tracing, draw distance, crowds, traffic | Hardware RT, 100 % | The game's lighting and world are built on these; they stay at the console's level. |
| Resolution | 1920×1200 on a 16:10 screen, else 1080p | Fills a 16:10 panel with no bars or stretching. |
| Upscaler | FSR Quality (`--xess`: XeSS Quality) | Renders at 2/3 of the output. Not XeSS by default: on this laptop every VODKA 0.6.3 run with XeSS or XeSS frame generation ended in a GPU reset seconds after XeSS started. VODKA's XeSS is built on non-Intel GPUs (the DP4a path), and the Arc runs Intel's XMX path. `--fsr` switches back. |
| Texture sharpness | −0.585 (matched to Quality upscaling) | Textures keep the output's detail instead of the internal 2/3 resolution's. |
| Frame rate | 30 fps base + FSR frame generation 2× = 60 | Evenly paced on 60/120/240 Hz screens, and leaves the shared CPU/GPU power budget headroom so clocks don't throttle. |
| Reflex | Off | NVIDIA only. |
| Texture detail | Full with 32 GB of memory, else 1 level down | The GPU's memory is your RAM. |
| Streaming budget | 8 GB with 32 GB of memory (the game's own budgets), else a sixth of RAM | VODKA mistakes the Arc's 128 MB "dedicated" figure for its memory (the launcher shows "0 GB VRAM") and would shrink texture streaming to ~42 MB; an explicit budget avoids that. (Patched builds fix it in the code.) |
| Async compute | Off | VODKA turns it on for NVIDIA (+14 % 1 % lows there). It runs part of the frame on a second GPU queue with cross-queue waits: the riskiest path on a new Intel driver, and an iGPU has little idle time for it to fill. |
| MFG-Unlocker | Off | An NVIDIA Streamline tool; nothing for Arc. |
| HDR | Off | This laptop's panel peaks around 170 nits, which is SDR brightness: HDR10 there looks dimmer and flatter than SDR. Turn it back on with an HDR400+ external monitor. |

If it's not smooth enough in the city, set **Upscaler mode → Balanced** first. If frame generation's artefacts bother you more than 30 vs 60 fps, set **Frame generation → Off** and **Frame-rate cap → 40** on a 120 Hz screen.

With an **NVIDIA GPU** in the laptop, the profile only matches the resolution to a 16:10 screen (up to 2560×1600), sets texture sharpness and keeps hardware RT; press the launcher's **Apply Best RTX Setup** for DLSS, and make sure PC Setup's "GPU used by vodka.exe" is set to High performance.

## Self-healing (VODKA-CoreUltra.exe 2.14)

Every start puts back what an earlier fix set and something has since undone, then logs each repair in
`%APPDATA%\app.skuza.vodka\logs\self-heal.log`:

| What | Kept at | Why |
|---|---|---|
| `vodka.exe` | the tuned build, pinned in `pinned\` beside the helper | the launcher's Update button installs an upstream build without the Intel fixes; the helper offers the tuned one back (the other is kept as `vodka.exe.upstream`) |
| `launcher-config.json` `rt` | `off` (`[Tuning] RayTracing=1` keeps `hardware`) | hardware ray tracing hung the Arc B390 at the world's start |
| `lazyPipelines` | `true` (`[Tuning] LazyPipelines=0` to stop) | without it a shader rebuild held the loading screen for an hour |
| `asyncCompute`, `gpuCrashDiagnostics` | `false` | no gain on the Arc B390; crash data costs frames (`[State] Diagnose=2` asks for it for one start) |
| `settings.ini` `gamma` | at least 17 (`[Tuning] GammaFloor`) | with ray tracing off the present's grade (`LARP_GRADE`) lifts dark rooms; a higher floor washes out the sky; brighter in F10 stays |
| `frame_generation`, `upscaler` | off, the profile's upscaler | frame generation ended runs in a GPU reset |
| `draw_scale`, `crowd_density`, `traffic_density` | 80%, 75%, 75% (`[Tuning] DrawScale`, `CrowdDensity`, `TrafficDensity`; `game` leaves one alone) | the Arc B390 runs at 100% in the city |
| `[Tuning] Env` | used for one start, then moved to `[State] LastEnv` (`[Tuning] KeepEnv=1` keeps it) | the D3D12 debug layer left on made a pipeline build six times slower |
| `LARP_BARRIER_MERGE` | `0` on this laptop, unless set (`[Tuning] Env=LARP_BARRIER_MERGE=1` for one A/B run) | VODKA 0.7.0's barrier merge could drop a barrier that flushes everything (fixed upstream in 0.7.1, #1320) |

`[Tuning] SelfHeal=0` turns it all off. `VODKA-CoreUltra.exe --info` shows how many repairs the last start made.
`build.sh` runs `selfheal_test.c` (the launcher-config edits) before it builds the program.

## Undo

Nothing to undo for the cores: they only affect the launch it starts. The GPU timeout: `VODKA-CoreUltra.exe --undo-gpu-timeout`. `-BestPerformance` changes the Windows power mode (change it back in Settings → System → Power & battery). `-ApplyLaptopProfile` leaves `settings.ini.bak-<date>` and `launcher-config.json.bak-<date>` beside the originals: copy them back to undo.

## Patched builds

VODKA built from the patched source (`0.6.3 + Intel Core Ultra patches`) places its own threads: the game on the P- and E-cores, and 0.6's background work (decompression, in-world pipeline compiles) on the 4 LP E-cores that sit idle otherwise (**Settings → Advanced → CPU Core Placement: Auto**). `VODKA-CoreUltra.exe` recognises such a `vodka.exe` and starts it as it is, keeping the crash checks and stability levels. The launcher's **Apply Laptop Profile** button sets the same profile as `--setup`.
