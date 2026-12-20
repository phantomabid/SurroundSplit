; SurroundSplit Configuration
; Saved at %LOCALAPPDATA%\SurroundSplit\config.ini when installed (or next to SurroundSplitHost64.exe in portable mode).
; Edit via the System Tray menu ("Edit config.ini..." -> "Reload Config") or SurroundSplit.ps1 -Action Configure.

[General]
; Master switch (1 = active, 0 = paused/passthrough)
Enabled=1

; Surround horizontal grid columns:
;   0 = Auto-detect (aspect >= 4.5 -> 1x3 triple monitor; aspect >= 2.0 -> 1x2 dual monitor)
;   2 = Force 1x2 (2 monitors in Surround)
;   3 = Force 1x3 (3 monitors in Surround)
GridColumns=0

; Minimum horizontal pixel width required to treat a display as an NVIDIA Surround span
MinSurroundWidth=3000

; True single-monitor WS_MAXIMIZE (1 = maximize to one physical monitor with zero flash, 0 = span Surround)
SplitMaximize=1

; Single-monitor YouTube Fullscreen & F11 (1 = virtualize monitor APIs + clamp F11 to one monitor, 0 = span Surround)
SplitFullscreen=1

; Zero-spill DWM edges (1 = eliminate ~8-10px WS_THICKFRAME border overhang across monitor seams & hide Win11 1px stroke)
ZeroSpillBorders=1

; Hold modifier key while clicking Maximize or YouTube Fullscreen to span across all Surround monitors:
;   0 = Disabled
;   1 = Shift (default)
;   2 = Ctrl
;   3 = Alt
SpanModifier=1

; Global hotkey to enter spanned F11 fullscreen OR toggle a live fullscreen video/app between 1 monitor and all Surround monitors:
;   Modifier bitmask: 0 = Disabled, 1 = Alt, 2 = Ctrl, 4 = Shift (default), 8 = Win (add values to combine, e.g. 6 = Ctrl+Shift)
;   Virtual-key code: 122 = F11 (0x7A)
SpanHotkeyModifiers=4
SpanHotkeyVk=122

; Enable Ctrl+Alt+Left and Ctrl+Alt+Right hotkeys to hop floating, maximized, or fullscreen windows across Surround monitors (1 = on, 0 = off)
MoveMonitorHotkeys=1

; Show SurroundSplit icon and live toggle menu in the Windows system tray (1 = show, 0 = headless background mode)
TrayIcon=1

; Automatically check and re-disable NVIDIA nvsmartmax DLLs at Windows sign-in after GPU driver updates (1 = on, 0 = off)
AutoPatchNvSmartMax=1

; Comma-separated list of extra process names (.exe) that should always see the unsplit full Surround resolution
; (Useful for sim-racing / flight-sim titles, e.g. acs.exe,iracing.exe,FlightSimulator.exe)
ExcludedProcesses=
