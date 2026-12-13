<#
.SYNOPSIS
Starts the VODKA launcher tuned for Intel Core Ultra hybrid laptops (Core Ultra X9 388H and the
other Panther Lake / Arrow Lake H chips), with the VODKA 0.5.5 executables you already have.

.DESCRIPTION
VODKA 0.5.5 pins the game's threads to the processor's fastest cores only. On a Core Ultra X9 388H
that is 4 P-cores for the whole game, while its 8 E-cores (which share the P-cores' 18 MB L3 cache)
sit idle for game work. This script works around that without rebuilding anything:

  1. It reads the processor's layout from Windows: P-cores, E-cores that share the P-cores' L3,
     and LP E-cores on the low-power island (no L3; slow for game threads).
  2. It starts vodka-launcher.exe restricted to the P- and E-cores. vodka.exe inherits that when you
     press Play, so the game never lands on the LP E-cores.
  3. For that launch only it sets LARP_CORES=free (VODKA then spreads the game over those cores
     instead of pinning it to the P-cores) and LARP_THIN_THREADS (half of those cores, the rule
     VODKA itself uses for its command-list translators).
  4. It reports whether the laptop is plugged in and in Best performance power mode, and with
     -BestPerformance switches the power mode for you.

On a processor with 8 or more P-core threads (desktops, 6-core/12-thread parts) it changes nothing:
VODKA's own placement is already right there.

Nothing is installed. The only lasting changes are the ones you ask for: the power mode
(-BestPerformance) and the laptop profile (-ApplyLaptopProfile, with backups first).

Patched VODKA builds with the Intel Core Ultra changes do all of this themselves (Settings >
Advanced > CPU Core Placement: Auto); with those, run the launcher directly.

.PARAMETER LauncherPath
vodka-launcher.exe. Defaults to the one in this script's folder, then its parent folder.

.PARAMETER Placement
Auto (default): P- and E-cores on chips with few P-cores, otherwise unchanged.
PCoresOnly: VODKA's own 0.5.5 behaviour (start the launcher without changes).

.PARAMETER BestPerformance
Switch Windows' power mode to Best performance (Settings > System > Power & battery).

.PARAMETER ApplyLaptopProfile
Settings that keep the game's look and run steadily on this laptop, from its GPU, memory and screen
(both files backed up first). Intel Arc integrated (no NVIDIA): Series S, FSR Quality, FSR frame
generation 2x at a 30 fps base (a locked 60), Reflex off, full textures with 32 GB of memory (else
one level down), full draw distance and crowds. -Upscaler Xess uses XeSS and XeSS frame generation
instead. Every GPU: output matched to a 16:10 screen,
texture sharpness matched to the upscaler, ray tracing off on an integrated Arc (it stops the B390). -ApplyIntelArcSettings is the same.

.PARAMETER Upscaler
Fsr (default) or Xess, for the laptop profile on an Intel Arc. In VODKA up to 0.6.3, on a Core Ultra X9
388H with the Arc B390, every run with XeSS (upscaler or frame generation) ended in a GPU reset seconds
after XeSS started; VODKA's XeSS support is developed off Intel cards (Intel's DP4a path), and the Arc runs
Intel's own XMX path. Xess is for trying it again after an Intel driver or VODKA update.

.PARAMETER FrameGeneration
On (default): frame generation 2x on the 30 fps base. Off: a steady 30 fps without it, after a crash inside
the frame generator.

.PARAMETER Stability
0 (default): the full-quality profile. 1: the same, with the game's compute work run on the graphics
queue (LARP_ONE_QUEUE=1, set when this script starts VODKA; VODKA-CoreUltra.exe sets it itself): no
change to the picture. 2: level 1 plus XeSS Balanced and textures one level down. For a GPU that still
resets with the timeout raised.

.PARAMETER FixGpuTimeout
Raise Windows' GPU timeout (TdrDelay 10 s, TdrDdiDelay 20 s; Windows' defaults are 2 and 5). An
integrated GPU can need more than 2 s for the game's heaviest work (the first frames of the world: ray
tracing structures for the city, mesh pipelines); Windows then resets it and the game stops with
0x887A0005 / 0x887A0006. Asks for administrator approval; takes effect after Windows restarts.
Undo: reg delete "HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" /v TdrDelay /f (and TdrDdiDelay).

.PARAMETER DryRun
Show what would be done, change nothing and start nothing.

.PARAMETER NoStart
Do everything asked (profile, power mode) but do not start the launcher. Exits with code 2 when
-ApplyLaptopProfile found nothing to write to (VODKA never opened yet). VODKA-CoreUltra.exe uses this.

.PARAMETER LogPath
Also write everything this script reports to this file.

.EXAMPLE
.\Start-VODKA-CoreUltra.ps1

.EXAMPLE
.\Start-VODKA-CoreUltra.ps1 -BestPerformance -ApplyLaptopProfile
#>
[CmdletBinding()]
param(
    [string]$LauncherPath,
    [ValidateSet('Auto', 'PCoresOnly')]
    [string]$Placement = 'Auto',
    [switch]$BestPerformance,
    [Alias('ApplyIntelArcSettings')]
    [switch]$ApplyLaptopProfile,
    [ValidateRange(0, 2)][int]$Stability = 0,
    [ValidateSet('Fsr', 'Xess')][string]$Upscaler = 'Fsr',
    [ValidateSet('On', 'Off')][string]$FrameGeneration = 'On',
    [switch]$FixGpuTimeout,
    [switch]$DryRun,
    [switch]$NoStart,
    [string]$LogPath
)

$ErrorActionPreference = 'Stop'
if ($LogPath) { Start-Transcript -LiteralPath $LogPath -Force | Out-Null }
$profileApplied = $false
$restartNeeded = $false
$BestPerformanceGuid = 'ded574b5-45a0-4f42-8737-46345c09c238'

function Say([string]$Text, [string]$Color = 'Gray') { Write-Host $Text -ForegroundColor $Color }

# --- Processor layout (GetLogicalProcessorInformationEx), power status -------------------------

if (-not ('VodkaTopology' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

public static class VodkaTopology {
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetLogicalProcessorInformationEx(int relationship, IntPtr buffer, ref uint length);

    [StructLayout(LayoutKind.Sequential)]
    public struct PowerStatus {
        public byte AcLine; public byte BatteryFlag; public byte Percent; public byte Saver;
        public uint Life; public uint FullLife;
    }

    [DllImport("kernel32.dll")]
    public static extern bool GetSystemPowerStatus(out PowerStatus status);

    static byte[] Describe(int relation) {
        uint len = 0;
        GetLogicalProcessorInformationEx(relation, IntPtr.Zero, ref len);
        if (len == 0) return null;
        IntPtr buffer = Marshal.AllocHGlobal((int)len);
        try {
            if (!GetLogicalProcessorInformationEx(relation, buffer, ref len)) return null;
            byte[] bytes = new byte[len];
            Marshal.Copy(buffer, bytes, 0, (int)len);
            return bytes;
        } finally {
            Marshal.FreeHGlobal(buffer);
        }
    }

    // Each core as { efficiency class, processor mask }; null unless every core is in group 0.
    public static List<ulong[]> Cores() {
        byte[] b = Describe(0);
        if (b == null) return null;
        List<ulong[]> cores = new List<ulong[]>();
        int at = 0;
        while (at + 8 <= b.Length) {
            int relation = BitConverter.ToInt32(b, at);
            int size = BitConverter.ToInt32(b, at + 4);
            if (size < 8 || at + size > b.Length) return null;
            if (relation == 0) {
                if (size < 48) return null;
                if (BitConverter.ToUInt16(b, at + 30) != 1 || BitConverter.ToUInt16(b, at + 40) != 0) return null;
                cores.Add(new ulong[] { b[at + 9], BitConverter.ToUInt64(b, at + 32) });
            }
            at += size;
        }
        return cores.Count > 0 ? cores : null;
    }

    // The processor mask under each L3 cache in group 0.
    public static List<ulong> L3Masks() {
        List<ulong> masks = new List<ulong>();
        byte[] b = Describe(2);
        if (b == null) return masks;
        int at = 0;
        while (at + 8 <= b.Length) {
            int relation = BitConverter.ToInt32(b, at);
            int size = BitConverter.ToInt32(b, at + 4);
            if (size < 8 || at + size > b.Length) break;
            if (relation == 2 && size >= 56 && b[at + 8] == 3 && BitConverter.ToUInt16(b, at + 48) == 0)
                masks.Add(BitConverter.ToUInt64(b, at + 40));
            at += size;
        }
        return masks;
    }
}
'@
}

function Count-Bits([UInt64]$Mask) {
    $n = 0
    for ($i = 0; $i -lt 64; $i++) {
        if ((($Mask -shr $i) -band 1) -ne 0) { $n++ }
    }
    $n
}

function Format-Mask([UInt64]$Mask) {
    $parts = @()
    $i = 0
    while ($i -lt 64) {
        if ((($Mask -shr $i) -band 1) -eq 0) { $i++; continue }
        $first = $i
        while ($i -lt 64 -and (($Mask -shr $i) -band 1) -eq 1) { $i++ }
        if ($i - 1 -eq $first) { $parts += "$first" } else { $parts += "$first-$($i - 1)" }
    }
    $parts -join ', '
}

$coreList = [VodkaTopology]::Cores()
$layout = $null
if ($coreList) {
    $cores = @($coreList | ForEach-Object { [pscustomobject]@{ Class = [int]$_[0]; Mask = [UInt64]$_[1] } })
    $l3 = @([VodkaTopology]::L3Masks())
    $top = ($cores | Measure-Object -Property Class -Maximum).Maximum
    [UInt64]$fast = 0
    foreach ($c in $cores | Where-Object { $_.Class -eq $top }) { $fast = $fast -bor $c.Mask }
    [UInt64]$shared = 0
    foreach ($m in $l3) { if (($m -band $fast) -ne 0) { $shared = $shared -bor $m } }
    [UInt64]$sharing = 0
    [UInt64]$island = 0
    foreach ($c in $cores | Where-Object { $_.Class -ne $top }) {
        if ($shared -ne 0 -and ($c.Mask -band $shared) -eq $c.Mask) { $sharing = $sharing -bor $c.Mask }
        else { $island = $island -bor $c.Mask }
    }
    $layout = [pscustomobject]@{
        Fast = $fast; Sharing = $sharing; Island = $island
        FastCores = @($cores | Where-Object { ($_.Mask -band $fast) -eq $_.Mask }).Count
        SharingCores = @($cores | Where-Object { $_.Mask -ne 0 -and ($_.Mask -band $sharing) -eq $_.Mask }).Count
        IslandCores = @($cores | Where-Object { $_.Mask -ne 0 -and ($_.Mask -band $island) -eq $_.Mask }).Count
    }
}

$cpuName = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name
$gpus = @(Get-CimInstance Win32_VideoController | ForEach-Object { $_.Name })
$hasNvidia = [bool]($gpus | Where-Object { $_ -match 'NVIDIA' })
$hasArc = [bool]($gpus | Where-Object { $_ -match 'Intel.*Arc|Arc.*Intel' })

Say ''
Say 'VODKA - Intel Core Ultra tuning' 'Cyan'
Say "Processor : $cpuName"
if ($layout) {
    Say ("Cores     : {0} fastest ({1}), {2} sharing their L3 ({3}), {4} on the low-power island ({5})" -f `
        $layout.FastCores, (Format-Mask $layout.Fast), $layout.SharingCores, (Format-Mask $layout.Sharing), `
        $layout.IslandCores, (Format-Mask $layout.Island))
} else {
    Say 'Cores     : Windows did not describe them in one processor group.' 'Yellow'
}
Say "GPU       : $($gpus -join ' | ')"

# --- Power ------------------------------------------------------------------------------------

$power = New-Object VodkaTopology+PowerStatus
if ([VodkaTopology]::GetSystemPowerStatus([ref]$power) -and ($power.BatteryFlag -band 128) -eq 0 -and $power.BatteryFlag -ne 255) {
    if ($power.AcLine -eq 0) {
        Say 'Power     : ON BATTERY. Plug in the charger: on battery Windows holds the CPU and GPU far below their clocks.' 'Yellow'
    } else {
        $overlay = (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Power\User\PowerSchemes' -ErrorAction SilentlyContinue).ActiveOverlayAcPowerScheme
        if ($overlay -and $overlay -match $BestPerformanceGuid) {
            Say 'Power     : plugged in, Best performance.' 'Green'
        } elseif ($BestPerformance) {
            if ($DryRun) {
                Say 'Power     : would set the power mode to Best performance.'
            } else {
                & powercfg.exe /overlaysetactive $BestPerformanceGuid
                if ($LASTEXITCODE -eq 0) { Say 'Power     : power mode set to Best performance.' 'Green' }
                else { Say 'Power     : Windows refused; set Settings > System > Power & battery > Power mode > Best performance.' 'Yellow' }
            }
        } else {
            Say 'Power     : plugged in, not Best performance. Run with -BestPerformance, or set it in Settings > System > Power & battery.' 'Yellow'
        }
    }
}

# --- Launcher ---------------------------------------------------------------------------------

if (-not $LauncherPath) {
    $LauncherPath = @(
        (Join-Path $PSScriptRoot 'vodka-launcher.exe'),
        (Join-Path (Split-Path $PSScriptRoot -Parent) 'vodka-launcher.exe')
    ) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}
if (-not $LauncherPath -or -not (Test-Path -LiteralPath $LauncherPath)) {
    throw "vodka-launcher.exe not found. Put this script in the VODKA folder (beside vodka-launcher.exe) or pass -LauncherPath."
}
$LauncherPath = (Resolve-Path -LiteralPath $LauncherPath).Path
$vodkaDir = Split-Path $LauncherPath -Parent

if (Get-Process -Name 'vodka-launcher', 'vodka' -ErrorAction SilentlyContinue) {
    throw 'VODKA is already running. Close the launcher (and the game) first, then run this script again.'
}

# --- Laptop profile: settings.ini and launcher-config.json ------------------------------------

# The same choices as the patched launcher's "Apply Laptop Profile" (launcher/src/laptopProfile.ts),
# written for 0.5.5's files: the look kept (Series S detail, ray tracing, full draw distance and
# crowds, full textures with 32 GB), and a steady frame rate on the Arc B390.

function Get-PanelResolution([int]$Width, [int]$Height, [int]$Most) {
    if ($Width -le 0 -or $Height -le 0) { return 'default' }
    if ([Math]::Abs(($Width / $Height) - 1.6) -gt 0.02) { return 'default' }
    foreach ($size in @(@(2560, 1600), @(1920, 1200), @(1680, 1050), @(1280, 800))) {
        if ($size[1] -le $Most -and $size[0] -le $Width -and $size[1] -le $Height) { return "$($size[0])x$($size[1])" }
    }
    'default'
}

# Sets "key": value in the launcher's JSON text, leaving every other byte as it was.
function Set-JsonValue([string]$Text, [string]$Key, [string]$JsonValue) {
    $pattern = '("' + [regex]::Escape($Key) + '"\s*:\s*)(null|true|false|"(?:[^"\\]|\\.)*"|-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)'
    $found = [regex]::Matches($Text, $pattern)
    if ($found.Count -ne 1) { return $null }
    $evaluator = { param($m) $m.Groups[1].Value + $JsonValue }.GetNewClosure()
    [regex]::Replace($Text, $pattern, [System.Text.RegularExpressions.MatchEvaluator]$evaluator)
}

if ($ApplyLaptopProfile) {
    $ramGb = [double](Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB
    $screen = Get-CimInstance Win32_VideoController | Where-Object { $_.CurrentHorizontalResolution } | Select-Object -First 1
    $panelW = 0; $panelH = 0; $refresh = 0
    if ($screen) { $panelW = [int]$screen.CurrentHorizontalResolution; $panelH = [int]$screen.CurrentVerticalResolution; $refresh = [int]$screen.CurrentRefreshRate }
    $integratedArc = $hasArc -and -not $hasNvidia
    $resolution = Get-PanelResolution $panelW $panelH $(if ($hasNvidia) { 1600 } else { 1200 })
    Say ("Profile   : {0:N0} GB memory, screen {1}x{2} at {3} Hz" -f $ramGb, $panelW, $panelH, $refresh)

    $configFile = @(
        (Join-Path $vodkaDir 'launcher-config.json'),
        (Join-Path $env:APPDATA 'app.skuza.vodka\launcher-config.json')
    ) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    $dataDir = $null
    if ($configFile) { $dataDir = (Get-Content -Raw -Encoding UTF8 -LiteralPath $configFile | ConvertFrom-Json).paths.dataDir }
    if (-not $dataDir -and $env:LARP_DATA_DIR) { $dataDir = $env:LARP_DATA_DIR }

    # settings.ini (the game's own settings): only for an integrated Intel Arc; with an NVIDIA GPU
    # the launcher's "Apply Best RTX Setup" sets DLSS.
    if ($integratedArc) {
        if (-not $dataDir) {
            Say 'Profile   : could not find VODKA''s data folder; open the launcher once, then run this again.' 'Yellow'
        } else {
            $ini = Join-Path $dataDir '7952987A\settings.ini'
            # Full textures with 28 GB or more at every level: the GPU resets on this laptop are not memory load
            # (DRED: page faults in the driver's own memory with 17 GB of the budget free).
            $textures = if ($ramGb -ge 28) { 'full' } else { '1 level down' }
            $mode = if ($Stability -ge 2) { 'balanced' } else { 'quality' }
            $upscalerKey = $Upscaler.ToLowerInvariant()
            $upscalerName = if ($upscalerKey -eq 'xess') { 'XeSS' } else { 'FSR' }
            $want = [ordered]@{
                upscaler = $upscalerKey; upscaler_mode = $mode
                frame_generator = $upscalerKey; frame_generation = $(if ($FrameGeneration -eq 'Off') { 'off' } else { '2x' }); frame_rate = '30'
                reflex = 'off'; texture_detail = $textures
                draw_scale = '100%'; crowd_density = '100%'; traffic_density = '100%'
                # Laptop panels with this GPU peak around 170-500 nits: HDR10 there looks dimmer and flatter
                # than SDR, and it adds a second presentation plane for the GPU to compose.
                hdr = 'off'
            }
            $lines = @()
            if (Test-Path -LiteralPath $ini) { $lines = @(Get-Content -Encoding UTF8 -LiteralPath $ini) }
            foreach ($key in $want.Keys) {
                $line = "$key = $($want[$key])"
                $at = -1
                for ($i = 0; $i -lt $lines.Count; $i++) { if ($lines[$i] -match "^\s*$([regex]::Escape($key))\s*=") { $at = $i; break } }
                if ($at -ge 0) { $lines[$at] = $line } else { $lines += $line }
            }
            if ($DryRun) {
                Say "Profile   : would write to $ini :"
                $want.Keys | ForEach-Object { Say "              $_ = $($want[$_])" }
            } else {
                New-Item -ItemType Directory -Force -Path (Split-Path $ini -Parent) | Out-Null
                if (Test-Path -LiteralPath $ini) { Copy-Item -LiteralPath $ini -Destination "$ini.bak-$(Get-Date -Format yyyyMMdd-HHmmss)" }
                [IO.File]::WriteAllLines($ini, [string[]]$lines, (New-Object Text.UTF8Encoding $false))
                Say "Profile   : stability level $Stability, $upscalerName $mode, $(if ($FrameGeneration -eq 'Off') { 'no frame generation, 30 fps' } else { "$upscalerName FG 2x at a 30 fps base (60 out)" }), Reflex off, HDR off, textures $textures, full world detail -> $ini" 'Green'
            }
        }
    }

    # launcher-config.json: console, output size, texture sharpness (0.5.5 takes a number:
    # log2(2/3) = -0.585 matches FSR, XeSS and DLSS Quality), ray tracing (off on an integrated Arc).
    if (-not $configFile) {
        Say 'Profile   : launcher-config.json not found; open the launcher once, then run this again.' 'Yellow'
    } else {
        $text = Get-Content -Raw -Encoding UTF8 -LiteralPath $configFile
        # Ray tracing: off on an integrated Arc. Hardware ray tracing stops the Arc B390 at the world's first frames
        # in VODKA 0.7.0 (DRED: a compute dispatch that never ends), and a stability level applied with it on
        # (2026-12-13) put it back on behind the launcher's own laptop profile, which keeps it off.
        $rtValue = if ($integratedArc) { '"off"' } else { '"hardware"' }
        $edits = [ordered]@{ resolution = """$resolution"""; mipBias = '-0.585'; rt = $rtValue }
        if ($integratedArc) {
            $edits['console'] = '"series-s"'
            # 0.5.5 takes an integrated GPU's 128 MB "dedicated" figure for its memory and would shrink
            # texture streaming to ~42 MB. An explicit budget skips that guess: 8192 MB is above the
            # console's native pool (the game keeps its own budgets); with less RAM, a sixth of it.
            $streamMb = if ($ramGb -ge 28) { 8192 } else { [int][Math]::Floor($ramGb * 1024 / 6) }
            $edits['streamBudget'] = "$streamMb"
            # Stability on Arc (VODKA is tested on NVIDIA only): no second (async compute) queue, whose
            # cross-queue barriers are the riskiest path on a new driver; no NVIDIA-only MFG-Unlocker.
            $edits['asyncCompute'] = 'false'
            $edits['useMfgUnlocker'] = 'false'
        }
        $changed = $text
        foreach ($key in $edits.Keys) {
            $next = Set-JsonValue $changed $key $edits[$key]
            if ($null -eq $next) { Say "Profile   : '$key' not found once in launcher-config.json; left as it is." 'Yellow' }
            else { $changed = $next }
        }
        if ($DryRun) {
            Say "Profile   : would set in $configFile :"
            $edits.Keys | ForEach-Object { Say "              $_ = $($edits[$_])" }
        } elseif ($changed -ne $text) {
            try { $changed | ConvertFrom-Json | Out-Null } catch { throw "The edited launcher-config.json would not be valid JSON; nothing was written." }
            Copy-Item -LiteralPath $configFile -Destination "$configFile.bak-$(Get-Date -Format yyyyMMdd-HHmmss)"
            [IO.File]::WriteAllText($configFile, $changed, (New-Object Text.UTF8Encoding $false))
            Say "Profile   : output $resolution, texture sharpness -0.585, ray tracing $(if ($integratedArc) { 'off' } else { 'on' })$(if ($integratedArc) { ", Series S, streaming budget $streamMb MB, async compute off, MFG-Unlocker off" }) -> $configFile" 'Green'
        }
        if (-not $DryRun) { $profileApplied = $true }
    }
}

# --- GPU timeout (TDR) ------------------------------------------------------------------------

if ($FixGpuTimeout) {
    $tdrKey = 'HKLM:\SYSTEM\CurrentControlSet\Control\GraphicsDrivers'
    $current = Get-ItemProperty -Path $tdrKey -ErrorAction SilentlyContinue
    $tdr = 2; $ddi = 5
    if ($current -and $null -ne $current.TdrDelay) { $tdr = [int]$current.TdrDelay }
    if ($current -and $null -ne $current.TdrDdiDelay) { $ddi = [int]$current.TdrDdiDelay }
    if ($tdr -ge 10 -and $ddi -ge 20) {
        Say "GPU timeout: already raised (TdrDelay $tdr s, TdrDdiDelay $ddi s)." 'Green'
    } elseif ($DryRun) {
        Say "GPU timeout: would raise TdrDelay $tdr -> 10 s and TdrDdiDelay $ddi -> 20 s (administrator approval, then a restart)."
    } else {
        $regKey = 'HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers'
        $command = "/c reg add `"$regKey`" /v TdrDelay /t REG_DWORD /d 10 /f && reg add `"$regKey`" /v TdrDdiDelay /t REG_DWORD /d 20 /f"
        try {
            $elevated = Start-Process -FilePath (Join-Path $env:SystemRoot 'System32\cmd.exe') -ArgumentList $command -Verb RunAs -WindowStyle Hidden -Wait -PassThru
            if ($elevated.ExitCode -eq 0) {
                $restartNeeded = $true
                Say 'GPU timeout: raised to 10 s (TdrDelay) and 20 s (TdrDdiDelay). Restart Windows for it to apply.' 'Green'
            } else {
                Say "GPU timeout: reg.exe failed (exit $($elevated.ExitCode)); nothing changed." 'Yellow'
            }
        } catch {
            Say 'GPU timeout: administrator approval was declined; nothing changed.' 'Yellow'
        }
    }
}

if ($NoStart) {
    if ($restartNeeded) {
        Say 'Done. Restart Windows, then start VODKA.'
        exit 3
    }
    if ($ApplyLaptopProfile -and -not $DryRun -and -not $profileApplied) {
        Say 'Profile   : nothing was written (open the VODKA launcher once so its files exist, then try again).' 'Yellow'
        exit 2
    }
    Say 'Done; not starting VODKA (-NoStart).'
    exit 0
}

if ($restartNeeded) {
    Say ''
    Say 'Restart Windows now so the raised GPU timeout applies, then start VODKA. (Not starting it now.)' 'Cyan'
    exit 3
}

# --- Placement and start ------------------------------------------------------------------------

[UInt64]$affinity = 0
$env:LARP_CORES = $null
$env:LARP_THIN_THREADS = $null
if ($Placement -eq 'Auto' -and $layout -and (Count-Bits $layout.Fast) -lt 8 -and $layout.Sharing -ne 0) {
    $affinity = $layout.Fast -bor $layout.Sharing
    $gameCores = Count-Bits $affinity
    $translators = [Math]::Max(2, [Math]::Min(8, [Math]::Floor($gameCores / 2)))
    $env:LARP_CORES = 'free'
    $env:LARP_THIN_THREADS = "$translators"
    Say ("Placement : the game on the {0} P- and E-cores ({1}), off the low-power island; {2} translator threads." -f `
        $gameCores, (Format-Mask $affinity), $translators) 'Green'
} elseif ($Placement -eq 'Auto' -and $layout) {
    Say "Placement : VODKA's own placement is already right for this processor; nothing changed."
} else {
    Say "Placement : unchanged (VODKA's own)."
}
$env:LARP_ONE_QUEUE = $null
if ($Stability -ge 1) {
    $env:LARP_ONE_QUEUE = '1'
    Say "Stability : level $Stability; the game's compute work runs on the graphics queue (LARP_ONE_QUEUE=1)."
}

if ($DryRun) {
    Say ''
    Say "Dry run: would start $LauncherPath" 'Cyan'
    if ($affinity -ne 0) { Say "          with processors $(Format-Mask $affinity), LARP_CORES=$env:LARP_CORES, LARP_THIN_THREADS=$env:LARP_THIN_THREADS" }
    $env:LARP_CORES = $null
    $env:LARP_THIN_THREADS = $null
    $env:LARP_ONE_QUEUE = $null
    return
}

$process = Start-Process -FilePath $LauncherPath -WorkingDirectory $vodkaDir -PassThru
if ($affinity -ne 0) {
    try {
        $process.ProcessorAffinity = [IntPtr][Int64]$affinity
        Say 'Launcher  : started on those cores; press Play as usual (the game inherits them).' 'Green'
    } catch {
        Say "Launcher  : started, but Windows refused the core restriction ($($_.Exception.Message)). The game will use VODKA's default placement." 'Yellow'
    }
} else {
    Say 'Launcher  : started.' 'Green'
}
if ($hasArc -and -not $hasNvidia -and -not $ApplyLaptopProfile) {
    Say ''
    Say 'Intel Arc tip: rerun with -ApplyLaptopProfile for settings that keep the look and run steadily' 'Cyan'
    Say '               (Series S, FSR Quality + matched texture sharpness, FSR FG 2x at 30 fps = 60, full world detail).' 'Cyan'
}
