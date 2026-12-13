use serde::Serialize;

/// The processor's kinds of core, read the way `vodka.exe`'s thread
/// placement reads them (one file, two builds).
#[allow(dead_code)]
#[path = "../../../crates/larp-core/src/cpu.rs"]
mod cpu;

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Hardware {
    pub gpu: Option<String>,
    pub vendor_id: Option<u32>,
    /// The card's own memory; for an integrated GPU ([`Self::integrated_gpu`])
    /// the PC's memory Windows shares with it.
    vram_bytes: Option<usize>,
    /// The GPU has no memory of its own (Intel Arc B390 on a Core Ultra X9,
    /// an AMD APU): it shares the PC's.
    integrated_gpu: bool,
    logical_cores: usize,
    /// The processor's name (CPUID brand string).
    cpu: Option<String>,
    /// The processor's kinds of core, where Windows describes them.
    cores: Option<CoreLayout>,
    /// `Some(true)` on a laptop running on its battery, `Some(false)` on a
    /// laptop plugged in; `None` on a PC without a battery.
    on_battery: Option<bool>,
    /// Installed memory; an integrated GPU's memory is a part of it.
    ram_bytes: Option<u64>,
    /// The primary display's current mode.
    display: Option<Display>,
    os: String,
}

/// A display mode: its size in pixels and its refresh rate.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Display {
    pub width: u32,
    pub height: u32,
    pub refresh: u32,
}

/// A processor's cores by kind (larp-core `cpu::Kinds`), counted.
#[derive(Clone, Copy, Debug, Default, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct CoreLayout {
    /// Cores of the fastest kind (P-cores; every core where all are alike).
    pub fastest: usize,
    /// Their processors (two a core with Hyper-Threading / SMT).
    pub fastest_threads: usize,
    /// Cores of another kind under the same L3 (E-cores).
    pub sharing: usize,
    /// Cores on a low-power island with no shared L3 (LP E-cores).
    pub island: usize,
    /// Processors the game's threads run on under `LARP_CORES=fast`.
    pub game_threads: usize,
}

impl CoreLayout {
    /// More than one kind of core.
    pub fn hybrid(&self) -> bool {
        self.sharing + self.island > 0
    }
}

/// An adapter that reports a small "dedicated" carve-out and more shared
/// memory than that: an integrated GPU. (Intel's report 128 MB dedicated;
/// a discrete card has gigabytes.)
pub fn is_integrated(dedicated: usize, shared: usize) -> bool {
    dedicated < (2usize << 30) && shared > dedicated
}

/// The processor's brand string, from CPUID leaves 0x80000002 to 4.
#[cfg(target_arch = "x86_64")]
pub fn cpu_name() -> Option<String> {
    use std::arch::x86_64::__cpuid;
    #[allow(unused_unsafe)]
    // SAFETY: CPUID exists on every x86-64 processor; the extended leaves
    // are read only where the processor says it has them.
    let (max, leaves) = unsafe {
        let max = __cpuid(0x8000_0000).eax;
        let leaves = [
            __cpuid(0x8000_0002),
            __cpuid(0x8000_0003),
            __cpuid(0x8000_0004),
        ];
        (max, leaves)
    };
    if max < 0x8000_0004 {
        return None;
    }
    let bytes: Vec<u8> = leaves
        .iter()
        .flat_map(|r| [r.eax, r.ebx, r.ecx, r.edx])
        .flat_map(u32::to_le_bytes)
        .collect();
    let name = String::from_utf8_lossy(&bytes).replace('\0', " ");
    let name = name.split_whitespace().collect::<Vec<_>>().join(" ");
    (!name.is_empty()).then_some(name)
}

#[cfg(not(target_arch = "x86_64"))]
pub fn cpu_name() -> Option<String> {
    None
}

#[cfg(windows)]
mod sys {
    /// `SYSTEM_POWER_STATUS`.
    #[repr(C)]
    #[derive(Default)]
    pub struct PowerStatus {
        pub ac_line_status: u8,
        pub battery_flag: u8,
        pub battery_life_percent: u8,
        pub system_status_flag: u8,
        pub battery_life_time: u32,
        pub battery_full_life_time: u32,
    }

    #[link(name = "kernel32")]
    unsafe extern "system" {
        pub fn GetLogicalProcessorInformationEx(
            relationship: u32,
            buffer: *mut u8,
            length: *mut u32,
        ) -> i32;
        pub fn GetSystemPowerStatus(status: *mut PowerStatus) -> i32;
    }

    /// `DEVMODEW` (220 bytes), the display fields named.
    #[repr(C)]
    pub struct DevMode {
        pub device_name: [u16; 32],
        pub spec_version: u16,
        pub driver_version: u16,
        pub size: u16,
        pub driver_extra: u16,
        pub fields: u32,
        /// The printer or display position union.
        pub position: [u8; 16],
        pub color: i16,
        pub duplex: i16,
        pub y_resolution: i16,
        pub tt_option: i16,
        pub collate: i16,
        pub form_name: [u16; 32],
        pub log_pixels: u16,
        pub bits_per_pel: u32,
        pub pels_width: u32,
        pub pels_height: u32,
        pub display_flags: u32,
        pub display_frequency: u32,
        pub icm_method: u32,
        pub icm_intent: u32,
        pub media_type: u32,
        pub dither_type: u32,
        pub reserved: [u32; 2],
        pub panning_width: u32,
        pub panning_height: u32,
    }

    const _: () = assert!(std::mem::size_of::<DevMode>() == 220);

    /// `EnumDisplaySettingsW`'s current mode.
    pub const ENUM_CURRENT_SETTINGS: u32 = u32::MAX;

    #[link(name = "user32")]
    unsafe extern "system" {
        pub fn EnumDisplaySettingsW(device: *const u16, mode: u32, devmode: *mut DevMode) -> i32;
    }
}

/// The primary display's current mode (`EnumDisplaySettingsW`).
#[cfg(windows)]
pub fn display() -> Option<Display> {
    // SAFETY: a zeroed DEVMODEW with its size set, filled by the system.
    let mut mode: sys::DevMode = unsafe { std::mem::zeroed() };
    mode.size = std::mem::size_of::<sys::DevMode>() as u16;
    let ok = unsafe {
        sys::EnumDisplaySettingsW(std::ptr::null(), sys::ENUM_CURRENT_SETTINGS, &mut mode)
    };
    (ok != 0 && mode.pels_width > 0 && mode.pels_height > 0).then_some(Display {
        width: mode.pels_width,
        height: mode.pels_height,
        // 0 and 1 mean the hardware's default rate.
        refresh: if mode.display_frequency > 1 {
            mode.display_frequency
        } else {
            60
        },
    })
}

#[cfg(not(windows))]
pub fn display() -> Option<Display> {
    None
}

/// Installed memory in bytes.
#[cfg(windows)]
pub fn ram_bytes() -> Option<u64> {
    use windows::Win32::System::SystemInformation::{GlobalMemoryStatusEx, MEMORYSTATUSEX};
    let mut memory = MEMORYSTATUSEX {
        dwLength: std::mem::size_of::<MEMORYSTATUSEX>() as u32,
        ..Default::default()
    };
    // SAFETY: fills our sized structure.
    unsafe { GlobalMemoryStatusEx(&mut memory) }
        .is_ok()
        .then_some(memory.ullTotalPhys)
}

#[cfg(not(windows))]
pub fn ram_bytes() -> Option<u64> {
    None
}

/// The bytes `GetLogicalProcessorInformationEx` fills for `relation`.
#[cfg(windows)]
fn described(relation: u32) -> Option<Vec<u8>> {
    let mut len = 0u32;
    // SAFETY: a size query (null buffer), then a fill of a buffer of that
    // size, in 8-byte words because the entries hold 8-byte masks.
    unsafe {
        sys::GetLogicalProcessorInformationEx(relation, std::ptr::null_mut(), &mut len);
        if len == 0 {
            return None;
        }
        let mut words = vec![0u64; (len as usize).div_ceil(8)];
        if sys::GetLogicalProcessorInformationEx(relation, words.as_mut_ptr().cast(), &mut len) == 0
        {
            return None;
        }
        Some(
            words
                .iter()
                .flat_map(|w| w.to_le_bytes())
                .take(len as usize)
                .collect(),
        )
    }
}

/// The processor's kinds of core, counted; `None` where Windows does not
/// describe them in one processor group.
#[cfg(windows)]
pub fn core_layout() -> Option<CoreLayout> {
    let cores = cpu::cores(&described(cpu::RELATION_CORE)?)?;
    let l3 = described(cpu::RELATION_CACHE)
        .map(|bytes| cpu::caches(&bytes, 3))
        .unwrap_or_default();
    Some(layout_of(&cores, &l3))
}

#[cfg(not(windows))]
pub fn core_layout() -> Option<CoreLayout> {
    None
}

#[cfg_attr(not(windows), allow(dead_code))]
fn layout_of(cores: &[cpu::Core], l3: &[cpu::Cache]) -> CoreLayout {
    let kinds = cpu::Kinds::of(cores, l3);
    let all = cores.iter().fold(0u64, |all, core| all | core.mask);
    let l3_over_fastest: Vec<cpu::Cache> = l3
        .iter()
        .copied()
        .filter(|c| c.mask & kinds.fastest != 0)
        .collect();
    let game = cpu::widened(kinds.fastest, cores, &l3_over_fastest, cpu::WIDEN_UNDER);
    CoreLayout {
        fastest: cpu::Kinds::count(cores, kinds.fastest),
        fastest_threads: kinds.fastest.count_ones() as usize,
        sharing: cpu::Kinds::count(cores, kinds.sharing),
        island: cpu::Kinds::count(cores, kinds.island),
        game_threads: if kinds.sharing | kinds.island == 0 {
            all
        } else {
            game
        }
        .count_ones() as usize,
    }
}

/// Whether a laptop runs on its battery (`None`: no battery, or unknown).
#[cfg(windows)]
pub fn on_battery() -> Option<bool> {
    let mut status = sys::PowerStatus::default();
    // SAFETY: fills our structure.
    if unsafe { sys::GetSystemPowerStatus(&mut status) } == 0 {
        return None;
    }
    // Battery flag 128: no system battery; 255: unknown.
    if status.battery_flag & 128 != 0 || status.battery_flag == 255 {
        return None;
    }
    match status.ac_line_status {
        0 => Some(true),
        1 => Some(false),
        _ => None,
    }
}

#[cfg(not(windows))]
pub fn on_battery() -> Option<bool> {
    None
}

#[cfg(windows)]
pub fn detect() -> Hardware {
    use windows::{
        Wdk::System::SystemServices::RtlGetVersion,
        Win32::{
            Graphics::Dxgi::{
                CreateDXGIFactory1, DXGI_ADAPTER_FLAG_SOFTWARE,
                DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IDXGIAdapter1, IDXGIFactory1, IDXGIFactory6,
            },
            System::SystemInformation::OSVERSIONINFOW,
        },
        core::Interface,
    };

    let mut version = OSVERSIONINFOW {
        dwOSVersionInfoSize: std::mem::size_of::<OSVERSIONINFOW>() as u32,
        ..Default::default()
    };
    // DXGI fills the adapter descriptor and ntdll fills the sized version structure.
    let adapter = unsafe {
        CreateDXGIFactory1::<IDXGIFactory1>()
            .ok()
            .and_then(|factory| {
                let preferred = factory.cast::<IDXGIFactory6>().ok();
                (0..)
                    .map_while(|index| {
                        preferred
                            .as_ref()
                            .map_or_else(
                                || factory.EnumAdapters1(index),
                                |factory| {
                                    factory.EnumAdapterByGpuPreference::<IDXGIAdapter1>(
                                        index,
                                        DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                                    )
                                },
                            )
                            .ok()
                    })
                    .filter_map(|adapter| adapter.GetDesc1().ok())
                    .find(|desc| desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE.0 as u32 == 0
                        && (desc.DedicatedVideoMemory > 0 || matches!(desc.VendorId, 0x10de | 0x1002 | 0x8086)))
            })
    };
    let os = if unsafe { RtlGetVersion(&mut version) }.is_ok() {
        let name = if version.dwBuildNumber >= 22000 {
            "Windows 11"
        } else {
            "Windows"
        };
        format!(
            "{name} · {}.{}.{}",
            version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber
        )
    } else {
        "Windows".into()
    };
    let integrated_gpu = adapter
        .as_ref()
        .is_some_and(|desc| is_integrated(desc.DedicatedVideoMemory, desc.SharedSystemMemory));
    Hardware {
        gpu: adapter.as_ref().map(|desc| {
            String::from_utf16_lossy(&desc.Description)
                .trim_end_matches('\0')
                .to_owned()
        }),
        vendor_id: adapter.as_ref().map(|desc| desc.VendorId),
        vram_bytes: adapter.map(|desc| {
            if integrated_gpu {
                desc.SharedSystemMemory
            } else {
                desc.DedicatedVideoMemory
            }
        }),
        integrated_gpu,
        logical_cores: std::thread::available_parallelism().map_or(1, usize::from),
        cpu: cpu_name(),
        cores: core_layout(),
        on_battery: on_battery(),
        ram_bytes: ram_bytes(),
        display: display(),
        os,
    }
}

#[cfg(not(windows))]
pub fn detect() -> Hardware {
    Hardware {
        gpu: None,
        vendor_id: None,
        vram_bytes: None,
        integrated_gpu: false,
        logical_cores: std::thread::available_parallelism().map_or(1, usize::from),
        cpu: cpu_name(),
        cores: core_layout(),
        on_battery: on_battery(),
        ram_bytes: ram_bytes(),
        display: display(),
        os: std::env::consts::OS.to_owned(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn core(class: u8, mask: u64) -> cpu::Core {
        cpu::Core { class, mask }
    }

    #[test]
    fn core_ultra_x9_388h_layout() {
        let cores: Vec<cpu::Core> = (0..16)
            .map(|c| core(if c < 4 { 1 } else { 0 }, 1 << c))
            .collect();
        let l3 = [cpu::Cache {
            level: 3,
            size: 18 << 20,
            mask: 0x0fff,
        }];
        let layout = layout_of(&cores, &l3);
        assert_eq!(
            (
                layout.fastest,
                layout.fastest_threads,
                layout.sharing,
                layout.island,
                layout.game_threads
            ),
            (4, 4, 8, 4, 12)
        );
        assert!(layout.hybrid());
    }

    #[test]
    fn six_core_twelve_thread_layout() {
        let cores: Vec<cpu::Core> = (0..6).map(|c| core(0, 0b11 << (2 * c))).collect();
        let l3 = [cpu::Cache {
            level: 3,
            size: 32 << 20,
            mask: 0xfff,
        }];
        let layout = layout_of(&cores, &l3);
        assert_eq!(
            (layout.fastest, layout.fastest_threads, layout.game_threads),
            (6, 12, 12)
        );
        assert!(!layout.hybrid());
    }

    #[test]
    fn integrated_gpus_are_told_from_cards() {
        // Intel Arc B390: 128 MB carve-out, half of 32 GB shared.
        assert!(is_integrated(128 << 20, 16 << 30));
        // RTX 4060 Laptop: 8 GB of its own.
        assert!(!is_integrated(8 << 30, 16 << 30));
    }
}
