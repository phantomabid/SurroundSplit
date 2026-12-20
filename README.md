# SurroundSplit

**Spanned Windows 11/10 Taskbar + Zero-Spill Per-Monitor Maximize & Fullscreen for NVIDIA Surround (`1x2` & `1x3`).**

NVIDIA Surround combines two (`1x2`, e.g. `3840x1080` / `5120x1440`) or three (`1x3`, e.g. `5760x1080` / `7680x1440`) monitors into a single virtual display, which introduces five longstanding desktop problems on Windows 10 and Windows 11:

1. **Forced `"Confine taskbar to single display"`**: Connecting an additional non-Surround monitor forces NVIDIA's `"Confine taskbar to single display"` setting back on immediately whenever unchecked.
2. **Broken Windows 11 DWM Borders & Duplicate `- □ X` Buttons**: NVIDIA's legacy `nvsmartmax64.dll` (dating from Windows 7/8) leaves visible outer frame strokes and duplicate Win32 Minimize/Maximize/Close buttons on modern custom-titlebar apps.
3. **YouTube Fullscreen & `F11` Span Across Bezels**: Video fullscreen (`F` / `⛶`) and `F11` stretch across every Surround monitor right over the center monitor bezels.
4. **Out-of-Process Window Managers Flash & Strip True `WS_MAXIMIZE`**: External `SetWinEventHook` resizers flash across all monitors for a frame and restore windows into floating rectangles instead of real `WS_MAXIMIZE` (breaking top-pixel browser tab clicks and leaving resize edges unlocked).
5. **10px `WS_THICKFRAME` Seam Overhang**: Because DWM sees one continuous Surround surface, Windows 11's `8–10px` resize border spills onto the neighboring monitor when maximized.

**SurroundSplit** fixes all five simultaneously using a zero-dependency native C++ (`x64` + `x86`) in-process hook with a live system tray menu.

## Key Features

- **Permanently Spanned Taskbar**: Safely disables NVIDIA's legacy `nvsmartmax` binaries in `DriverStore` (and automatically re-applies after GPU driver updates at sign-in) while keeping `explorer.exe`'s taskbar untouched across the full Surround width.
- **True Zero-Flash Single-Monitor `WS_MAXIMIZE`**: Subclasses `WndProc` (`SetWindowSubclass`) in-process to intercept `WM_GETMINMAXINFO` and `WM_WINDOWPOSCHANGING` before the Windows kernel moves or renders a single frame—preserving native `WS_MAXIMIZE`, the Restore (`❐`) button, locked edges, and top-edge tab clicking.
- **Zero-Spill Bezel Seams**: Trims horizontal `WS_THICKFRAME` overhang to `0px` across monitor seams (`WM_NCCALCSIZE` compensation + `DWMWA_BORDER_COLOR = DWMWA_COLOR_NONE`), eliminating the `8–10px` border bleed onto adjacent monitors.
- **Single-Monitor YouTube Fullscreen & `F11`**: Virtualizes `user32.dll` / `shcore.dll` monitor APIs (`EnumDisplayMonitors`, `GetMonitorInfoW/A`, `MonitorFromWindow/Rect/Point`, `GetSystemMetrics`, `GetDpiForMonitor`) inside GUI apps into independent virtual displays (`1x2` or `1x3` auto-detected) so Chromium, Firefox, Electron, and Win32 apps fullscreen cleanly onto one monitor.
- **On-Demand Full-Surround Span (`Shift` & `Shift + F11`)**:
  - **`Shift` + click Maximize (`□`)**: Maximizes across all Surround monitors.
  - **`Shift` + click Fullscreen (`⛶`)**: Enters video/app fullscreen across all Surround monitors.
  - **`Shift + F11`**: Enters spanned `F11` fullscreen, **or** toggles an already-fullscreen window (including YouTube `F` fullscreen) live between **1 monitor** and **all Surround monitors**.
  - **`Ctrl + Alt + Left / Right`**: Hops floating, maximized, or fullscreen windows across Surround monitor columns.
- **System Tray Menu & Live Hot-Reload**: Toggle any feature, switch `1x2`/`1x3` grid modes, exclude specific `.exe` games/sims, or detach cleanly on the fly without restarting open apps.

## Quick Start

### Option A — Pre-Compiled Release ZIP (No Compiler Needed)

1. Download **`SurroundSplit-Win64.zip`** from **Releases** and extract it anywhere.
2. Double-click **`Install.bat`** (or run `.\SurroundSplit.ps1 -Action Install` in PowerShell).
3. Restart any already-open browser once so its display cache picks up the virtual monitor table.

### Option B — Build & Install From Source

Requires **Visual Studio 2019 / 2022 / 18** (or **Visual Studio Build Tools**) with the **Desktop development with C++** workload (x64 & x86 MSVC).

```powershell
# Clone this repository, then run:
cd SurroundSplit
.\SurroundSplit.ps1 -Action Install
```

Running `.\SurroundSplit.ps1` with no arguments opens the interactive manager TUI.

## Configuration (`config.ini` & System Tray)

Right-click the **SurroundSplit** icon in your Windows system tray (or run `Configure.bat` / `.\SurroundSplit.ps1 -Action Configure`) to toggle options live. Settings are stored at `%LOCALAPPDATA%\SurroundSplit\config.ini`:

| Key | Values | Default | Description |
| :--- | :--- | :--- | :--- |
| `Enabled` | `0`, `1` | `1` | Master enable/pause toggle (double-click tray icon to toggle) |
| `GridColumns` | `0`, `2`, `3` | `0` | `0` = Auto (`1x2` vs `1x3` by aspect ratio), `2` = Force `1x2`, `3` = Force `1x3` |
| `MinSurroundWidth` | Pixels | `3000` | Minimum horizontal resolution treated as an NVIDIA Surround span |
| `SplitMaximize` | `0`, `1` | `1` | Maximize windows to a single physical monitor (`WS_MAXIMIZE`) |
| `SplitFullscreen` | `0`, `1` | `1` | Constrain YouTube fullscreen & `F11` to a single monitor |
| `ZeroSpillBorders` | `0`, `1` | `1` | Remove `8–10px` horizontal seam overhang and 1px Win11 DWM border when maximized |
| `SpanModifier` | `0..3` | `1` | Hold while clicking Maximize / Fullscreen to span Surround (`1=Shift`, `2=Ctrl`, `3=Alt`, `0=Off`) |
| `SpanHotkeyModifiers` | Bitmask | `4` | Global fullscreen span toggle modifier (`1=Alt`, `2=Ctrl`, `4=Shift`, `8=Win`, `0=Off`) |
| `SpanHotkeyVk` | VK code | `122` | Virtual-key code for span toggle (`122` = `VK_F11`) |
| `MoveMonitorHotkeys` | `0`, `1` | `1` | Enable `Ctrl+Alt+Left` / `Ctrl+Alt+Right` to move windows across Surround columns |
| `TrayIcon` | `0`, `1` | `1` | Show system tray icon (`0` for headless background daemon) |
| `AutoPatchNvSmartMax` | `0`, `1` | `1` | Automatically re-disable `nvsmartmax` at sign-in after NVIDIA driver updates |
| `ExcludedProcesses` | CSV `.exe` | *(empty)* | Processes that always see full Surround resolution (e.g. `acs.exe,FlightSimulator.exe`) |

## CLI Reference (`SurroundSplit.ps1`)

| Command | Action |
| :--- | :--- |
| `.\SurroundSplit.ps1` | Open interactive manager menu |
| `.\SurroundSplit.ps1 -Action Install` | Disable `nvsmartmax`, build/install `x64`+`x86` hooks, register logon task, and start |
| `.\SurroundSplit.ps1 -Action Install -SkipNvSmartMaxPatch` | Install SurroundSplit without modifying NVIDIA `DriverStore` files |
| `.\SurroundSplit.ps1 -Action Configure` | Open interactive `config.ini` editor and hot-reload live |
| `.\SurroundSplit.ps1 -Action Status` | Print running process IDs, task state, `nvsmartmax` status, and active config |
| `.\SurroundSplit.ps1 -Action Restart` | Cleanly detach and reload hooks across all open windows |
| `.\SurroundSplit.ps1 -Action DisableNvSmartMax` | Disable NVIDIA `nvsmartmax*.dll` / `*.exe` (`-> *.bak`) to unlock spanned taskbar |
| `.\SurroundSplit.ps1 -Action RestoreNvSmartMax` | Restore stock NVIDIA `nvsmartmax` binaries |
| `.\SurroundSplit.ps1 -Action BuildOnly` | Compile `x64` and `x86` binaries into `.in\` without installing |
| `.\SurroundSplit.ps1 -Action Uninstall -RestoreNvSmartMaxOnUninstall` | Unhook live windows, remove scheduled task & files, and restore stock `nvsmartmax` |

## Safety & Anti-Cheat Compatibility

SurroundSplit automatically skips Windows core/shell/overlay processes (`dwm.exe`, `csrss.exe`, `SnippingTool.exe`, `ScreenClippingHost.exe`, `NVIDIA Overlay.exe`, `aster.exe`, Wallpaper Engine) as well as kernel/user anti-cheat launchers (`EasyAntiCheat`, `BattlEye`, `Vanguard`), and cleanly unpatches IAT entries and window subclasses whenever exited or updated.

## License

Released under the MIT License. See `LICENSE` for details.
