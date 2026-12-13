/**
 * The laptop profile: settings that keep the game's look (Series S detail, ray tracing, full draw
 * distance and crowds, full textures where memory allows) and make it run steadily on a laptop,
 * worked out from what the launcher reads of the PC. Pure: no DOM, no Tauri, so it is tested alone.
 *
 * For an Intel Arc integrated GPU (Arc B390 on a Core Ultra X9 388H):
 * - Series S: the console profile whose GPU budget the B390 matches.
 * - Output matched to the panel's shape: 1920x1200 on a 16:10 panel, 1080p on 16:9, so the
 *   picture fills the screen without letterbox bars or stretching.
 * - FSR Quality (renders at 2/3 of the output) with texture sharpness matched. Not XeSS: on a Core
 *   Ultra X9 388H's Arc B390, every VODKA 0.6.3 run with XeSS (upscaling or frame generation) ended
 *   in a GPU reset seconds after XeSS started (VODKA's XeSS is built off Intel cards, the Arc runs
 *   Intel's XMX path)
 *   to it (LOD bias log2(2/3) = -0.585, Intel's guidance), so textures keep the output's detail.
 * - A 30 fps base with FSR frame generation 2x: a locked 60 that divides 60, 120 and 240 Hz
 *   evenly, and leaves the shared CPU/GPU power budget headroom against throttling.
 * - Full textures with 32 GB of memory, else one level down (the GPU's memory is the PC's).
 */

/** What the profile reads (from `Hardware`). */
export interface ProfileInput {
  integratedGpu: boolean
  intel: boolean
  nvidia: boolean
  ramBytes: number | null
  display: { width: number; height: number; refresh: number } | null
}

export type ProfileKind = 'intel-arc-integrated' | 'nvidia' | 'other'

export interface LaptopProfile {
  kind: ProfileKind
  /** Title settings (settings.ini keys and values). */
  title: Record<string, string>
  /** Launcher options. `resolution: 'default'` keeps the console profile's own size. */
  launch: {
    console?: string
    resolution?: string
    mipBiasMode?: string
    cpuPlacement?: string
    rt?: string
    asyncCompute?: boolean
    useMfgUnlocker?: boolean
  }
  /** One line per choice, for the UI. */
  notes: string[]
}

/** Installed memory from which an integrated GPU keeps full textures (mirrors pcsetup.rs). */
export const FULL_TEXTURES_RAM_GB = 28

/** 16:10 output sizes VODKA offers, largest first. */
const SIXTEEN_TEN: Array<[number, number]> = [
  [2560, 1600],
  [1920, 1200],
  [1680, 1050],
  [1280, 800],
]

/**
 * The output size for a panel: the largest 16:10 size VODKA offers that fits a 16:10 panel, up
 * to `most` pixels tall; `default` (the console profile's 16:9 size) for every other shape.
 */
export function resolutionFor(display: ProfileInput['display'], most: number): string {
  if (!display || display.width <= 0 || display.height <= 0) return 'default'
  const aspect = display.width / display.height
  if (Math.abs(aspect - 1.6) > 0.02) return 'default'
  const fit = SIXTEEN_TEN.find(([w, h]) => h <= most && w <= display.width && h <= display.height)
  return fit ? `${fit[0]}x${fit[1]}` : 'default'
}

export function laptopProfile(input: ProfileInput): LaptopProfile {
  const ramGb = (input.ramBytes ?? 0) / 2 ** 30
  const notes: string[] = []
  const launch: LaptopProfile['launch'] = { cpuPlacement: 'auto', mipBiasMode: 'auto-soft' }

  if (input.intel && input.integratedGpu) {
    const resolution = resolutionFor(input.display, 1200)
    const textures = ramGb >= FULL_TEXTURES_RAM_GB ? 'full' : '1 level down'
    launch.console = 'series-s'
    launch.resolution = resolution
    // Hardware ray tracing hangs the Arc B390 at the world's first frames in VODKA 0.7.0 (DRED: a compute
    // dispatch that never ends, no page fault), with or without LARP_DROP_UNBUILT_RT.
    launch.rt = 'off'
    // Async compute's second queue and its cross-queue waits are tuned on
    // NVIDIA; on an iGPU they buy little and are the riskiest path of a new
    // driver. The MFG-Unlocker is an NVIDIA Streamline tool.
    launch.asyncCompute = false
    launch.useMfgUnlocker = false
    notes.push('Series S detail, full draw distance and crowds; ray tracing off (it hangs this GPU, so rooms are darker)')
    notes.push(resolution === 'default' ? 'Output 1080p' : `Output ${resolution.replace('x', '×')} to fill the 16:10 screen`)
    notes.push('FSR Quality (two thirds of the output size) with light RCAS sharpening and matched texture sharpness; Ultra Performance renders a third of it and looks blurry')
    notes.push('A steady 30 fps; frame generation off (FSR frame generation crashed on a 32 GB Core Ultra X9 laptop)')
    notes.push('Async compute and HDR off for the integrated GPU and its laptop panel')
    notes.push(
      textures === 'full'
        ? `Full textures (${Math.round(ramGb)} GB of memory)`
        : `Textures one level down (${Math.round(ramGb)} GB is shared by the GPU, the game and Windows)`,
    )
    return {
      kind: 'intel-arc-integrated',
      title: {
        upscaler: 'fsr',
        upscaler_mode: 'quality',
        upscaler_sharpening: '0.3',
        frame_generator: 'fsr',
        frame_generation: 'off',
        frame_rate: '30',
        reflex: 'off',
        texture_detail: textures,
        // The console's own world: what the look is made of.
        draw_scale: '100%',
        crowd_density: '100%',
        traffic_density: '100%',
        // A laptop panel at SDR brightness (this one: about 170 nits) shows
        // HDR10 dimmer and flatter than SDR.
        hdr: 'off',
        // Each smears the picture at 12 to 20 fps and costs GPU time.
        depth_of_field: 'off',
        motion_blur: 'off',
        heat_haze: 'off',
      },
      launch,
      notes,
    }
  }

  launch.resolution = resolutionFor(input.display, input.nvidia ? 1600 : 1200)
  if (launch.resolution !== 'default') notes.push(`Output ${launch.resolution.replace('x', '×')} to fill the 16:10 screen`)
  notes.push('Upscaler texture sharpness matched')
  return { kind: input.nvidia ? 'nvidia' : 'other', title: {}, launch, notes }
}
