# SurroundSplit

[![Latest Release](https://img.shields.io/github/v/release/phantomabid/SurroundSplit?color=00b4ff&label=Release)](https://github.com/phantomabid/SurroundSplit/releases/latest)
[![Build Status](https://img.shields.io/github/actions/workflow/status/phantomabid/SurroundSplit/release.yml?branch=main&label=MSVC%20x64%2Fx86%20Build)](https://github.com/phantomabid/SurroundSplit/actions)
[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011-0078D4)](https://github.com/phantomabid/SurroundSplit)
[![License: MIT](https://img.shields.io/badge/License-MIT-2ea44f)](LICENSE)

**Spanned Windows Taskbar + Zero-Spill Per-Monitor Maximize, YouTube/`F11` Fullscreen, Zero-Conflict Native Windows 11 Snap Integration, Quarter Tiling & Native Settings Dashboard for NVIDIA Surround on Windows 10 & 11.**

<p align="center">
  <img src="screenshot-dashboard.png" alt="SurroundSplit v2.0.1 Settings & Multi-Monitor Dashboard" width="700">
</p>

NVIDIA Surround combines two, three, or four physical displays into a single GPU-level virtual desktop (`3840×1080`, `5760×1080`, `7680×1440`, etc.)—ideal for spanning your wallpaper and taskbar or bypassing multiseat single-GPU display limits (such as **ibik ASTER** 3-monitor setups). Out of the box, however, NVIDIA Surround creates five painful desktop problems:

1. **Forced Single-Display Taskbar Bug**: Connecting an extra non-Surround monitor forces NVIDIA's `"Confine taskbar to single display"` lock on via `nvsmartmax64.dll` and refuses to let you uncheck it.
2. **Maximizing Spans Across Every Monitor**: Clicking Maximize stretches windows across `3840px` / `5760px` instead of maximizing onto the single physical monitor you are working on.
3. **10-Pixel Border Overhang Across Bezels**: Naive window-resizing scripts leak `8–10px` of `WS_THICKFRAME` border onto the adjacent monitor or draw duplicate titlebar buttons.
4. **YouTube Fullscreen & `F11` Span All Monitors**: Browsers query `MonitorFromWindow` / `GetMonitorInfoW`, so fullscreen video stretches right across physical monitor bezels.
5. **Bezel-Sliced Popups & Spanned Top-Edge Maximize**: New dialogs/installers spawn sliced right down the middle of two monitors, and dragging a window to the top edge maximizes across all monitors instead of the monitor under your cursor.

**SurroundSplit** fixes all five natively in **~250 KB of zero-dependency Win32 C++ (`x64` + `x86`)**.

---

## Key Features

- **Permanently Spanned Taskbar + Driver-Update Self-Heal**: Disables NVIDIA's buggy `nvsmartmax*.dll` / `nvsmartmaxapp*.exe` binaries in DriverStore so your Windows 10/11 taskbar spans cleanly across your Surround monitors—and automatically re-applies at sign-in after GPU driver updates.
- **Native Win32 Settings Dashboard & Live Monitor Map**: Double-click the SurroundSplit tray icon (or run `Configure.bat`) to inspect a real-time GDI diagram of all connected displays, virtual Surround columns, taskbar health, and live toggles—no external runtimes or Notepad edits required.
- **True Single-Monitor `WS_MAXIMIZE` with Zero Flash & Zero Bezel Spill**: Subclasses `WM_GETMINMAXINFO`, `WM_WINDOWPOSCHANGING`, and `WM_NCCALCSIZE` in-process so windows maximize instantaneously onto **one physical monitor** with native `❐` Restore state, top-edge tab clicking, zero `10px` border bleed across seams, and `1px` Auto-Hide Taskbar wake support.
- **Single-Monitor YouTube Fullscreen & `F11`**: Virtualizes `user32.dll` and `shcore.dll` monitor APIs inside GUI apps (leaving `explorer.exe`'s desktop and taskbar untouched) so YouTube `⛶` and `F11` fill one physical monitor cleanly.
- **100% Pure Native Windows 11 Snap (Zero Custom Drag-Snap Overlay)**: Contains zero custom drag-snap or preview overlay code so Windows 11's built-in Snap Layouts (`Win + Z` / maximize hover), Top Snap Bar, Snap Assist, Snap Groups, and Joint Resize run 100% natively, while native Top-Edge Drag-to-Maximize automatically clamps to the exact physical monitor under your cursor and `IsWindowArranged` windows are protected on Auto-Hide Taskbar setups.
- **Instant Responsive Auto-Hide Taskbar + Configurable VSync Slide Speed (`TaskbarAnimMs`)**: Eliminates Windows 11's `400 ms` auto-hide edge-hover delay and drives both `taskbar.dll` `TrayUI::SlideWindow` (upgraded from choppy `Sleep(20)` to `DwmFlush()` full-refresh VSync with cubic easing) and all Windows 11 `22H2–26H2` `Taskbar.View.dll` DWM `IKeyFrameAnimation` expand/collapse paths at your exact `TaskbarAnimMs` preset (`1 ms` Instant, `55 ms` Ultra-Fast, `95 ms` Fast default, `155 ms` Medium-Fast, or `250 ms` VSync Smooth), with `GetWindowRgnBox` anti-buried wake recovery and 100% reversible OS settings (`taskbar_backup.ini`).
- **ibik ASTER Hotplug Monitor Wake (`60.000 Hz` WDDM Link Handshake → Exact Rational High-Hz Restore)**: Solves the ibik ASTER multiseat bug where unplugging and replugging a high-refresh-rate (`> 60 Hz`) secondary workplace monitor fails cold HBR2 DisplayPort/HDMI link training and stays black. Polls WDDM `QDC_ALL_PATHS` `targetAvailable` in `< 0.2 ms` (zero `dxva2.dll` AUX stalls and zero `CDS_RESET` path teardowns, keeping `Ctrl + Shift + Win + B` intact), executes Windows 11's virtual-mode-aware `0x52 / 0x280A0` non-overlapping `SetDisplayConfig` handshake from Elevated Session 1 (with automatic 2-path reactivation if a target was deactivated), holds `60.000 Hz` undisturbed for `3.9 s` until the panel scaler and backlight lock completely, and restores your exact rational high refresh rate (`239.999 Hz`, `180 Hz`, `165 Hz`, `144 Hz`, `120 Hz`) while repainting Workplace 2's DWM surface (also triggerable anytime via **`Win + Alt + R`** or **Wake 3rd Monitor**).
- **Dual-Layer UAC-Free Auto-Start**: Launches native `SurroundSplitHost64.exe` directly at sign-in via a multi-trigger Scheduled Task (`StartWhenAvailable`) paired with a silent `HKCU\...\Run` (`--autostart`) bootstrapper so SurroundSplit starts reliably across cold boots, Fast Startup, and ibik ASTER multiseat delayed logons.
- **Auto-Center Bezel-Split Popups**: Automatically detects newly opened apps, installers, and dialogs that spawn straddling a physical monitor seam and glides them onto your cursor's physical monitor on first show.
- **1×2, 1×3 & 1×4 Surround Grids + Bezel Compensation (`BezelGapPx`)**: Auto-detects dual, triple, and quad Surround layouts and supports NVIDIA Bezel-Corrected resolutions.
- **Sign-Out Safe Pinned Hook + Zero-Restart Live Upgrades**: Pins hook modules (`GET_MODULE_HANDLE_EX_FLAG_PIN`) with late shutdown ordering (`0x100`) so Windows Sign-Out/Restart never faults, while `state.ini` hot-swaps upgraded DLLs into already-open apps without signing out.

---

## Keyboard & Mouse Shortcuts

| Action | Shortcut / Gesture |
| :--- | :--- |
| **Maximize to 1 physical monitor** | Click **Maximize**, double-click titlebar, drag to top edge, or **`Ctrl + Alt + Up`** |
| **Span Maximize across all Surround monitors** | Hold **`Shift` + click Maximize** (or press **`Win + Alt + S`**) |
| **YouTube / Browser Fullscreen on 1 monitor** | Click **`⛶` Fullscreen** or press **`F11`** |
| **Span Fullscreen across all Surround monitors** | Hold **`Shift` + click `⛶`**, press **`Shift + F11`**, or press **`Win + Alt + S`** |
| **Live toggle active window 1-monitor ↔ all-monitor** | **`Win + Alt + S`** (Maximize & Fullscreen) or **`Shift + F11`** (Fullscreen) |
| **Tile Left / Right Half of current physical monitor** | **`Ctrl + Alt + Shift + Left / Right`** *(press again to hop halves)* |
| **Quarter-Tile (`2×2` corner) or Top / Bottom Half** | **`Ctrl + Alt + Shift + Up / Down`** |
| **Restore snapped/maximized window (or Minimize)** | **`Ctrl + Alt + Down`** |
| **Hop window to previous / next physical monitor** | **`Ctrl + Alt + Left`** / **`Ctrl + Alt + Right`** |
| **Center window on current physical monitor** | **`Win + Alt + C`** |
| **Pin / unpin Always-on-Top (cyan accent border)** | **`Win + Alt + T`** |
| **Wake / revive hotplugged non-Surround monitor (ASTER)** | **`Win + Alt + R`** (or **Wake 3rd Monitor** in Tray / Dashboard) |
| **Gather off-screen or bezel-stranded windows** | **`Win + Alt + Home`** (or **Gather Stranded** in Tray / Dashboard) |
| **Open Settings Dashboard & Monitor Map** | **Double-click System Tray icon** (or right-click → **Settings Dashboard...**) |

---

## Quick Install

### Option A — One-Line PowerShell Install / Upgrade (Admin, Pre-Compiled)
Run in **Windows PowerShell 5.1 or PowerShell 7 (Run as Administrator)**:

```powershell
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; $z="$env:TEMP\SurroundSplit-Win64.zip"; $d="$env:TEMP\SurroundSplit_Release"; Remove-Item $z,$d -Recurse -Force -ErrorAction SilentlyContinue; Invoke-WebRequest "https://github.com/phantomabid/SurroundSplit/releases/latest/download/SurroundSplit-Win64.zip" -OutFile $z -UseBasicParsing; Expand-Archive $z -DestinationPath $d -Force; & "$d\SurroundSplit.ps1" -Action Install
```

Or manually download **`SurroundSplit-Win64.zip`** from [**Releases**](https://github.com/phantomabid/SurroundSplit/releases/latest), extract it, and right-click **`Install.bat`** → **Run as administrator**.

### Option B — Build from Source Automatically
If you have **Visual Studio 2019 / 2022 / 18** (with *Desktop development with C++* `x64` & `x86` tools), `SurroundSplit.ps1` auto-detects `cl.exe` and compiles all 4 native binaries (`SurroundSplit64.dll`, `SurroundSplitHost64.exe`, `SurroundSplit32.dll`, `SurroundSplitHost32.exe`):

```powershell
git clone https://github.com/phantomabid/SurroundSplit.git
cd SurroundSplit
.\SurroundSplit.ps1 -Action Install
```

---

## CLI & Management Commands

```powershell
.\SurroundSplit.ps1 -Action Gui               # Open the native Win32 Settings Dashboard & Monitor Map
.\SurroundSplit.ps1 -Action Status            # Check running PIDs, Scheduled Task & nvsmartmax status
.\SurroundSplit.ps1 -Action Restart           # Reload binaries live
.\SurroundSplit.ps1 -Action Stop              # Detach hooks cleanly
.\SurroundSplit.ps1 -Action DisableNvSmartMax # Unlock spanned Surround taskbar only
.\SurroundSplit.ps1 -Action RestoreNvSmartMax # Restore stock NVIDIA nvsmartmax DLLs
.\SurroundSplit.ps1 -Action Uninstall         # Detach hooks, remove task & uninstall cleanly
```

## Anti-Cheat & Game Safety
SurroundSplit only hooks standard Win32 user-mode window messages (`WH_CALLWNDPROC`) and display-info APIs—it never touches DirectX/Vulkan/OpenGL swapchains or kernel drivers. Protected titles and launchers (`EasyAntiCheat`, `BattlEye`, `Vanguard`, `dwm.exe`, `svchost.exe`, `ctfmon.exe`, `aster.exe`, etc.) are automatically bypassed, and you can add full-Surround sim-racing or flight-sim `.exe` names under **Excluded Apps** in the Settings Dashboard.

## License
MIT License.
