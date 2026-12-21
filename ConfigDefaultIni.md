; SurroundSplit v2.0 Configuration
; Saved at %LOCALAPPDATA%\SurroundSplit\config.ini when installed (or next to SurroundSplitHost64.exe in portable mode).
; Edit visually via the System Tray ("Settings Dashboard & Monitor Map...") or double-clicking the SurroundSplit tray icon.

[General]
; Master switch (1 = active, 0 = paused/passthrough)
Enabled=1

; Surround horizontal grid columns:
;   0 = Auto-detect (aspect >= 6.2 -> 1x4; aspect >= 4.5 -> 1x3; aspect >= 2.0 -> 1x2)
;   2 = Force 1x2 (2 monitors in Surround)
;   3 = Force 1x3 (3 monitors in Surround)
;   4 = Force 1x4 (4 monitors in Surround)
GridColumns=0

; Minimum horizontal pixel width required to treat a display as an NVIDIA Surround span
MinSurroundWidth=3000

; Optional bezel-correction gap in pixels between physical monitors (for NVIDIA Bezel-Corrected Surround resolutions)
BezelGapPx=0

; True single-monitor WS_MAXIMIZE (1 = maximize to one physical monitor with zero flash + auto-hide taskbar wake margin)
SplitMaximize=1

; Single-monitor YouTube Fullscreen & F11 (1 = virtualize monitor APIs + clamp F11 to one monitor, 0 = span Surround)
SplitFullscreen=1

; Zero-spill DWM edges (1 = eliminate ~8-10px WS_THICKFRAME border overhang & Win11 1px stroke across monitor seams)
ZeroSpillBorders=1

; Auto-rescue newly opened popups, installers & apps that spawn sliced across a physical monitor bezel seam (1 = on, 0 = off)
AutoFixBezelSpawns=1

; Live translucent Windows 11 Aero-Snap preview & mouse drag-snap at inner bezel seams, monitor edges & corners (1 = on, 0 = off)
SeamDragSnap=1

; Hold modifier key while clicking Maximize, YouTube Fullscreen, or dragging across seams:
;   0 = Disabled
;   1 = Shift (default)
;   2 = Ctrl
;   3 = Alt
SpanModifier=1

; Global hotkey to enter spanned F11 fullscreen OR toggle a live fullscreen video/app between 1 monitor and all Surround monitors:
;   Modifier bitmask: 0 = Disabled, 1 = Alt, 2 = Ctrl, 4 = Shift (default), 8 = Win
;   Virtual-key code: 122 = F11 (0x7A)
SpanHotkeyModifiers=4
SpanHotkeyVk=122

; Monitor Hop & Power Hotkeys (1 = on, 0 = off):
;   Ctrl+Alt+Left / Right : Hop window across physical Surround monitors
;   Win+Alt+S             : Universal 1-Monitor <-> All-Monitor Span Toggle (works for Maximize & Fullscreen)
;   Win+Alt+C             : Center window cleanly on current physical monitor
;   Win+Alt+T             : Pin / unpin window Always-on-Top (with cyan accent border)
;   Win+Alt+Home          : Gather off-screen or bezel-stranded windows onto active physical monitor
MoveMonitorHotkeys=1

; Per-Monitor Half & Quarter Tiling Hotkeys (1 = on, 0 = off):
;   Ctrl+Alt+Up / Down             : Single-monitor Maximize / Restore (or Minimize)
;   Ctrl+Alt+Shift+Left / Right    : Snap window to Left Half / Right Half of current physical monitor (press again to hop halves)
;   Ctrl+Alt+Shift+Up / Down       : Snap to Top / Bottom Half, or Quarter-Tile (2x2 corner grid) when already half-snapped
SnapHotkeys=1

; Show SurroundSplit icon, live toggle menu & Settings Dashboard launcher in the Windows system tray (1 = show, 0 = headless)
TrayIcon=1

; Automatically check and re-disable NVIDIA nvsmartmax DLLs at Windows sign-in after GPU driver updates (1 = on, 0 = off)
AutoPatchNvSmartMax=1

; Comma-separated list of extra process names (.exe) that should always see the unsplit full Surround resolution
; (Useful for sim-racing / flight-sim titles, e.g. acs.exe,iracing.exe,FlightSimulator.exe)
ExcludedProcesses=
