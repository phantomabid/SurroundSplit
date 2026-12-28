<#
.SYNOPSIS
    SurroundSplit v2.5.8 - Spanned Taskbar + Zero-Spill Per-Monitor Maximize, Fullscreen, Native Windows 11 Snap Integration, Tiling & Settings Dashboard for NVIDIA Surround on Windows 10/11.

.DESCRIPTION
    All-in-one installer, compiler, NVIDIA nvsmartmax patcher, GUI/CLI configurator, and uninstaller.
    Compatible with both Windows PowerShell 5.1 and PowerShell 7+.

.PARAMETER Action
    Menu | Install | Uninstall | Start | Stop | Restart | Status | Configure | Gui | DisableNvSmartMax | RestoreNvSmartMax | BuildOnly | LogonStart
#>
[CmdletBinding()]
param(
    [ValidateSet("Menu", "Install", "Uninstall", "Start", "Stop", "Restart", "Status", "Configure", "Gui", "DisableNvSmartMax", "RestoreNvSmartMax", "BuildOnly", "LogonStart")]
    [string]$Action = "Menu",

    [string]$InstallDir = (Join-Path $(if ($env:LOCALAPPDATA) { $env:LOCALAPPDATA } elseif ([Environment]::GetFolderPath('LocalApplicationData')) { [Environment]::GetFolderPath('LocalApplicationData') } else { $env:TEMP }) "SurroundSplit"),
    [switch]$SkipNvSmartMaxPatch,
    [switch]$RestoreNvSmartMaxOnUninstall,
    [switch]$ForceRebuild,
    [switch]$NoAutoStart,
    [switch]$OpenGuiAfterInstall
)

$ErrorActionPreference = "Stop"
$ScriptRoot = if ($PSScriptRoot) { $PSScriptRoot } else { Split-Path -Parent $MyInvocation.MyCommand.Definition }
$TaskName = "SurroundSplit"
$LegacyTaskName = "SurroundSplitMax"
$BinNames = @("SurroundSplit64.dll", "SurroundSplitHost64.exe", "SurroundSplit32.dll", "SurroundSplitHost32.exe")
$NvFiles = @("nvsmartmax.dll", "nvsmartmax64.dll", "nvsmartmaxapp.exe", "nvsmartmaxapp64.exe")

function Test-IsAdmin {
    $id = [Security.Principal.WindowsIdentity]::GetCurrent()
    $p = New-Object Security.Principal.WindowsPrincipal($id)
    return $p.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Ensure-Admin {
    param([string]$TargetAction)
    if (Test-IsAdmin) { return }
    Write-Host "[*] Requesting Administrator privileges for '$TargetAction'..." -ForegroundColor Yellow
    $psExe = if (Get-Command pwsh.exe -ErrorAction SilentlyContinue) { "pwsh.exe" } else { "powershell.exe" }
    $argList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$PSCommandPath`"", "-Action", $TargetAction, "-InstallDir", "`"$InstallDir`"")
    if ($SkipNvSmartMaxPatch) { $argList += "-SkipNvSmartMaxPatch" }
    if ($RestoreNvSmartMaxOnUninstall) { $argList += "-RestoreNvSmartMaxOnUninstall" }
    if ($ForceRebuild) { $argList += "-ForceRebuild" }
    if ($NoAutoStart) { $argList += "-NoAutoStart" }
    if ($OpenGuiAfterInstall) { $argList += "-OpenGuiAfterInstall" }
    Start-Process -FilePath $psExe -Verb RunAs -ArgumentList ($argList -join " ")
    exit
}

function Send-ReloadBroadcast {
    $sig = @'
using System;
using System.Runtime.InteropServices;
public static class SSMMsg {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    public static extern uint RegisterWindowMessage(string lpString);
    [DllImport("user32.dll")]
    public static extern IntPtr SendMessageTimeout(IntPtr hWnd, uint Msg, UIntPtr wParam, IntPtr lParam, uint fuFlags, uint uTimeout, out UIntPtr lpdwResult);
}
'@
    if (-not ("SSMMsg" -as [type])) {
        Add-Type -TypeDefinition $sig -ErrorAction SilentlyContinue | Out-Null
    }
    if ("SSMMsg" -as [type]) {
        $msg = [SSMMsg]::RegisterWindowMessage("SurroundSplit_ReloadMsg")
        $res = [UIntPtr]::Zero
        [SSMMsg]::SendMessageTimeout([IntPtr]0xFFFF, $msg, [UIntPtr]::Zero, [IntPtr]::Zero, 0x000A, 100, [ref]$res) | Out-Null
    }
}

function Stop-SurroundSplitProcesses {
    Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Disable-ScheduledTask -ErrorAction SilentlyContinue | Out-Null
    Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Stop-ScheduledTask -ErrorAction SilentlyContinue
    foreach ($evName in @("Global\SurroundSplit_QuitAllEvent", "Local\SurroundSplit_QuitEvent")) {
        try {
            $ev = [System.Threading.EventWaitHandle]::OpenExisting($evName)
            $ev.Set() | Out-Null
            $ev.Dispose()
        } catch {}
    }
    Start-Sleep -Milliseconds 450
    Stop-Process -Name "SurroundSplitMax", "SurroundSplitHost64", "SurroundSplitHost32" -Force -ErrorAction SilentlyContinue
    & cmd.exe /c "taskkill.exe /F /IM SurroundSplitHost64.exe /IM SurroundSplitHost32.exe /T >nul 2>&1"
    Start-Sleep -Milliseconds 300
}

function Get-NvDriverFolders {
    return @(Get-ChildItem "C:\Windows\System32\DriverStore\FileRepository\nv_dispi.inf_amd64_*" -Directory -ErrorAction SilentlyContinue)
}

function Test-NvSmartMaxActive {
    foreach ($dir in (Get-NvDriverFolders)) {
        foreach ($f in $NvFiles) {
            if (Test-Path (Join-Path $dir.FullName $f)) { return $true }
        }
    }
    return $false
}

function Disable-NvSmartMax {
    param([switch]$Quiet)
    Ensure-Admin -TargetAction "DisableNvSmartMax"
    $dirs = Get-NvDriverFolders
    if ($dirs.Count -eq 0) {
        if (-not $Quiet) { Write-Host "[!] No NVIDIA nv_dispi.inf_amd64_* DriverStore folders found." -ForegroundColor Yellow }
        return
    }
    if (-not (Test-NvSmartMaxActive)) {
        if (-not $Quiet) { Write-Host "[OK] NVIDIA nvsmartmax binaries are already disabled (*.bak)." -ForegroundColor Green }
        return
    }

    if (-not $Quiet) { Write-Host "[*] Stopping NVIDIA Display Container & disabling legacy nvsmartmax binaries..." -ForegroundColor Cyan }
    Stop-Service -Name "NVDisplay.ContainerLocalSystem" -Force -ErrorAction SilentlyContinue
    Stop-Process -Name "nvcplui", "nvsmartmaxapp", "nvsmartmaxapp64", "explorer" -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2

    foreach ($dir in $dirs) {
        & takeown.exe /F $dir.FullName /A | Out-Null
        & icacls.exe $dir.FullName /grant "Administrators:(OI)(CI)F" | Out-Null
        foreach ($f in $NvFiles) {
            $target = Join-Path $dir.FullName $f
            $bak = "$target.bak"
            if (Test-Path $target) {
                & takeown.exe /F $target /A | Out-Null
                & icacls.exe $target /grant "Administrators:F" | Out-Null
                if (Test-Path $bak) { Remove-Item -Path $bak -Force -ErrorAction SilentlyContinue }
                Rename-Item -Path $target -NewName "$f.bak" -Force
            }
        }
    }

    Start-Service -Name "NVDisplay.ContainerLocalSystem" -ErrorAction SilentlyContinue
    if (-not (Get-Process -Name "explorer" -ErrorAction SilentlyContinue)) {
        Start-Process "explorer.exe"
    }
    if (-not $Quiet) { Write-Host "[OK] Disabled nvsmartmax binaries. Windows taskbar can now span across Surround displays." -ForegroundColor Green }
}

function Restore-NvSmartMax {
    Ensure-Admin -TargetAction "RestoreNvSmartMax"
    $dirs = Get-NvDriverFolders
    if ($dirs.Count -eq 0) {
        Write-Host "[!] No NVIDIA DriverStore folders found." -ForegroundColor Yellow
        return
    }

    Write-Host "[*] Restoring original NVIDIA nvsmartmax binaries..." -ForegroundColor Cyan
    Stop-Service -Name "NVDisplay.ContainerLocalSystem" -Force -ErrorAction SilentlyContinue
    Stop-Process -Name "nvcplui", "nvsmartmaxapp", "nvsmartmaxapp64", "explorer" -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2

    foreach ($dir in $dirs) {
        & takeown.exe /F $dir.FullName /A | Out-Null
        & icacls.exe $dir.FullName /grant "Administrators:(OI)(CI)F" | Out-Null
        foreach ($f in $NvFiles) {
            $bak = Join-Path $dir.FullName "$f.bak"
            $orig = Join-Path $dir.FullName $f
            if (Test-Path $bak) {
                if (Test-Path $orig) { Remove-Item -Path $orig -Force -ErrorAction SilentlyContinue }
                Rename-Item -Path $bak -NewName $f -Force
            }
        }
    }

    Start-Service -Name "NVDisplay.ContainerLocalSystem" -ErrorAction SilentlyContinue
    if (-not (Get-Process -Name "explorer" -ErrorAction SilentlyContinue)) {
        Start-Process "explorer.exe"
    }
    Write-Host "[OK] Stock NVIDIA nvsmartmax binaries restored." -ForegroundColor Green
}

function Find-MsvcToolchain {
    $vsWhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $vsPath = $null
    if (Test-Path $vsWhere) {
        $vsPath = & $vsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
    }
    if (-not $vsPath) {
        foreach ($ver in "18", "2022", "2019") {
            foreach ($ed in "Community", "Professional", "Enterprise", "BuildTools") {
                $cand = "C:\Program Files\Microsoft Visual Studio\$ver\$ed"
                if (Test-Path (Join-Path $cand "VC\Auxiliary\Build\vcvars64.bat")) { $vsPath = $cand; break }
                $cand86 = "C:\Program Files (x86)\Microsoft Visual Studio\$ver\$ed"
                if (Test-Path (Join-Path $cand86 "VC\Auxiliary\Build\vcvars64.bat")) { $vsPath = $cand86; break }
            }
            if ($vsPath) { break }
        }
    }
    if (-not $vsPath) { return $null }
    $vc64 = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
    $vc32 = Join-Path $vsPath "VC\Auxiliary\Build\vcvars32.bat"
    if ((Test-Path $vc64) -and (Test-Path $vc32)) {
        return @{ VsPath = $vsPath; Vc64 = $vc64; Vc32 = $vc32 }
    }
    return $null
}

function Build-SurroundSplitBinaries {
    param([string]$OutDir)
    $srcDir = Join-Path $ScriptRoot "src"
    $dllSrc = Join-Path $srcDir "SurroundSplitDll.cpp"
    $hostSrc = Join-Path $srcDir "SurroundSplitHost.cpp"
    if (-not ((Test-Path $dllSrc) -and (Test-Path $hostSrc))) {
        throw "Source files not found at '$srcDir'."
    }

    $msvc = Find-MsvcToolchain
    if (-not $msvc) {
        throw "Visual Studio C++ x64/x86 Build Tools not found. Install 'Desktop development with C++' in Visual Studio Build Tools."
    }

    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
    Copy-Item -Path $dllSrc -Destination (Join-Path $OutDir "SurroundSplitDll.cpp") -Force
    Copy-Item -Path $hostSrc -Destination (Join-Path $OutDir "SurroundSplitHost.cpp") -Force

    Write-Host "[*] Compiling 64-bit & 32-bit SurroundSplit v2.5.8 native binaries with MSVC ($($msvc.VsPath))..." -ForegroundColor Cyan
    & cmd.exe /c "`"$($msvc.Vc64)`" >nul && cd /d `"$OutDir`" && cl.exe /nologo /utf-8 /O2 /MT /EHsc /W3 /LD SurroundSplitDll.cpp /Fe:SurroundSplit64.dll && cl.exe /nologo /utf-8 /O2 /MT /EHsc /W3 SurroundSplitHost.cpp /Fe:SurroundSplitHost64.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED"
    & cmd.exe /c "`"$($msvc.Vc32)`" >nul && cd /d `"$OutDir`" && cl.exe /nologo /utf-8 /O2 /MT /EHsc /W3 /LD SurroundSplitDll.cpp /Fe:SurroundSplit32.dll && cl.exe /nologo /utf-8 /O2 /MT /EHsc /W3 SurroundSplitHost.cpp /Fe:SurroundSplitHost32.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED"

    Remove-Item (Join-Path $OutDir "*.obj"), (Join-Path $OutDir "*.exp"), (Join-Path $OutDir "*.lib"), (Join-Path $OutDir "*.manifest"), (Join-Path $OutDir "SurroundSplit*.cpp") -Force -ErrorAction SilentlyContinue

    foreach ($b in $BinNames) {
        if (-not (Test-Path (Join-Path $OutDir $b))) {
            throw "Compilation failed: '$b' was not produced."
        }
    }
    Write-Host "[OK] Built all 4 x64/x86 native binaries in '$OutDir'." -ForegroundColor Green
}

function Repair-IniBomAndDuplicateSections {
    param([string]$Path)
    if (-not (Test-Path $Path)) { return }
    $rawBytes = [System.IO.File]::ReadAllBytes($Path)
    $hasUtf8Bom = ($rawBytes.Length -ge 3 -and $rawBytes[0] -eq 0xEF -and $rawBytes[1] -eq 0xBB -and $rawBytes[2] -eq 0xBF)
    $text = [System.IO.File]::ReadAllText($Path)
    if ($text.Length -gt 0 -and [int]$text[0] -eq 0xFEFF) { $text = $text.Substring(1) }
    $rawLines = @($text -split "\r?\n")
    $seenSection = $false
    $kvLast = @{}
    $clean = New-Object System.Collections.Generic.List[string]
    foreach ($ln in $rawLines) {
        $trim = $ln.Trim()
        if ($trim -ieq "[General]") {
            if ($seenSection) { continue }
            $seenSection = $true
            $clean.Add("[General]")
            continue
        }
        if ($ln -match "^\s*([A-Za-z0-9_]+)\s*=\s*(.*)$") {
            $k = $Matches[1]
            $v = $Matches[2].Trim()
            if ($kvLast.ContainsKey($k)) {
                $clean[$kvLast[$k]] = "$k=$v"
            } else {
                $kvLast[$k] = $clean.Count
                $clean.Add("$k=$v")
            }
        } else {
            $clean.Add($ln)
        }
    }
    while ($clean.Count -gt 0 -and $clean[$clean.Count - 1] -eq "") { $clean.RemoveAt($clean.Count - 1) }
    if ($hasUtf8Bom -or ($clean.Count -ne $rawLines.Count)) {
        $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
        [System.IO.File]::WriteAllLines($Path, $clean.ToArray(), $utf8NoBom)
    }
}

function Get-IniValue {
    param([string]$Path, [string]$Key, [string]$Default)
    if (-not (Test-Path $Path)) { return $Default }
    Repair-IniBomAndDuplicateSections -Path $Path
    $val = $Default
    foreach ($line in ([System.IO.File]::ReadAllLines($Path))) {
        if ($line -match "^\s*$Key\s*=\s*(.*)$") {
            $val = $Matches[1].Trim()
        }
    }
    return $val
}

function Set-IniValue {
    param([string]$Path, [string]$Key, [string]$Value, [string]$Section = "General")
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    if (-not (Test-Path $Path)) {
        [System.IO.File]::WriteAllText($Path, "[$Section]`r`n$Key=$Value`r`n", $utf8NoBom)
        return
    }
    Repair-IniBomAndDuplicateSections -Path $Path
    $lines = [System.Collections.Generic.List[string]]::new([System.IO.File]::ReadAllLines($Path))
    $updated = $false
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i] -match "^\s*$Key\s*=") {
            $lines[$i] = "$Key=$Value"
            $updated = $true
            break
        }
    }
    if (-not $updated) { $lines.Add("$Key=$Value") }
    [System.IO.File]::WriteAllLines($Path, $lines.ToArray(), $utf8NoBom)
}

function Clear-UnusedStampedDlls {
    param([string]$Dir)
    if (-not (Test-Path $Dir)) { return }
    Remove-Item (Join-Path $Dir "*.old_*") -Force -ErrorAction SilentlyContinue
    Remove-Item (Join-Path $Dir "SurroundSplit64_*.dll") -Force -ErrorAction SilentlyContinue
    Remove-Item (Join-Path $Dir "SurroundSplit32_*.dll") -Force -ErrorAction SilentlyContinue
}

function Install-SurroundSplit {
    Ensure-Admin -TargetAction "Install"

    if (-not $SkipNvSmartMaxPatch) {
        Disable-NvSmartMax
    }

    Stop-SurroundSplitProcesses

    Unregister-ScheduledTask -TaskName $LegacyTaskName -Confirm:$false -ErrorAction SilentlyContinue
    $legacyDir = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) "SurroundSplitMax"
    if ((Test-Path $legacyDir) -and ($legacyDir -ne $InstallDir)) {
        $stampLeg = [DateTime]::UtcNow.Ticks
        foreach ($f in $BinNames) {
            $lp = Join-Path $legacyDir $f
            if (Test-Path $lp) { Move-Item $lp "$lp.old_$stampLeg" -Force -ErrorAction SilentlyContinue }
        }
        Remove-Item -Path $legacyDir -Recurse -Force -ErrorAction SilentlyContinue
    }

    New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
    & icacls.exe $InstallDir /grant "*S-1-15-2-1:(OI)(CI)RX" "*S-1-15-2-2:(OI)(CI)RX" 2>$null | Out-Null
    Clear-UnusedStampedDlls -Dir $InstallDir

    $stamp = [DateTime]::UtcNow.Ticks
    foreach ($b in $BinNames) {
        $existing = Join-Path $InstallDir $b
        if (Test-Path $existing) {
            Move-Item -Path $existing -Destination "$existing.old_$stamp" -Force -ErrorAction SilentlyContinue
        }
    }
    Clear-UnusedStampedDlls -Dir $InstallDir

    $prebuiltDir = Join-Path $ScriptRoot "bin"
    $hasPrebuilt = (-not $ForceRebuild) -and (($BinNames | Where-Object { Test-Path (Join-Path $prebuiltDir $_) }).Count -eq 4)

    if ($hasPrebuilt) {
        Write-Host "[*] Installing pre-compiled SurroundSplit v2.5.8 binaries from '$prebuiltDir'..." -ForegroundColor Cyan
        foreach ($b in $BinNames) {
            Copy-Item -Path (Join-Path $prebuiltDir $b) -Destination (Join-Path $InstallDir $b) -Force
        }
    } else {
        Build-SurroundSplitBinaries -OutDir $InstallDir
    }

    $stateIni = Join-Path $InstallDir "state.ini"
    $lockedOld = @(Get-ChildItem -Path $InstallDir -Filter "*.old_*" -ErrorAction SilentlyContinue)
    $lockedStamped = @(Get-ChildItem -Path $InstallDir -Filter "SurroundSplit64_*.dll" -ErrorAction SilentlyContinue) +
                     @(Get-ChildItem -Path $InstallDir -Filter "SurroundSplit32_*.dll" -ErrorAction SilentlyContinue)
    if (($lockedOld.Count -gt 0) -or ($lockedStamped.Count -gt 0)) {
        $s64 = "SurroundSplit64_$stamp.dll"
        $s32 = "SurroundSplit32_$stamp.dll"
        Copy-Item -Path (Join-Path $InstallDir "SurroundSplit64.dll") -Destination (Join-Path $InstallDir $s64) -Force
        Copy-Item -Path (Join-Path $InstallDir "SurroundSplit32.dll") -Destination (Join-Path $InstallDir $s32) -Force
        if (-not (Test-Path $stateIni)) {
            Set-Content -Path $stateIni -Value "[Internal]`r`nActiveDll64=$s64`r`nActiveDll32=$s32`r`n" -Encoding Unicode
        } else {
            $k32s = @"
using System;
using System.Runtime.InteropServices;
public static class SSMIni {
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern bool WritePrivateProfileString(string lpAppName, string lpKeyName, string lpString, string lpFileName);
}
"@
            if (-not ("SSMIni" -as [type])) { Add-Type -TypeDefinition $k32s -ErrorAction SilentlyContinue | Out-Null }
            [SSMIni]::WritePrivateProfileString("Internal", "ActiveDll64", $s64, $stateIni) | Out-Null
            [SSMIni]::WritePrivateProfileString("Internal", "ActiveDll32", $s32, $stateIni) | Out-Null
        }
    } elseif (Test-Path $stateIni) {
        $k32s = @"
using System;
using System.Runtime.InteropServices;
public static class SSMIni {
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern bool WritePrivateProfileString(string lpAppName, string lpKeyName, string lpString, string lpFileName);
}
"@
        if (-not ("SSMIni" -as [type])) { Add-Type -TypeDefinition $k32s -ErrorAction SilentlyContinue | Out-Null }
        [SSMIni]::WritePrivateProfileString("Internal", "ActiveDll64", $null, $stateIni) | Out-Null
        [SSMIni]::WritePrivateProfileString("Internal", "ActiveDll32", $null, $stateIni) | Out-Null
    }

    Copy-Item -Path $PSCommandPath -Destination (Join-Path $InstallDir "SurroundSplit.ps1") -Force -ErrorAction SilentlyContinue
    foreach ($aux in "Install.bat", "Configure.bat", "Uninstall.bat", "config.default.ini") {
        $auxSrc = Join-Path $ScriptRoot $aux
        if (Test-Path $auxSrc) { Copy-Item -Path $auxSrc -Destination (Join-Path $InstallDir $aux) -Force -ErrorAction SilentlyContinue }
    }
    $cfgDest = Join-Path $InstallDir "config.ini"
    $cfgDefault = Join-Path $ScriptRoot "config.default.ini"
    if (-not (Test-Path $cfgDest)) {
        if (Test-Path $cfgDefault) {
            Copy-Item -Path $cfgDefault -Destination $cfgDest -Force
        } else {
            Set-IniValue -Path $cfgDest -Key "Enabled" -Value "1"
        }
    } else {
        Repair-IniBomAndDuplicateSections -Path $cfgDest
        foreach ($pair in @(
            @{K="BezelGapPx"; V="0"},
            @{K="AutoFixBezelSpawns"; V="1"},
            @{K="FastTaskbar"; V="1"},
            @{K="TaskbarAnimMs"; V="95"},
            @{K="AsterMonitorWake"; V="1"},
            @{K="AsterWakeTargetHz"; V="0"},
            @{K="SnapHotkeys"; V="1"}
        )) {
            if ((Get-IniValue -Path $cfgDest -Key $pair.K -Default "__MISSING__") -eq "__MISSING__") {
                Set-IniValue -Path $cfgDest -Key $pair.K -Value $pair.V
            }
        }
        if ((Get-IniValue -Path $cfgDest -Key "TaskbarAnimMs" -Default "95") -eq "35") {
            Set-IniValue -Path $cfgDest -Key "TaskbarAnimMs" -Value "95"
        }
    }

    if (-not $NoAutoStart) {
        $hostExeTask = Join-Path $InstallDir "SurroundSplitHost64.exe"
        $fullCurrentUser = [Security.Principal.WindowsIdentity]::GetCurrent().Name
        if (-not $fullCurrentUser) {
            $fullCurrentUser = if ($env:USERDOMAIN) { "$($env:USERDOMAIN)\$($env:USERNAME)" } else { $env:USERNAME }
        }
        $action      = New-ScheduledTaskAction -Execute $hostExeTask -WorkingDirectory $InstallDir
        $trigAny     = New-ScheduledTaskTrigger -AtLogOn
        $trigUser    = New-ScheduledTaskTrigger -AtLogOn -User $fullCurrentUser
        $trigDelayed = New-ScheduledTaskTrigger -AtLogOn -User $fullCurrentUser
        $trigDelayed.Delay = "PT8S"
        $principal   = New-ScheduledTaskPrincipal -UserId $fullCurrentUser -LogonType Interactive -RunLevel Highest
        $settings    = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable -ExecutionTimeLimit ([TimeSpan]::Zero) -MultipleInstances IgnoreNew
        Register-ScheduledTask -TaskName $TaskName -Action $action -Trigger @($trigAny, $trigUser, $trigDelayed) -Principal $principal -Settings $settings -Force | Out-Null

        $runRegPath = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run"
        if (-not (Test-Path $runRegPath)) { New-Item -Path $runRegPath -Force | Out-Null }
        Set-ItemProperty -Path $runRegPath -Name "SurroundSplit" -Value "`"$hostExeTask`" --autostart" -Type String

        # Stage shared ASTER multi-workplace helper in ProgramData & start immediately across ALL active sessions
        Stop-SurroundSplitProcesses
        $sharedGuardDir = Join-Path $env:ProgramData "SurroundSplit"
        New-Item -ItemType Directory -Path $sharedGuardDir -Force | Out-Null
        Clear-UnusedStampedDlls -Dir $sharedGuardDir
        $sharedGuardExe = Join-Path $sharedGuardDir "SurroundSplitHost64.exe"
        if (Test-Path $sharedGuardExe) {
            Move-Item -Path $sharedGuardExe -Destination "$sharedGuardExe.old_$stamp" -Force -ErrorAction SilentlyContinue
        }
        Clear-UnusedStampedDlls -Dir $sharedGuardDir
        Copy-Item -Path (Join-Path $InstallDir "SurroundSplitHost64.exe") -Destination $sharedGuardExe -Force
        Copy-Item -Path $cfgDest -Destination (Join-Path $sharedGuardDir "config.ini") -Force
        & icacls.exe $sharedGuardDir /grant "Users:(OI)(CI)M" | Out-Null

        $guardExe       = Join-Path $sharedGuardDir "SurroundSplitHost64.exe"
        $guardAction    = New-ScheduledTaskAction -Execute $guardExe -Argument "--aster-monitor-guard" -WorkingDirectory $sharedGuardDir
        $guardTriggers  = @( (New-ScheduledTaskTrigger -AtLogOn) )
        try {
            $guardTriggers += (New-ScheduledTaskTrigger -Once -At (Get-Date) -RepetitionInterval (New-TimeSpan -Minutes 2))
        } catch {
            try {
                $guardTriggers += (New-ScheduledTaskTrigger -Once -At (Get-Date) -RepetitionInterval (New-TimeSpan -Minutes 2) -RepetitionDuration (New-TimeSpan -Days 30))
            } catch {}
        }
        $guardPrincipal = New-ScheduledTaskPrincipal -GroupId "S-1-5-32-545" -RunLevel Limited
        $guardSettings  = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable -ExecutionTimeLimit ([TimeSpan]::Zero) -MultipleInstances Parallel
        Register-ScheduledTask -TaskName "SurroundSplit_AsterGuard" -Action $guardAction -Trigger $guardTriggers -Principal $guardPrincipal -Settings $guardSettings -Force | Out-Null
    }

    $hostExe = Join-Path $InstallDir "SurroundSplitHost64.exe"
    if ($OpenGuiAfterInstall) {
        Start-Process -FilePath $hostExe -ArgumentList "--settings"
    } else {
        Start-Process -FilePath $hostExe
    }
    Start-Sleep -Milliseconds 450

    if (-not $NoAutoStart) {
        $sharedGuardDir = Join-Path $env:ProgramData "SurroundSplit"
        $guardExe       = Join-Path $sharedGuardDir "SurroundSplitHost64.exe"
        $curSid = (Get-Process -Id $PID).SessionId
        $seenUsers = @{}
        foreach ($exp in @(Get-CimInstance Win32_Process -Filter "Name = 'explorer.exe'" -ErrorAction SilentlyContinue)) {
            if ($exp.SessionId -ne $curSid -and $exp.SessionId -gt 0) {
                $own = Invoke-CimMethod -InputObject $exp -MethodName GetOwner -ErrorAction SilentlyContinue
                if ($own -and $own.User) {
                    $fullUser = if ($own.Domain) { "$($own.Domain)\$($own.User)" } else { $own.User }
                    if (-not $seenUsers.ContainsKey($fullUser)) {
                        $seenUsers[$fullUser] = $exp.SessionId
                        $perUserTask = "SurroundSplit_AsterGuard_S$($exp.SessionId)"
                        $uAct  = New-ScheduledTaskAction -Execute $guardExe -Argument "--aster-monitor-guard" -WorkingDirectory $sharedGuardDir
                        $uTrig = New-ScheduledTaskTrigger -AtLogOn -User $fullUser
                        $uSet  = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit ([TimeSpan]::Zero) -MultipleInstances Parallel
                        foreach ($rl in @("Limited", "Highest")) {
                            try {
                                $uPrin = New-ScheduledTaskPrincipal -UserId $fullUser -LogonType Interactive -RunLevel $rl
                                Register-ScheduledTask -TaskName $perUserTask -Action $uAct -Trigger $uTrig -Principal $uPrin -Settings $uSet -Force -ErrorAction Stop | Out-Null
                                Start-ScheduledTask -TaskName $perUserTask -ErrorAction Stop
                                Write-Host "[OK] Immediately launched ASTER Workplace Helper inside Session $($exp.SessionId) ($fullUser)." -ForegroundColor Green
                                break
                            } catch {}
                        }
                    }
                }
            }
        }
        Start-ScheduledTask -TaskName "SurroundSplit_AsterGuard" -ErrorAction SilentlyContinue
        Write-Host "[OK] Registered & started '$TaskName' (Session 1 WDDM Master) + 'SurroundSplit_AsterGuard'." -ForegroundColor Green
    }

    Start-Sleep -Milliseconds 450
    Show-Status
}

function Uninstall-SurroundSplit {
    Ensure-Admin -TargetAction "Uninstall"
    Write-Host "[*] Detaching live hooks & stopping SurroundSplit..." -ForegroundColor Cyan
    Stop-SurroundSplitProcesses

    $bakIni = Join-Path $InstallDir "taskbar_backup.ini"
    if ((Test-Path $bakIni) -and ((Get-IniValue $bakIni "BackedUp" "0") -eq "1")) {
        $origHover = [uint32](Get-IniValue $bakIni "OrigMouseHoverTime" "400")
        if ($origHover -lt 10 -or $origHover -gt 5000) { $origHover = 400 }
        $hasAnim = (Get-IniValue $bakIni "HasOrigTaskbarAnimations" "1") -eq "1"
        $origAnim = [int](Get-IniValue $bakIni "OrigTaskbarAnimations" "1")
        $hasExt = (Get-IniValue $bakIni "HasOrigExtendedUIHoverTime" "0") -eq "1"
        $origExt = [int](Get-IniValue $bakIni "OrigExtendedUIHoverTime" "400")
        $advKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced"
        if ($hasAnim) { Set-ItemProperty -Path $advKey -Name "TaskbarAnimations" -Value $origAnim -Type DWord -ErrorAction SilentlyContinue }
        else { Remove-ItemProperty -Path $advKey -Name "TaskbarAnimations" -ErrorAction SilentlyContinue }
        if ($hasExt) { Set-ItemProperty -Path $advKey -Name "ExtendedUIHoverTime" -Value $origExt -Type DWord -ErrorAction SilentlyContinue }
        else { Remove-ItemProperty -Path $advKey -Name "ExtendedUIHoverTime" -ErrorAction SilentlyContinue }
        Set-ItemProperty -Path "HKCU:\Control Panel\Mouse" -Name "MouseHoverTime" -Value "$origHover" -ErrorAction SilentlyContinue
    }

    Remove-ItemProperty -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run" -Name "SurroundSplit" -ErrorAction SilentlyContinue
    Unregister-ScheduledTask -TaskName $TaskName -Confirm:$false -ErrorAction SilentlyContinue
    Unregister-ScheduledTask -TaskName $LegacyTaskName -Confirm:$false -ErrorAction SilentlyContinue
    Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Unregister-ScheduledTask -Confirm:$false -ErrorAction SilentlyContinue
    Unregister-ScheduledTask -TaskName "SurroundSplit_AsterGuard" -Confirm:$false -ErrorAction SilentlyContinue
    Remove-Item -Path (Join-Path $env:ProgramData "SurroundSplit") -Recurse -Force -ErrorAction SilentlyContinue

    if ($RestoreNvSmartMaxOnUninstall) {
        Restore-NvSmartMax
    }

    if (Test-Path $InstallDir) {
        $stamp = [DateTime]::UtcNow.Ticks
        Get-ChildItem -Path $InstallDir -Filter "*.dll" -ErrorAction SilentlyContinue | ForEach-Object {
            Move-Item $_.FullName "$($_.FullName).old_$stamp" -Force -ErrorAction SilentlyContinue
        }
        Get-ChildItem -Path $InstallDir -Filter "*.exe" -ErrorAction SilentlyContinue | ForEach-Object {
            Move-Item $_.FullName "$($_.FullName).old_$stamp" -Force -ErrorAction SilentlyContinue
        }
        Remove-Item -Path $InstallDir -Recurse -Force -ErrorAction SilentlyContinue
    }
    Write-Host "[OK] SurroundSplit uninstalled cleanly." -ForegroundColor Green
}

function Show-Status {
    Write-Host ""
    Write-Host "=== SurroundSplit v2.5.8 Status ===" -ForegroundColor Cyan
    $procs = @(Get-Process -Name "SurroundSplitHost64", "SurroundSplitHost32" -ErrorAction SilentlyContinue)
    if ($procs.Count -gt 0) {
        foreach ($p in $procs) {
            Write-Host ("  Running Process : {0} (PID {1}, Session {2})" -f $p.ProcessName, $p.Id, $p.SessionId) -ForegroundColor Green
        }
    } else {
        Write-Host "  Running Process : Stopped" -ForegroundColor Yellow
    }

    $task = Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
    $asterSvc = Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard" -ErrorAction SilentlyContinue
    $runVal = (Get-ItemProperty -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run" -Name "SurroundSplit" -ErrorAction SilentlyContinue).SurroundSplit
    Write-Host ("  Auto-Start Task : {0}" -f ($(if ($task) { "$TaskName ($($task.State), Direct Native Exe)" } else { "Not registered" })))
    Write-Host ("  Explorer RunKey : {0}" -f ($(if ($runVal) { "Registered (--autostart -> Elevated Task)" } else { "Not set" })))
    Write-Host ("  ASTER Wake Svc  : {0}" -f ($(if ($asterSvc) { "SurroundSplit_AsterGuard ($($asterSvc.State))" } else { "Not registered" })))
    Write-Host ("  NVIDIA SmartMax : {0}" -f ($(if (Test-NvSmartMaxActive) { "ACTIVE (Confine Taskbar bug present)" } else { "Disabled (*.bak) - Spanned Taskbar unlocked" })))
    Write-Host ("  Install Folder  : {0}" -f $InstallDir)

    $cfgPath = Join-Path $InstallDir "config.ini"
    if (Test-Path $cfgPath) {
        Write-Host ("  Config Summary  : Enabled={0}, Grid={1}, Max={2}, FS={3}, ZeroSpill={4}, FastTaskbar={5} ({6}ms), SnapKeys={7}, BezelFix={8}, AsterWake={9}" -f `
            (Get-IniValue $cfgPath "Enabled" "1"),
            (Get-IniValue $cfgPath "GridColumns" "0"),
            (Get-IniValue $cfgPath "SplitMaximize" "1"),
            (Get-IniValue $cfgPath "SplitFullscreen" "1"),
            (Get-IniValue $cfgPath "ZeroSpillBorders" "1"),
            (Get-IniValue $cfgPath "FastTaskbar" "1"),
            (Get-IniValue $cfgPath "TaskbarAnimMs" "95"),
            (Get-IniValue $cfgPath "SnapHotkeys" "1"),
            (Get-IniValue $cfgPath "AutoFixBezelSpawns" "1"),
            (Get-IniValue $cfgPath "AsterMonitorWake" "1"))
    }
    Write-Host ""
}

function Open-SettingsGui {
    $hostExe = Join-Path $InstallDir "SurroundSplitHost64.exe"
    if (Test-Path $hostExe) {
        Start-Process -FilePath $hostExe -ArgumentList "--settings"
        Write-Host "[OK] Opened SurroundSplit v2.5.8 Settings Dashboard & Live Monitor Map." -ForegroundColor Green
        return $true
    }
    return $false
}

function Invoke-ConfigureMenu {
    if (Open-SettingsGui) { return }

    $cfgPath = Join-Path $InstallDir "config.ini"
    if (-not (Test-Path $cfgPath)) {
        New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
        $def = Join-Path $ScriptRoot "config.default.ini"
        if (Test-Path $def) { Copy-Item $def $cfgPath -Force }
    }

    while ($true) {
        $en   = Get-IniValue $cfgPath "Enabled" "1"
        $grid = Get-IniValue $cfgPath "GridColumns" "0"
        $smax = Get-IniValue $cfgPath "SplitMaximize" "1"
        $sfs  = Get-IniValue $cfgPath "SplitFullscreen" "1"
        $zsp  = Get-IniValue $cfgPath "ZeroSpillBorders" "1"
        $bfx  = Get-IniValue $cfgPath "AutoFixBezelSpawns" "1"
        $ftb  = Get-IniValue $cfgPath "FastTaskbar" "1"
        $smod = Get-IniValue $cfgPath "SpanModifier" "1"
        $mhk  = Get-IniValue $cfgPath "MoveMonitorHotkeys" "1"
        $shk  = Get-IniValue $cfgPath "SnapHotkeys" "1"
        $tray = Get-IniValue $cfgPath "TrayIcon" "1"
        $auto = Get-IniValue $cfgPath "AutoPatchNvSmartMax" "1"
        $excl = Get-IniValue $cfgPath "ExcludedProcesses" ""

        $gridLabel = switch ($grid) { "2" { "Force 1x2" } "3" { "Force 1x3" } "4" { "Force 1x4" } default { "Auto-Detect (1x2/1x3/1x4)" } }
        $modLabel  = switch ($smod) { "1" { "Shift" } "2" { "Ctrl" } "3" { "Alt" } default { "Disabled" } }

        Write-Host ""
        Write-Host "=== SurroundSplit v2.5.8 Configuration ($cfgPath) ===" -ForegroundColor Cyan
        Write-Host "  [1] Master Enabled                         : $(if ($en -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [2] Surround Grid Layout                   : $gridLabel"
        Write-Host "  [3] Single-Monitor Maximize (WS_MAXIMIZE)  : $(if ($smax -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [4] Single-Monitor Fullscreen & F11        : $(if ($sfs -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [5] Zero-Spill Seamless Borders            : $(if ($zsp -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [6] Auto-Center Bezel-Split Popups         : $(if ($bfx -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [7] Instant Auto-Hide Taskbar (Zero Delay) : $(if ($ftb -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [8] Multi-Monitor Span Modifier Key        : $modLabel (+ Shift+F11 / Win+Alt+S)"
        Write-Host "  [9] Monitor Hop & Power Hotkeys            : $(if ($mhk -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [T] Half & Quarter Tiling Hotkeys          : $(if ($shk -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [I] System Tray Icon                       : $(if ($tray -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [A] Auto-Disable nvsmartmax After Updates  : $(if ($auto -eq '1') {'ON'} else {'OFF'})"
        Write-Host "  [E] Excluded Processes (e.g. racing sims)  : $(if ($excl) {$excl} else {'(none)'})"
        Write-Host "  [Q] Save & Apply Live"
        $choice = (Read-Host "Select option to toggle/edit").Trim().ToUpper()

        switch ($choice) {
            "1" { Set-IniValue $cfgPath "Enabled" ($(if ($en -eq '1') {'0'} else {'1'})) }
            "2" { Set-IniValue $cfgPath "GridColumns" ($(switch ($grid) { "0" {"2"} "2" {"3"} "3" {"4"} default {"0"} })) }
            "3" { Set-IniValue $cfgPath "SplitMaximize" ($(if ($smax -eq '1') {'0'} else {'1'})) }
            "4" { Set-IniValue $cfgPath "SplitFullscreen" ($(if ($sfs -eq '1') {'0'} else {'1'})) }
            "5" { Set-IniValue $cfgPath "ZeroSpillBorders" ($(if ($zsp -eq '1') {'0'} else {'1'})) }
            "6" { Set-IniValue $cfgPath "AutoFixBezelSpawns" ($(if ($bfx -eq '1') {'0'} else {'1'})) }
            "7" { Set-IniValue $cfgPath "FastTaskbar" ($(if ($ftb -eq '1') {'0'} else {'1'})) }
            "8" { Set-IniValue $cfgPath "SpanModifier" ($(switch ($smod) { "1" {"2"} "2" {"3"} "3" {"0"} default {"1"} })) }
            "9" { Set-IniValue $cfgPath "MoveMonitorHotkeys" ($(if ($mhk -eq '1') {'0'} else {'1'})) }
            "T" { Set-IniValue $cfgPath "SnapHotkeys" ($(if ($shk -eq '1') {'0'} else {'1'})) }
            "I" { Set-IniValue $cfgPath "TrayIcon" ($(if ($tray -eq '1') {'0'} else {'1'})) }
            "A" { Set-IniValue $cfgPath "AutoPatchNvSmartMax" ($(if ($auto -eq '1') {'0'} else {'1'})) }
            "E" {
                $newExcl = Read-Host "Enter comma-separated .exe names to exclude (blank to clear)"
                Set-IniValue $cfgPath "ExcludedProcesses" $newExcl.Trim()
            }
            "Q" {
                Send-ReloadBroadcast
                Write-Host "[OK] Configuration saved and applied live." -ForegroundColor Green
                return
            }
        }
    }
}

switch ($Action) {
    "Install"           { Install-SurroundSplit }
    "Uninstall"         { Uninstall-SurroundSplit }
    "DisableNvSmartMax" { Disable-NvSmartMax }
    "RestoreNvSmartMax" { Restore-NvSmartMax }
    "BuildOnly"         { Build-SurroundSplitBinaries -OutDir (Join-Path $ScriptRoot "bin") }
    "Status"            { Show-Status }
    "Configure"         { Invoke-ConfigureMenu }
    "Gui"               { if (-not (Open-SettingsGui)) { throw "SurroundSplit is not installed at '$InstallDir'. Run Install first." } }
    "Stop"              { Stop-SurroundSplitProcesses; Show-Status }
    "Start" {
        Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Enable-ScheduledTask -ErrorAction SilentlyContinue | Out-Null
        Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Start-ScheduledTask -ErrorAction SilentlyContinue
        $exe = Join-Path $InstallDir "SurroundSplitHost64.exe"
        if (-not (Test-Path $exe)) { throw "SurroundSplit is not installed at '$InstallDir'. Run Install first." }
        Start-Process -FilePath $exe
        Start-Sleep -Milliseconds 400
        Show-Status
    }
    "Restart" {
        Stop-SurroundSplitProcesses
        Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Enable-ScheduledTask -ErrorAction SilentlyContinue | Out-Null
        Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Start-ScheduledTask -ErrorAction SilentlyContinue
        $exe = Join-Path $InstallDir "SurroundSplitHost64.exe"
        if (-not (Test-Path $exe)) { throw "SurroundSplit is not installed at '$InstallDir'. Run Install first." }
        Start-Process -FilePath $exe
        Start-Sleep -Milliseconds 400
        Show-Status
    }
    "LogonStart" {
        Clear-UnusedStampedDlls -Dir $InstallDir
        $lockedRemaining = @(Get-ChildItem -Path $InstallDir -Filter "*.old_*" -ErrorAction SilentlyContinue) +
                           @(Get-ChildItem -Path $InstallDir -Filter "SurroundSplit64_*.dll" -ErrorAction SilentlyContinue) +
                           @(Get-ChildItem -Path $InstallDir -Filter "SurroundSplit32_*.dll" -ErrorAction SilentlyContinue)
        $stPath = Join-Path $InstallDir "state.ini"
        if (($lockedRemaining.Count -eq 0) -and (Test-Path $stPath)) {
            $k32s = 'using System; using System.Runtime.InteropServices; public static class SSMIniL { [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] public static extern bool WritePrivateProfileString(string a, string k, string v, string f); }'
            if (-not ("SSMIniL" -as [type])) { Add-Type -TypeDefinition $k32s -ErrorAction SilentlyContinue | Out-Null }
            [SSMIniL]::WritePrivateProfileString("Internal", "ActiveDll64", $null, $stPath) | Out-Null
            [SSMIniL]::WritePrivateProfileString("Internal", "ActiveDll32", $null, $stPath) | Out-Null
        }
        $cfgPath = Join-Path $InstallDir "config.ini"
        if ((Get-IniValue $cfgPath "AutoPatchNvSmartMax" "1") -eq "1") {
            if ((Test-IsAdmin) -and (Test-NvSmartMaxActive)) {
                Disable-NvSmartMax -Quiet
            }
        }
        Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Enable-ScheduledTask -ErrorAction SilentlyContinue | Out-Null
        Get-ScheduledTask -TaskName "SurroundSplit_AsterGuard*" -ErrorAction SilentlyContinue | Start-ScheduledTask -ErrorAction SilentlyContinue
        $exe = Join-Path $InstallDir "SurroundSplitHost64.exe"
        if (Test-Path $exe) { Start-Process -FilePath $exe }
    }
    "Menu" {
        while ($true) {
            Show-Status
            Write-Host "=== SurroundSplit v2.5.8 Manager ===" -ForegroundColor Cyan
            Write-Host "  [1] Install / Update SurroundSplit v2.5.8 (Disable nvsmartmax + Build/Install + Auto-Start)"
            Write-Host "  [2] Open Settings Dashboard & Live Monitor Map"
            Write-Host "  [3] Start / Restart SurroundSplit"
            Write-Host "  [4] Stop SurroundSplit"
            Write-Host "  [5] Disable NVIDIA nvsmartmax Only (Unlock Spanned Taskbar)"
            Write-Host "  [6] Restore Stock NVIDIA nvsmartmax"
            Write-Host "  [7] Uninstall SurroundSplit"
            Write-Host "  [Q] Quit"
            $sel = (Read-Host "Choose an action").Trim().ToUpper()
            switch ($sel) {
                "1" { Install-SurroundSplit; break }
                "2" { Invoke-ConfigureMenu }
                "3" {
                    Stop-SurroundSplitProcesses
                    $exe = Join-Path $InstallDir "SurroundSplitHost64.exe"
                    if (Test-Path $exe) { Start-Process -FilePath $exe; Start-Sleep -Milliseconds 400 }
                    else { Write-Host "[!] Not installed yet. Choose [1] first." -ForegroundColor Yellow }
                }
                "4" { Stop-SurroundSplitProcesses }
                "5" { Disable-NvSmartMax }
                "6" { Restore-NvSmartMax }
                "7" {
                    $rest = (Read-Host "Also restore stock NVIDIA nvsmartmax DLLs? (y/N)").Trim().ToUpper()
                    if ($rest -eq "Y") { $RestoreNvSmartMaxOnUninstall = $true }
                    Uninstall-SurroundSplit
                    break
                }
                "Q" { exit }
            }
        }
    }
}
