#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <wchar.h>
#include <stdlib.h>
#include <tlhelp32.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif
#ifndef SHUTDOWN_NORETRY
#define SHUTDOWN_NORETRY 0x00000001
#endif
#ifndef DWMWA_EXTENDED_FRAME_BOUNDS
#define DWMWA_EXTENDED_FRAME_BOUNDS 9
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef ICC_STANDARD_CLASSES
#define ICC_STANDARD_CLASSES 0x00004000
#endif
#ifndef SS_NOPREFIX
#define SS_NOPREFIX 0x00000080L
#endif

static BOOL CALLBACK BroadcastMsgEnumProc(HWND hwnd, LPARAM lParam) {
    DWORD_PTR res = 0;
    SendMessageTimeoutW(hwnd, (UINT)lParam, 0, 0, SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 60, &res);
    return TRUE;
}

static void BroadcastMessageWithTaskbarThreads(UINT msg) {
    if (msg == 0) return;
    EnumWindows(BroadcastMsgEnumProc, (LPARAM)msg);
    HWND hTray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (hTray) {
        DWORD_PTR res = 0;
        SendMessageTimeoutW(hTray, msg, 0, 0, SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 60, &res);
        EnumChildWindows(hTray, BroadcastMsgEnumProc, (LPARAM)msg);
    }
    HWND hSec = NULL;
    while ((hSec = FindWindowExW(NULL, hSec, L"Shell_SecondaryTrayWnd", NULL)) != NULL) {
        DWORD_PTR res = 0;
        SendMessageTimeoutW(hSec, msg, 0, 0, SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 60, &res);
        EnumChildWindows(hSec, BroadcastMsgEnumProc, (LPARAM)msg);
    }
}

#ifdef _WIN64
#include <dbt.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#include <stdarg.h>
#include <stdio.h>
#pragma comment(lib, "ole32.lib")
#define WM_TRAYICON             (WM_APP + 1)
#define WM_ASTER_HPD_ARRIVAL    (WM_APP + 55)
#define WM_ASTER_EXEC_WAKE_STEP (WM_APP + 56)
static const COLORREF kPinnedBorderRgb = RGB(0, 188, 242);

#ifndef DBT_DEVICEARRIVAL
#define DBT_DEVICEARRIVAL 0x8000
#endif
#ifndef DBT_DEVICEREMOVECOMPLETE
#define DBT_DEVICEREMOVECOMPLETE 0x8004
#endif
#ifndef DBT_DEVTYP_DEVICEINTERFACE
#define DBT_DEVTYP_DEVICEINTERFACE 0x00000005
#endif
#ifndef QDC_ALL_PATHS
#define QDC_ALL_PATHS 0x00000001
#endif
#ifndef QDC_ONLY_ACTIVE_PATHS
#define QDC_ONLY_ACTIVE_PATHS 0x00000002
#endif
#ifndef SDC_APPLY
#define SDC_APPLY 0x00000080
#endif
#ifndef SDC_ALLOW_CHANGES
#define SDC_ALLOW_CHANGES 0x00000400
#endif
#ifndef DISPLAYCONFIG_PATH_ACTIVE
#define DISPLAYCONFIG_PATH_ACTIVE 0x00000001
#endif
#ifndef ES_SYSTEM_REQUIRED
#define ES_SYSTEM_REQUIRED 0x00000001
#endif
#ifndef ES_DISPLAY_REQUIRED
#define ES_DISPLAY_REQUIRED 0x00000002
#endif
#ifndef CREATE_NO_WINDOW
#define CREATE_NO_WINDOW 0x08000000
#endif

// Official Windows GUID_DEVINTERFACE_MONITOR {E6F07B5F-EE97-4A90-B076-33F57BF4EAA7}
static const GUID kGuidDevInterfaceMonitor = {
    0xE6F07B5F, 0xEE97, 0x4A90, { 0xB0, 0x76, 0x33, 0xF5, 0x7B, 0xF4, 0xEA, 0xA7 }
};

enum TrayMenuId {
    IDM_OPEN_SETTINGS    = 1000,
    IDM_TOGGLE_ENABLE    = 1001,
    IDM_TOGGLE_MAX       = 1002,
    IDM_TOGGLE_FS        = 1003,
    IDM_TOGGLE_ZEROSPILL = 1004,
    IDM_TOGGLE_MOVEKEYS  = 1005,
    IDM_TOGGLE_SNAPKEYS  = 1006,
    IDM_TOGGLE_BEZELSPAWN  = 1008,
    IDM_TOGGLE_FASTTASKBAR = 1009,
    IDM_GRID_AUTO        = 1010,
    IDM_GRID_2           = 1011,
    IDM_GRID_3           = 1012,
    IDM_GRID_4           = 1013,
    IDM_MOD_NONE         = 1020,
    IDM_MOD_SHIFT        = 1021,
    IDM_MOD_CTRL         = 1022,
    IDM_MOD_ALT          = 1023,
    IDM_FIX_NVSMARTMAX   = 1030,
    IDM_EDIT_CONFIG      = 1031,
    IDM_RELOAD_CONFIG    = 1032,
    IDM_HIDE_TRAY        = 1033,
    IDM_GATHER_WINDOWS   = 1034,
    IDM_PIN_TOPMOST      = 1035,
    IDM_TBANIM_INSTANT   = 1040,
    IDM_TBANIM_ULTRA     = 1041,
    IDM_TBANIM_FAST      = 1042,
    IDM_TBANIM_CRISP     = 1043,
    IDM_TBANIM_SMOOTH    = 1044,
    IDM_TOGGLE_ASTERWAKE = 1045,
    IDM_WAKE_MONITOR_NOW = 1046,
    IDM_EXIT             = 1099
};

enum GuiCtrlId {
    IDC_CHK_ENABLED      = 2001,
    IDC_CHK_SPLITMAX     = 2002,
    IDC_CHK_SPLITFS      = 2003,
    IDC_CHK_ZEROSPILL    = 2004,
    IDC_CHK_BEZELSPAWN   = 2005,
    IDC_CHK_FASTTASKBAR  = 2006,
    IDC_CHK_MOVEKEYS     = 2007,
    IDC_CHK_SNAPKEYS     = 2008,
    IDC_CHK_TRAYICON     = 2009,
    IDC_CHK_AUTONV       = 2010,
    IDC_CMB_GRID         = 2011,
    IDC_CMB_SPANMOD      = 2012,
    IDC_EDT_BEZELGAP     = 2013,
    IDC_EDT_EXCLUDED     = 2014,
    IDC_CMB_TBANIM       = 2015,
    IDC_CHK_ASTERWAKE    = 2016,
    IDC_BTN_SAVE         = 2020,
    IDC_BTN_GATHER       = 2021,
    IDC_BTN_FIXNV        = 2022,
    IDC_BTN_CLOSE        = 2023,
    IDC_BTN_WAKEMON      = 2024
};

enum HotkeyId {
    HK_SPAN_FS     = 1,
    HK_MOVE_LEFT   = 2,
    HK_MOVE_RIGHT  = 3,
    HK_MAX_COL     = 4,
    HK_RESTORE_COL = 5,
    HK_SNAP_LEFT   = 6,
    HK_SNAP_RIGHT  = 7,
    HK_SNAP_UP     = 8,
    HK_SNAP_DOWN   = 9,
    HK_SPAN_UNIV   = 10,
    HK_CENTER_COL  = 11,
    HK_PIN_TOP     = 12,
    HK_GATHER_WINS = 13,
    HK_WAKE_MON    = 14
};

enum SnapStateCode {
    SNAP_NONE  = 0,
    SNAP_LEFT  = 1,
    SNAP_RIGHT = 2,
    SNAP_TOP   = 3,
    SNAP_BOT   = 4,
    SNAP_TL    = 5,
    SNAP_TR    = 6,
    SNAP_BL    = 7,
    SNAP_BR    = 8
};

struct HostConfig {
    bool    enabled;
    int     gridColumns;
    int     minSurroundWidth;
    int     bezelGapPx;
    bool    splitMaximize;
    bool    splitFullscreen;
    bool    zeroSpillBorders;
    bool    autoFixBezelSpawns;
    bool    fastTaskbar;
    int     taskbarAnimMs;
    int     spanModifier;
    int     spanHotkeyModifiers;
    int     spanHotkeyVk;
    bool    moveMonitorHotkeys;
    bool    snapHotkeys;
    bool    trayIcon;
    bool    autoPatchNvSmartMax;
    bool    asterMonitorWake;
    int     asterWakeTargetHz;
    wchar_t excludedProcesses[1024];
};

enum HostTimerId {
    TIMER_TASKBAR_WAKE  = 1,
    TIMER_ASTER_HOTPLUG = 2
};

static HostConfig       g_hcfg = { true, 0, 3000, 0, true, true, true, true, true, 95, 1, MOD_SHIFT, VK_F11, true, true, true, true, true, 0, {0} };
static wchar_t          g_dirPath[MAX_PATH]            = { 0 };
static wchar_t          g_iniPath[MAX_PATH]            = { 0 };
static wchar_t          g_stateIniPath[MAX_PATH]       = { 0 };
static wchar_t          g_sharedDirPath[MAX_PATH]      = L"C:\\ProgramData\\SurroundSplit\\";
static wchar_t          g_sharedIniPath[MAX_PATH]      = L"C:\\ProgramData\\SurroundSplit\\config.ini";
static wchar_t          g_sharedStateIniPath[MAX_PATH] = L"C:\\ProgramData\\SurroundSplit\\state.ini";
static wchar_t          g_sharedLogPath[MAX_PATH]      = L"C:\\ProgramData\\SurroundSplit\\aster_wake.log";
static wchar_t          g_backupIniPath[MAX_PATH]      = { 0 };
static HDEVNOTIFY       g_hMonDevNotify           = NULL;
static HANDLE           g_hQuitEvent        = NULL;
static HWND             g_hTrayWnd          = NULL;
static HWND             g_hSettingsWnd      = NULL;
static HFONT            g_hFontUi           = NULL;
static HFONT            g_hFontBold         = NULL;
static HFONT            g_hFontSmall        = NULL;
static NOTIFYICONDATAW  g_nid;
static bool             g_trayAdded         = false;
static UINT             g_msgTaskbarCreated = 0;
static UINT             g_msgReload         = 0;
static UINT             g_msgOpenGui        = 0;
static bool             g_nvBugActive       = false;

#ifndef MSGFLT_ADD
#define MSGFLT_ADD 1
#endif
#ifndef MSGFLT_ALLOW
#define MSGFLT_ALLOW 1
#endif

static void AllowUipiMessage(HWND hwnd, UINT msg) {
    if (msg == 0) return;
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (!hUser) return;
    typedef BOOL (WINAPI *PFN_ChangeWindowMessageFilterEx)(HWND, UINT, DWORD, PVOID);
    typedef BOOL (WINAPI *PFN_ChangeWindowMessageFilter)(UINT, DWORD);
    PFN_ChangeWindowMessageFilterEx fnEx = (PFN_ChangeWindowMessageFilterEx)GetProcAddress(hUser, "ChangeWindowMessageFilterEx");
    if (fnEx && hwnd) {
        fnEx(hwnd, msg, MSGFLT_ALLOW, NULL);
    }
    PFN_ChangeWindowMessageFilter fn = (PFN_ChangeWindowMessageFilter)GetProcAddress(hUser, "ChangeWindowMessageFilter");
    if (fn) {
        fn(msg, MSGFLT_ADD);
    }
}

static LONG MaxL(LONG a, LONG b) { return (a > b) ? a : b; }
static LONG MinL(LONG a, LONG b) { return (a < b) ? a : b; }

static void LoadHostConfig() {
    g_hcfg.enabled             = GetPrivateProfileIntW(L"General", L"Enabled", 1, g_iniPath) != 0;
    g_hcfg.gridColumns         = GetPrivateProfileIntW(L"General", L"GridColumns", 0, g_iniPath);
    g_hcfg.minSurroundWidth    = GetPrivateProfileIntW(L"General", L"MinSurroundWidth", 3000, g_iniPath);
    if (g_hcfg.minSurroundWidth < 1600) g_hcfg.minSurroundWidth = 1600;
    g_hcfg.bezelGapPx          = GetPrivateProfileIntW(L"General", L"BezelGapPx", 0, g_iniPath);
    if (g_hcfg.bezelGapPx < 0 || g_hcfg.bezelGapPx > 600) g_hcfg.bezelGapPx = 0;
    g_hcfg.splitMaximize       = GetPrivateProfileIntW(L"General", L"SplitMaximize", 1, g_iniPath) != 0;
    g_hcfg.splitFullscreen     = GetPrivateProfileIntW(L"General", L"SplitFullscreen", 1, g_iniPath) != 0;
    g_hcfg.zeroSpillBorders    = GetPrivateProfileIntW(L"General", L"ZeroSpillBorders", 1, g_iniPath) != 0;
    g_hcfg.autoFixBezelSpawns  = GetPrivateProfileIntW(L"General", L"AutoFixBezelSpawns", 1, g_iniPath) != 0;
    g_hcfg.fastTaskbar         = GetPrivateProfileIntW(L"General", L"FastTaskbar", 1, g_iniPath) != 0;
    g_hcfg.taskbarAnimMs       = GetPrivateProfileIntW(L"General", L"TaskbarAnimMs", 95, g_iniPath);
    if (g_hcfg.taskbarAnimMs < 0) g_hcfg.taskbarAnimMs = 0;
    if (g_hcfg.taskbarAnimMs > 500) g_hcfg.taskbarAnimMs = 500;
    g_hcfg.spanModifier        = GetPrivateProfileIntW(L"General", L"SpanModifier", 1, g_iniPath);
    g_hcfg.spanHotkeyModifiers = GetPrivateProfileIntW(L"General", L"SpanHotkeyModifiers", MOD_SHIFT, g_iniPath);
    g_hcfg.spanHotkeyVk        = GetPrivateProfileIntW(L"General", L"SpanHotkeyVk", VK_F11, g_iniPath);
    g_hcfg.moveMonitorHotkeys  = GetPrivateProfileIntW(L"General", L"MoveMonitorHotkeys", 1, g_iniPath) != 0;
    g_hcfg.snapHotkeys         = GetPrivateProfileIntW(L"General", L"SnapHotkeys", 1, g_iniPath) != 0;
    g_hcfg.trayIcon            = GetPrivateProfileIntW(L"General", L"TrayIcon", 1, g_iniPath) != 0;
    g_hcfg.autoPatchNvSmartMax = GetPrivateProfileIntW(L"General", L"AutoPatchNvSmartMax", 1, g_iniPath) != 0;
    g_hcfg.asterMonitorWake    = GetPrivateProfileIntW(L"General", L"AsterMonitorWake", 1, g_iniPath) != 0;
    g_hcfg.asterWakeTargetHz   = GetPrivateProfileIntW(L"General", L"AsterWakeTargetHz", 0, g_iniPath);
    if (g_hcfg.asterWakeTargetHz < 0 || g_hcfg.asterWakeTargetHz > 600) g_hcfg.asterWakeTargetHz = 0;
    GetPrivateProfileStringW(L"General", L"ExcludedProcesses", L"", g_hcfg.excludedProcesses, 1024, g_iniPath);
}

static void WriteIniInt(const wchar_t* key, int val) {
    wchar_t buf[16];
    _itow_s(val, buf, 10);
    WritePrivateProfileStringW(L"General", key, buf, g_iniPath);
    if (g_sharedIniPath[0] && _wcsicmp(g_iniPath, g_sharedIniPath) != 0 &&
        GetFileAttributesW(g_sharedDirPath) != INVALID_FILE_ATTRIBUTES) {
        WritePrivateProfileStringW(L"General", key, buf, g_sharedIniPath);
    }
}

static void ApplyHotkeys() {
    for (int id = HK_SPAN_FS; id <= HK_WAKE_MON; ++id) {
        UnregisterHotKey(NULL, id);
    }

    if (!g_hcfg.enabled) return;

    if (g_hcfg.spanHotkeyModifiers > 0 && g_hcfg.spanHotkeyVk > 0) {
        RegisterHotKey(NULL, HK_SPAN_FS, (UINT)g_hcfg.spanHotkeyModifiers | MOD_NOREPEAT, (UINT)g_hcfg.spanHotkeyVk);
    }
    if (g_hcfg.moveMonitorHotkeys) {
        RegisterHotKey(NULL, HK_MOVE_LEFT,   MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_LEFT);
        RegisterHotKey(NULL, HK_MOVE_RIGHT,  MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_RIGHT);
        RegisterHotKey(NULL, HK_SPAN_UNIV,   MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'S');
        RegisterHotKey(NULL, HK_CENTER_COL,  MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'C');
        RegisterHotKey(NULL, HK_PIN_TOP,     MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'T');
        RegisterHotKey(NULL, HK_GATHER_WINS, MOD_WIN | MOD_ALT | MOD_NOREPEAT, VK_HOME);
        RegisterHotKey(NULL, HK_WAKE_MON,    MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'R');
    }
    if (g_hcfg.snapHotkeys) {
        RegisterHotKey(NULL, HK_MAX_COL,     MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_UP);
        RegisterHotKey(NULL, HK_RESTORE_COL, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_DOWN);
        RegisterHotKey(NULL, HK_SNAP_LEFT,   MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_LEFT);
        RegisterHotKey(NULL, HK_SNAP_RIGHT,  MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_RIGHT);
        RegisterHotKey(NULL, HK_SNAP_UP,     MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_UP);
        RegisterHotKey(NULL, HK_SNAP_DOWN,   MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_DOWN);
    }
}

static void UpdateTrayIcon() {
    if (!g_hTrayWnd) return;
    if (g_hcfg.trayIcon) {
        wcscpy_s(g_nid.szTip, g_hcfg.enabled
            ? L"SurroundSplit v2.5.8 (Active - Double-click for Settings)"
            : L"SurroundSplit v2.5.8 (Paused - Double-click for Settings)");
        if (!g_trayAdded) {
            g_trayAdded = (Shell_NotifyIconW(NIM_ADD, &g_nid) == TRUE);
        } else {
            Shell_NotifyIconW(NIM_MODIFY, &g_nid);
        }
    } else if (g_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_trayAdded = false;
    }
}

static void PopulateSettingsControls();
static bool IsNvSmartMaxDllPresent();
static void SyncFastTaskbarResponsiveness();
static void SyncAsterHotplugWatcher();

static void ReloadAndBroadcast() {
    LoadHostConfig();
    SyncFastTaskbarResponsiveness();
    SyncAsterHotplugWatcher();
    ApplyHotkeys();
    UpdateTrayIcon();
    if (g_hSettingsWnd && IsWindow(g_hSettingsWnd)) {
        g_nvBugActive = IsNvSmartMaxDllPresent();
        PopulateSettingsControls();
        InvalidateRect(g_hSettingsWnd, NULL, TRUE);
    }
    if (g_msgReload != 0) {
        BroadcastMessageWithTaskbarThreads(g_msgReload);
    }
}

static int GetHostSurroundCols(const MONITORINFOEXW& full) {
    int w = full.rcMonitor.right - full.rcMonitor.left;
    int h = full.rcMonitor.bottom - full.rcMonitor.top;
    if (w < g_hcfg.minSurroundWidth || h <= 0 || w < h * 2) return 1;
    if (g_hcfg.gridColumns >= 2 && g_hcfg.gridColumns <= 4) return g_hcfg.gridColumns;
    if (w * 10 >= h * 62) return 4;
    if (w * 10 >= h * 45) return 3;
    return 2;
}

static void GetHostColBounds(const MONITORINFOEXW& full, int cols, int col, LONG& outL, LONG& outR) {
    if (cols <= 1) {
        outL = full.rcMonitor.left;
        outR = full.rcMonitor.right;
        return;
    }
    if (col < 0) col = 0;
    if (col >= cols) col = cols - 1;
    int gap = g_hcfg.bezelGapPx;
    int totalW = full.rcMonitor.right - full.rcMonitor.left;
    int usableW = totalW - gap * (cols - 1);
    if (usableW < cols * 320) { gap = 0; usableW = totalW; }
    int colW = usableW / cols;
    outL = full.rcMonitor.left + col * (colW + gap);
    outR = (col == cols - 1) ? full.rcMonitor.right : (outL + colW);
}

static void GetHostFullWorkRect(const MONITORINFOEXW& full, RECT& outWork) {
    outWork = full.rcWork;
}

static void GetHostColWorkRect(const MONITORINFOEXW& full, int cols, int col, RECT& outWork) {
    LONG colL = 0, colR = 0;
    GetHostColBounds(full, cols, col, colL, colR);
    GetHostFullWorkRect(full, outWork);
    if (outWork.left < colL)  outWork.left  = colL;
    if (outWork.right > colR) outWork.right = colR;
}

static int HostXToCol(int x, const MONITORINFOEXW& full, int cols) {
    if (cols <= 1) return 0;
    for (int c = 0; c < cols; ++c) {
        LONG colL = 0, colR = 0;
        GetHostColBounds(full, cols, c, colL, colR);
        int nextMid = (c < cols - 1) ? (int)(colR + g_hcfg.bezelGapPx / 2) : (int)colR;
        if (x < nextMid) return c;
    }
    return cols - 1;
}

static void GetHostExtendedMargins(HWND hwnd, int& padL, int& padT, int& padR, int& padB) {
    RECT winRc, visRc;
    if (GetWindowRect(hwnd, &winRc) &&
        SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &visRc, sizeof(visRc))) &&
        visRc.right > visRc.left && visRc.bottom > visRc.top) {
        int l = visRc.left - winRc.left;
        int t = visRc.top - winRc.top;
        int r = winRc.right - visRc.right;
        int b = winRc.bottom - visRc.bottom;
        if (l >= 0 && l <= 32 && t >= 0 && t <= 32 && r >= 0 && r <= 32 && b >= 0 && b <= 32) {
            padL = l; padT = t; padR = r; padB = b;
            return;
        }
    }
    int fx = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(92);
    int fy = GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(92);
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser && hwnd) {
        typedef UINT (WINAPI *PFN_GetDpiForWindow)(HWND);
        typedef int  (WINAPI *PFN_GetSystemMetricsForDpi)(int, UINT);
        PFN_GetDpiForWindow fnDpi = (PFN_GetDpiForWindow)GetProcAddress(hUser, "GetDpiForWindow");
        PFN_GetSystemMetricsForDpi fnSm = (PFN_GetSystemMetricsForDpi)GetProcAddress(hUser, "GetSystemMetricsForDpi");
        if (fnDpi && fnSm) {
            UINT dpi = fnDpi(hwnd);
            if (dpi >= 96) {
                fx = fnSm(SM_CXSIZEFRAME, dpi) + fnSm(92, dpi);
                fy = fnSm(SM_CYSIZEFRAME, dpi) + fnSm(92, dpi);
            }
        }
    }
    if (!(GetWindowLongW(hwnd, GWL_STYLE) & WS_THICKFRAME)) { fx = 0; fy = 0; }
    padL = padR = fx;
    padB = fy;
    padT = 0;
}

static void GetHostFramePadding(HWND hwnd, int& fx, int& fy) {
    if (!(GetWindowLongW(hwnd, GWL_STYLE) & WS_THICKFRAME)) { fx = 0; fy = 0; return; }
    fx = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(92);
    fy = GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(92);
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser && hwnd) {
        typedef UINT (WINAPI *PFN_GetDpiForWindow)(HWND);
        typedef int  (WINAPI *PFN_GetSystemMetricsForDpi)(int, UINT);
        PFN_GetDpiForWindow fnDpi = (PFN_GetDpiForWindow)GetProcAddress(hUser, "GetDpiForWindow");
        PFN_GetSystemMetricsForDpi fnSm = (PFN_GetSystemMetricsForDpi)GetProcAddress(hUser, "GetSystemMetricsForDpi");
        if (fnDpi && fnSm) {
            UINT dpi = fnDpi(hwnd);
            if (dpi >= 96) {
                fx = fnSm(SM_CXSIZEFRAME, dpi) + fnSm(92, dpi);
                fy = fnSm(SM_CYSIZEFRAME, dpi) + fnSm(92, dpi);
            }
        }
    }
}

static bool IsHostFramelessFullscreenStyle(LONG style) {
    return (style & (WS_CAPTION | WS_THICKFRAME)) == 0;
}

static bool IsHostDesktopMaximizedStyle(LONG style) {
    return ((style & WS_MAXIMIZE) != 0) && !IsHostFramelessFullscreenStyle(style);
}

static bool IsHostBorderlessFullscreen(HWND hwnd, const RECT& rc, const MONITORINFOEXW& full, int cols) {
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if (IsHostDesktopMaximizedStyle(style)) return false;
    if (GetPropW(hwnd, L"SSM_Snapped") != NULL) return false;
    int monW = full.rcMonitor.right - full.rcMonitor.left;
    int monH = full.rcMonitor.bottom - full.rcMonitor.top;
    int colW = monW / cols;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (h < (monH - 4) || h > (monH + 4)) return false;
    bool widthMatches = (w >= (monW - 8) && w <= (monW + 8)) || (w >= (colW - 64) && w <= (colW + 8));
    if (!widthMatches) return false;
    bool hasThickCaption = ((style & (WS_CAPTION | WS_THICKFRAME)) == (WS_CAPTION | WS_THICKFRAME));
    bool exactTopBottom  = (rc.top == full.rcMonitor.top && rc.bottom == full.rcMonitor.bottom);
    return (!hasThickCaption) || exactTopBottom;
}

static bool HostUsesDwmNativeFrameInset(HWND hwnd) {
    if (!hwnd) return false;
    wchar_t cls[64];
    cls[0] = L'\0';
    if (GetClassNameW(hwnd, cls, 64) > 0) {
        if (_wcsicmp(cls, L"WinUIDesktopWin32WindowClass") == 0 ||
            _wcsicmp(cls, L"ApplicationFrameWindow") == 0 ||
            _wcsicmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
            return true;
        }
    }
    return false;
}

static void ApplyHostCleanSnapStyle(HWND hwnd, bool clean) {
    bool isPinned = (GetPropW(hwnd, L"SSM_PinnedTop") != NULL);
    if (clean && g_hcfg.zeroSpillBorders) {
        COLORREF borderCol = isPinned ? kPinnedBorderRgb : (COLORREF)0xFFFFFFFE;
        DWORD noRound = 1;
        DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &borderCol, sizeof(borderCol));
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &noRound, sizeof(noRound));
        SetPropW(hwnd, L"SSM_DwmMax", (HANDLE)1);
    } else {
        COLORREF defBorder = isPinned ? kPinnedBorderRgb : (COLORREF)0xFFFFFFFF;
        DWORD defRound = 0;
        DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &defBorder, sizeof(defBorder));
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &defRound, sizeof(defRound));
        RemovePropW(hwnd, L"SSM_DwmMax");
    }
}

static bool IsValidTargetForegroundWindow(HWND& outFg) {
    HWND fg = GetForegroundWindow();
    if (!fg || !IsWindow(fg)) return false;
    fg = GetAncestor(fg, GA_ROOT);
    if (!fg || fg == g_hTrayWnd || fg == g_hSettingsWnd) return false;

    wchar_t cls[64];
    cls[0] = L'\0';
    GetClassNameW(fg, cls, 64);
    if (_wcsicmp(cls, L"Shell_TrayWnd") == 0 ||
        _wcsicmp(cls, L"SecondaryTrayWnd") == 0 ||
        _wcsicmp(cls, L"Progman") == 0 ||
        _wcsicmp(cls, L"WorkerW") == 0) {
        return false;
    }
    outFg = fg;
    return true;
}

static bool GetForegroundSurroundContext(HWND& outFg, MONITORINFOEXW& outFull, int& outCols) {
    HWND fg = NULL;
    if (!IsValidTargetForegroundWindow(fg)) return false;

    HMONITOR hMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    if (!hMon) return false;
    ZeroMemory(&outFull, sizeof(outFull));
    outFull.cbSize = sizeof(outFull);
    if (!GetMonitorInfoW(hMon, &outFull)) return false;

    int cols = GetHostSurroundCols(outFull);
    if (cols <= 1) return false;
    outFg   = fg;
    outCols = cols;
    return true;
}

static void HandleSpanFullscreenHotkey() {
    HWND fg = NULL;
    MONITORINFOEXW full;
    int cols = 1;
    if (!GetForegroundSurroundContext(fg, full, cols)) return;

    int monW = full.rcMonitor.right - full.rcMonitor.left;
    int monH = full.rcMonitor.bottom - full.rcMonitor.top;
    int colW = monW / cols;

    LONG style = GetWindowLongW(fg, GWL_STYLE);
    RECT rc;
    if (!GetWindowRect(fg, &rc)) return;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    if (!IsHostDesktopMaximizedStyle(style) && h >= (monH - 8)) {
        if (w >= (monW - 16)) {
            ULONG_PTR saved = (ULONG_PTR)GetPropW(fg, L"SSM_Col");
            int col = (saved >= 1 && (int)saved <= cols) ? (int)(saved - 1) : 0;
            LONG colL = 0, colR = 0;
            GetHostColBounds(full, cols, col, colL, colR);
            RemovePropW(fg, L"SSM_SpanFS");
            RemovePropW(fg, L"SSM_SpanTick");
            SetWindowPos(fg, NULL, colL, full.rcMonitor.top, colR - colL, monH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return;
        } else if (w >= (colW - 64) && w <= (colW + 16)) {
            int col = HostXToCol(rc.left + w / 2, full, cols);
            SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
            SetPropW(fg, L"SSM_SpanFS", (HANDLE)2);
            SetWindowPos(fg, NULL, full.rcMonitor.left, full.rcMonitor.top, monW, monH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return;
        }
    }

    if (w > 0 && w <= (colW + 32)) {
        int col = HostXToCol(rc.left + w / 2, full, cols);
        SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
    }
    SetPropW(fg, L"SSM_SpanTick", (HANDLE)(ULONG_PTR)(GetTickCount() | 1));
    SetPropW(fg, L"SSM_SpanFS", (HANDLE)1);

    for (int i = 0; i < 60 && (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0; ++i) {
        Sleep(10);
    }

    INPUT inputs[4];
    ZeroMemory(inputs, sizeof(inputs));
    int n = 0;
    if ((GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0) {
        inputs[n].type = INPUT_KEYBOARD;
        inputs[n].ki.wVk = VK_LSHIFT;
        inputs[n].ki.dwFlags = KEYEVENTF_KEYUP;
        ++n;
    }
    if ((GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0) {
        inputs[n].type = INPUT_KEYBOARD;
        inputs[n].ki.wVk = VK_RSHIFT;
        inputs[n].ki.dwFlags = KEYEVENTF_KEYUP;
        ++n;
    }
    inputs[n].type = INPUT_KEYBOARD;
    inputs[n].ki.wVk = VK_F11;
    ++n;
    inputs[n].type = INPUT_KEYBOARD;
    inputs[n].ki.wVk = VK_F11;
    inputs[n].ki.dwFlags = KEYEVENTF_KEYUP;
    ++n;
    SendInput((UINT)n, inputs, sizeof(INPUT));
}

static void HandleUniversalSpanToggle() {
    HWND fg = NULL;
    MONITORINFOEXW full;
    int cols = 1;
    if (!GetForegroundSurroundContext(fg, full, cols)) return;

    LONG style = GetWindowLongW(fg, GWL_STYLE);
    RECT rc;
    if (!GetWindowRect(fg, &rc)) return;

    if (IsHostBorderlessFullscreen(fg, rc, full, cols)) {
        HandleSpanFullscreenHotkey();
        return;
    }

    if (IsHostDesktopMaximizedStyle(style)) {
        int fx = 0, fy = 0;
        GetHostFramePadding(fg, fx, fy);
        if (GetPropW(fg, L"SSM_SpanMax")) {
            RemovePropW(fg, L"SSM_SpanMax");
            ULONG_PTR saved = (ULONG_PTR)GetPropW(fg, L"SSM_Col");
            int col = (saved >= 1 && (int)saved <= cols) ? (int)(saved - 1) : 0;
            RECT cw;
            GetHostColWorkRect(full, cols, col, cw);
            bool zeroTrim = g_hcfg.zeroSpillBorders && !HostUsesDwmNativeFrameInset(fg);
            int colX = zeroTrim ? cw.left : (cw.left - fx);
            int colW = zeroTrim ? (cw.right - cw.left) : ((cw.right - cw.left) + fx * 2);
            SetWindowPos(fg, NULL, colX, cw.top - fy, colW, (cw.bottom - cw.top) + fy * 2, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        } else {
            int col = HostXToCol(rc.left + (rc.right - rc.left) / 2, full, cols);
            SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
            SetPropW(fg, L"SSM_SpanMax", (HANDLE)1);
            RECT fw;
            GetHostFullWorkRect(full, fw);
            bool zeroTrim = g_hcfg.zeroSpillBorders && !HostUsesDwmNativeFrameInset(fg);
            int spanX = zeroTrim ? fw.left : (fw.left - fx);
            int spanW = zeroTrim ? (fw.right - fw.left) : ((fw.right - fw.left) + fx * 2);
            SetWindowPos(
                fg, NULL,
                spanX,
                fw.top - fy,
                spanW,
                (fw.bottom - fw.top) + fy * 2,
                SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
        return;
    }

    int col = HostXToCol(rc.left + (rc.right - rc.left) / 2, full, cols);
    SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
    SetPropW(fg, L"SSM_SpanMax", (HANDLE)1);
    ShowWindow(fg, SW_MAXIMIZE);
}

static void PlaceWindowInVisibleRect(HWND fg, const RECT& visTarget, int snapCode) {
    if (GetWindowLongW(fg, GWL_STYLE) & WS_MAXIMIZE) {
        ShowWindow(fg, SW_RESTORE);
    }
    if (!GetPropW(fg, L"SSM_Snapped")) {
        RECT cur;
        if (GetWindowRect(fg, &cur)) {
            SetPropW(fg, L"SSM_PreSnapSz", (HANDLE)(ULONG_PTR)MAKELONG((short)(cur.right - cur.left), (short)(cur.bottom - cur.top)));
        }
    }
    SetPropW(fg, L"SSM_Snapped", (HANDLE)(ULONG_PTR)snapCode);
    ApplyHostCleanSnapStyle(fg, true);

    int padL = 0, padT = 0, padR = 0, padB = 0;
    GetHostExtendedMargins(fg, padL, padT, padR, padB);
    RECT finalOuter = {
        visTarget.left - padL,
        visTarget.top  - padT,
        visTarget.right + padR,
        visTarget.bottom + padB
    };
    SetWindowPos(fg, NULL, finalOuter.left, finalOuter.top,
                 finalOuter.right - finalOuter.left, finalOuter.bottom - finalOuter.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static void ComputeSnapRectForCode(const RECT& cw, int code, RECT& outRc) {
    LONG w = cw.right - cw.left;
    LONG h = cw.bottom - cw.top;
    LONG hw = w / 2;
    LONG hh = h / 2;
    switch (code) {
        case SNAP_LEFT:  outRc.left = cw.left;      outRc.top = cw.top;      outRc.right = cw.left + hw; outRc.bottom = cw.bottom; break;
        case SNAP_RIGHT: outRc.left = cw.left + hw; outRc.top = cw.top;      outRc.right = cw.right;     outRc.bottom = cw.bottom; break;
        case SNAP_TOP:   outRc.left = cw.left;      outRc.top = cw.top;      outRc.right = cw.right;     outRc.bottom = cw.top + hh; break;
        case SNAP_BOT:   outRc.left = cw.left;      outRc.top = cw.top + hh; outRc.right = cw.right;     outRc.bottom = cw.bottom; break;
        case SNAP_TL:    outRc.left = cw.left;      outRc.top = cw.top;      outRc.right = cw.left + hw; outRc.bottom = cw.top + hh; break;
        case SNAP_TR:    outRc.left = cw.left + hw; outRc.top = cw.top;      outRc.right = cw.right;     outRc.bottom = cw.top + hh; break;
        case SNAP_BL:    outRc.left = cw.left;      outRc.top = cw.top + hh; outRc.right = cw.left + hw; outRc.bottom = cw.bottom; break;
        case SNAP_BR:    outRc.left = cw.left + hw; outRc.top = cw.top + hh; outRc.right = cw.right;     outRc.bottom = cw.bottom; break;
        default:         outRc = cw; break;
    }
}

static void HandleMoveColumnHotkey(int delta) {
    HWND fg = NULL;
    MONITORINFOEXW full;
    int cols = 1;
    if (!GetForegroundSurroundContext(fg, full, cols)) return;

    RECT rc;
    if (!GetWindowRect(fg, &rc)) return;
    int monW = full.rcMonitor.right - full.rcMonitor.left;
    int monH = full.rcMonitor.bottom - full.rcMonitor.top;
    int colW = monW / cols;
    int w = rc.right - rc.left;

    int curCol = HostXToCol(rc.left + w / 2, full, cols);
    int nextCol = (curCol + delta + cols) % cols;
    SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(nextCol + 1));

    LONG nextL = 0, nextR = 0;
    GetHostColBounds(full, cols, nextCol, nextL, nextR);
    LONG style = GetWindowLongW(fg, GWL_STYLE);

    if (IsHostDesktopMaximizedStyle(style)) {
        RemovePropW(fg, L"SSM_SpanMax");
        int fx = 0, fy = 0;
        GetHostFramePadding(fg, fx, fy);
        RECT nw;
        GetHostColWorkRect(full, cols, nextCol, nw);
        bool zeroTrim = g_hcfg.zeroSpillBorders && !HostUsesDwmNativeFrameInset(fg);
        int maxX = zeroTrim ? nw.left : (nw.left - fx);
        int maxW = zeroTrim ? (nw.right - nw.left) : ((nw.right - nw.left) + fx * 2);
        SetWindowPos(fg, NULL, maxX, nw.top - fy, maxW, (nw.bottom - nw.top) + fy * 2, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    } else if (IsHostBorderlessFullscreen(fg, rc, full, cols) && w <= (colW + 16)) {
        RemovePropW(fg, L"SSM_SpanFS");
        SetWindowPos(fg, NULL, nextL, full.rcMonitor.top, nextR - nextL, monH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    } else {
        int snapCode = (int)(ULONG_PTR)GetPropW(fg, L"SSM_Snapped");
        if (snapCode >= SNAP_LEFT && snapCode <= SNAP_BR) {
            RECT nextWork, target;
            GetHostColWorkRect(full, cols, nextCol, nextWork);
            ComputeSnapRectForCode(nextWork, snapCode, target);
            PlaceWindowInVisibleRect(fg, target, snapCode);
            return;
        }
        LONG curL = 0, curR = 0;
        GetHostColBounds(full, cols, curCol, curL, curR);
        int offsetInCol = rc.left - curL;
        int newX = nextL + offsetInCol;
        if (newX + w > nextR) newX = nextR - w;
        if (newX < nextL) newX = nextL;
        SetWindowPos(fg, NULL, newX, rc.top, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
    }
}

static void HandleMaximizeOrRestoreCol(bool maximize) {
    HWND fg = NULL;
    MONITORINFOEXW full;
    int cols = 1;
    if (!GetForegroundSurroundContext(fg, full, cols)) return;

    LONG style = GetWindowLongW(fg, GWL_STYLE);
    RECT rc;
    if (!GetWindowRect(fg, &rc)) return;
    int col = HostXToCol(rc.left + (rc.right - rc.left) / 2, full, cols);
    SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));

    if (maximize) {
        RemovePropW(fg, L"SSM_SpanMax");
        RemovePropW(fg, L"SSM_Snapped");
        if (style & WS_MAXIMIZE) {
            int fx = 0, fy = 0;
            GetHostFramePadding(fg, fx, fy);
            RECT cw;
            GetHostColWorkRect(full, cols, col, cw);
            bool zeroTrim = g_hcfg.zeroSpillBorders && !HostUsesDwmNativeFrameInset(fg);
            int maxX = zeroTrim ? cw.left : (cw.left - fx);
            int maxW = zeroTrim ? (cw.right - cw.left) : ((cw.right - cw.left) + fx * 2);
            SetWindowPos(fg, NULL, maxX, cw.top - fy, maxW, (cw.bottom - cw.top) + fy * 2, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        } else {
            ShowWindow(fg, SW_MAXIMIZE);
        }
    } else {
        if (style & WS_MAXIMIZE) {
            ShowWindow(fg, SW_RESTORE);
        } else if (GetPropW(fg, L"SSM_Snapped")) {
            ULONG_PTR pre = (ULONG_PTR)GetPropW(fg, L"SSM_PreSnapSz");
            RemovePropW(fg, L"SSM_Snapped");
            ApplyHostCleanSnapStyle(fg, false);
            RECT cw;
            GetHostColWorkRect(full, cols, col, cw);
            int rw = pre ? (int)(short)LOWORD(pre) : ((cw.right - cw.left) * 7 / 10);
            int rh = pre ? (int)(short)HIWORD(pre) : ((cw.bottom - cw.top) * 3 / 4);
            if (rw < 300 || rw > (cw.right - cw.left)) rw = (cw.right - cw.left) * 7 / 10;
            if (rh < 200 || rh > (cw.bottom - cw.top)) rh = (cw.bottom - cw.top) * 3 / 4;
            int nx = cw.left + ((cw.right - cw.left) - rw) / 2;
            int ny = cw.top  + ((cw.bottom - cw.top) - rh) / 2;
            SetWindowPos(fg, NULL, nx, ny, rw, rh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        } else {
            ShowWindow(fg, SW_MINIMIZE);
        }
    }
}

static void HandleSnapTileHotkey(int dirVk) {
    HWND fg = NULL;
    MONITORINFOEXW full;
    int cols = 1;
    if (!GetForegroundSurroundContext(fg, full, cols)) return;
    if (!(GetWindowLongW(fg, GWL_STYLE) & WS_THICKFRAME)) return;

    RECT rc;
    if (!GetWindowRect(fg, &rc)) return;
    int col = HostXToCol(rc.left + (rc.right - rc.left) / 2, full, cols);
    int curSnap = (int)(ULONG_PTR)GetPropW(fg, L"SSM_Snapped");
    int nextSnap = SNAP_NONE;

    if (dirVk == VK_LEFT) {
        if (curSnap == SNAP_LEFT || curSnap == SNAP_TL || curSnap == SNAP_BL) {
            col = (col - 1 + cols) % cols;
            nextSnap = (curSnap == SNAP_TL) ? SNAP_TR : (curSnap == SNAP_BL ? SNAP_BR : SNAP_RIGHT);
        } else if (curSnap == SNAP_TR) {
            nextSnap = SNAP_TL;
        } else if (curSnap == SNAP_BR) {
            nextSnap = SNAP_BL;
        } else {
            nextSnap = SNAP_LEFT;
        }
    } else if (dirVk == VK_RIGHT) {
        if (curSnap == SNAP_RIGHT || curSnap == SNAP_TR || curSnap == SNAP_BR) {
            col = (col + 1) % cols;
            nextSnap = (curSnap == SNAP_TR) ? SNAP_TL : (curSnap == SNAP_BR ? SNAP_BL : SNAP_LEFT);
        } else if (curSnap == SNAP_TL) {
            nextSnap = SNAP_TR;
        } else if (curSnap == SNAP_BL) {
            nextSnap = SNAP_BR;
        } else {
            nextSnap = SNAP_RIGHT;
        }
    } else if (dirVk == VK_UP) {
        if (curSnap == SNAP_LEFT || curSnap == SNAP_BL)       nextSnap = SNAP_TL;
        else if (curSnap == SNAP_RIGHT || curSnap == SNAP_BR) nextSnap = SNAP_TR;
        else                                                  nextSnap = SNAP_TOP;
    } else if (dirVk == VK_DOWN) {
        if (curSnap == SNAP_LEFT || curSnap == SNAP_TL)       nextSnap = SNAP_BL;
        else if (curSnap == SNAP_RIGHT || curSnap == SNAP_TR) nextSnap = SNAP_BR;
        else                                                  nextSnap = SNAP_BOT;
    }

    SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
    RECT cw, target;
    GetHostColWorkRect(full, cols, col, cw);
    ComputeSnapRectForCode(cw, nextSnap, target);
    PlaceWindowInVisibleRect(fg, target, nextSnap);
}

static void HandleCenterWindowHotkey() {
    HWND fg = NULL;
    MONITORINFOEXW full;
    int cols = 1;
    if (!GetForegroundSurroundContext(fg, full, cols)) return;

    LONG style = GetWindowLongW(fg, GWL_STYLE);
    RECT rc;
    if (!GetWindowRect(fg, &rc)) return;
    int col = HostXToCol(rc.left + (rc.right - rc.left) / 2, full, cols);
    SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));

    bool wasMaxOrSnap = ((style & WS_MAXIMIZE) != 0) || (GetPropW(fg, L"SSM_Snapped") != NULL);
    if (style & WS_MAXIMIZE) ShowWindow(fg, SW_RESTORE);
    RemovePropW(fg, L"SSM_Snapped");
    ApplyHostCleanSnapStyle(fg, false);

    RECT cw;
    GetHostColWorkRect(full, cols, col, cw);
    int cwW = cw.right - cw.left;
    int cwH = cw.bottom - cw.top;

    GetWindowRect(fg, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (wasMaxOrSnap || w > (cwW - 32) || h > (cwH - 24)) {
        w = cwW * 72 / 100;
        h = cwH * 78 / 100;
    }
    int nx = cw.left + (cwW - w) / 2;
    int ny = cw.top  + (cwH - h) / 2;
    SetWindowPos(fg, NULL, nx, ny, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static void HandlePinTopmostHotkey() {
    HWND fg = NULL;
    if (!IsValidTargetForegroundWindow(fg)) return;

    LONG ex = GetWindowLongW(fg, GWL_EXSTYLE);
    bool makeTop = ((ex & WS_EX_TOPMOST) == 0);
    if (makeTop) {
        SetPropW(fg, L"SSM_PinnedTop", (HANDLE)1);
        SetWindowPos(fg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        DwmSetWindowAttribute(fg, DWMWA_BORDER_COLOR, &kPinnedBorderRgb, sizeof(kPinnedBorderRgb));
    } else {
        RemovePropW(fg, L"SSM_PinnedTop");
        SetWindowPos(fg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        bool cleanMax = ((GetWindowLongW(fg, GWL_STYLE) & WS_MAXIMIZE) != 0 || GetPropW(fg, L"SSM_Snapped") != NULL) && g_hcfg.zeroSpillBorders;
        COLORREF restoreCol = cleanMax ? (COLORREF)0xFFFFFFFE : (COLORREF)0xFFFFFFFF;
        DwmSetWindowAttribute(fg, DWMWA_BORDER_COLOR, &restoreCol, sizeof(restoreCol));
    }
}

struct GatherCtx {
    RECT targetWork;
    int  targetCol;
    int  movedCount;
};

static BOOL CALLBACK GatherWindowsEnumProc(HWND hwnd, LPARAM lParam) {
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;
    if (hwnd == g_hTrayWnd || hwnd == g_hSettingsWnd) return TRUE;
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    LONG ex    = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (style & (WS_CHILD | WS_MAXIMIZE)) return TRUE;
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    if (!(style & WS_CAPTION)) return TRUE;

    wchar_t cls[64];
    cls[0] = L'\0';
    GetClassNameW(hwnd, cls, 64);
    if (_wcsicmp(cls, L"Progman") == 0 || _wcsicmp(cls, L"WorkerW") == 0 ||
        _wcsicmp(cls, L"Shell_TrayWnd") == 0 || _wcsicmp(cls, L"SecondaryTrayWnd") == 0) {
        return TRUE;
    }

    RECT rc;
    if (!GetWindowRect(hwnd, &rc)) return TRUE;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w < 80 || h < 60) return TRUE;

    // Check if window titlebar is stranded off-screen or straddling a bezel
    POINT titleCenter = { rc.left + w / 2, rc.top + 16 };
    HMONITOR hMon = MonitorFromPoint(titleCenter, MONITOR_DEFAULTTONULL);
    bool needsRescue = (hMon == NULL);
    if (!needsRescue && hMon) {
        MONITORINFOEXW mi;
        ZeroMemory(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(hMon, &mi)) {
            if (titleCenter.y < mi.rcWork.top || titleCenter.y > mi.rcWork.bottom - 16) {
                needsRescue = true;
            }
            int cols = GetHostSurroundCols(mi);
            if (cols > 1 && w < (mi.rcMonitor.right - mi.rcMonitor.left) / cols - 24) {
                for (int c = 0; c < cols - 1; ++c) {
                    LONG cL = 0, cR = 0;
                    GetHostColBounds(mi, cols, c, cL, cR);
                    if (rc.left + 20 < cR && rc.right - 20 > cR) {
                        needsRescue = true;
                        break;
                    }
                }
            }
        }
    }

    if (needsRescue) {
        GatherCtx* ctx = (GatherCtx*)lParam;
        int cwW = ctx->targetWork.right - ctx->targetWork.left;
        int cwH = ctx->targetWork.bottom - ctx->targetWork.top;
        int nw = MinL(w, cwW - 40);
        int nh = MinL(h, cwH - 40);
        int step = (ctx->movedCount % 6) * 26;
        int nx = ctx->targetWork.left + (cwW - nw) / 2 + step;
        int ny = ctx->targetWork.top  + (cwH - nh) / 2 + step;
        SetPropW(hwnd, L"SSM_Col", (HANDLE)(ULONG_PTR)(ctx->targetCol + 1));
        SetWindowPos(hwnd, NULL, nx, ny, nw, nh, SWP_NOZORDER | SWP_NOACTIVATE);
        ctx->movedCount++;
    }
    return TRUE;
}

static void HandleGatherWindowsHotkey() {
    POINT pt;
    if (!GetCursorPos(&pt)) { pt.x = 100; pt.y = 100; }
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    if (!hMon) return;
    MONITORINFOEXW full;
    ZeroMemory(&full, sizeof(full));
    full.cbSize = sizeof(full);
    if (!GetMonitorInfoW(hMon, &full)) return;

    GatherCtx ctx;
    ctx.movedCount = 0;
    int cols = GetHostSurroundCols(full);
    if (cols > 1) {
        ctx.targetCol = HostXToCol(pt.x, full, cols);
        GetHostColWorkRect(full, cols, ctx.targetCol, ctx.targetWork);
    } else {
        ctx.targetCol = 0;
        ctx.targetWork = full.rcWork;
    }
    EnumWindows(GatherWindowsEnumProc, (LPARAM)&ctx);
}

// --- Instant Responsive Auto-Hide Taskbar Engine (Zero Hover Delay, Anti-Buried Wake & No Slide Lag) ---
static DWORD g_lastAutoHideCheckTick = 0;
static bool  g_cachedOsAutoHideOn    = false;
static DWORD g_lastEdgeWakeRetryTick = 0;

static void WriteBackupInt(const wchar_t* key, int val) {
    if (!g_backupIniPath[0]) return;
    wchar_t buf[32];
    _itow_s(val, buf, 10);
    WritePrivateProfileStringW(L"SavedOsTaskbar", key, buf, g_backupIniPath);
}

static void BroadcastTraySettingsChange() {
    DWORD_PTR res = 0;
    HWND hTray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (hTray) {
        SendMessageTimeoutW(hTray, WM_SETTINGCHANGE, 0, (LPARAM)L"TraySettings",
                            SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 150, &res);
    }
    HWND hSec = NULL;
    while ((hSec = FindWindowExW(NULL, hSec, L"Shell_SecondaryTrayWnd", NULL)) != NULL) {
        SendMessageTimeoutW(hSec, WM_SETTINGCHANGE, 0, (LPARAM)L"TraySettings",
                            SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 100, &res);
    }
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"TraySettings",
                        SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 80, &res);
}

static void ApplyOrRestoreOsTaskbarDelays(bool wantFast) {
    if (!g_backupIniPath[0]) return;
    int backedUp = GetPrivateProfileIntW(L"SavedOsTaskbar", L"BackedUp", 0, g_backupIniPath);

    if (wantFast) {
        if (backedUp == 0) {
            DWORD origHover = 400;
            SystemParametersInfoW(0x0066 /* SPI_GETMOUSEHOVERTIME */, 0, &origHover, 0);

            int hasAnim = 0, origAnim = 1;
            int hasExt  = 0, origExt  = 400;
            HKEY hKey = NULL;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
                DWORD val = 0, cb = sizeof(val), type = 0;
                if (RegQueryValueExW(hKey, L"TaskbarAnimations", NULL, &type, (LPBYTE)&val, &cb) == ERROR_SUCCESS && type == REG_DWORD) {
                    hasAnim  = 1;
                    origAnim = (int)val;
                }
                cb = sizeof(val); type = 0;
                if (RegQueryValueExW(hKey, L"ExtendedUIHoverTime", NULL, &type, (LPBYTE)&val, &cb) == ERROR_SUCCESS && type == REG_DWORD) {
                    hasExt  = 1;
                    origExt = (int)val;
                }
                RegCloseKey(hKey);
            }

            WriteBackupInt(L"OrigMouseHoverTime",         (int)origHover);
            WriteBackupInt(L"HasOrigTaskbarAnimations",   hasAnim);
            WriteBackupInt(L"OrigTaskbarAnimations",      origAnim);
            WriteBackupInt(L"HasOrigExtendedUIHoverTime", hasExt);
            WriteBackupInt(L"OrigExtendedUIHoverTime",    origExt);
            WriteBackupInt(L"BackedUp",                   1);
        }

        bool changed = false;
        DWORD curHover = 400;
        if (SystemParametersInfoW(0x0066 /* SPI_GETMOUSEHOVERTIME */, 0, &curHover, 0) && curHover != 20) {
            SystemParametersInfoW(0x0067 /* SPI_SETMOUSEHOVERTIME */, 20, NULL, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
            changed = true;
        }

        DWORD wantAnimReg = (g_hcfg.taskbarAnimMs <= 1) ? 0u : 1u;
        HKEY hKey = NULL;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                            0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS) {
            DWORD curVal = 999, cb = sizeof(curVal), one = 1;
            if (RegQueryValueExW(hKey, L"TaskbarAnimations", NULL, NULL, (LPBYTE)&curVal, &cb) != ERROR_SUCCESS || curVal != wantAnimReg) {
                RegSetValueExW(hKey, L"TaskbarAnimations", 0, REG_DWORD, (const BYTE*)&wantAnimReg, sizeof(wantAnimReg));
                changed = true;
            }
            cb = sizeof(curVal);
            if (RegQueryValueExW(hKey, L"ExtendedUIHoverTime", NULL, NULL, (LPBYTE)&curVal, &cb) != ERROR_SUCCESS || curVal != 1) {
                RegSetValueExW(hKey, L"ExtendedUIHoverTime", 0, REG_DWORD, (const BYTE*)&one, sizeof(one));
                changed = true;
            }
            RegCloseKey(hKey);
        }
        if (changed) {
            BroadcastTraySettingsChange();
        }
    } else if (backedUp != 0) {
        int origHover = GetPrivateProfileIntW(L"SavedOsTaskbar", L"OrigMouseHoverTime", 400, g_backupIniPath);
        int hasAnim   = GetPrivateProfileIntW(L"SavedOsTaskbar", L"HasOrigTaskbarAnimations", 1, g_backupIniPath);
        int origAnim  = GetPrivateProfileIntW(L"SavedOsTaskbar", L"OrigTaskbarAnimations", 1, g_backupIniPath);
        int hasExt    = GetPrivateProfileIntW(L"SavedOsTaskbar", L"HasOrigExtendedUIHoverTime", 0, g_backupIniPath);
        int origExt   = GetPrivateProfileIntW(L"SavedOsTaskbar", L"OrigExtendedUIHoverTime", 400, g_backupIniPath);

        if (origHover < 10 || origHover > 5000) origHover = 400;
        SystemParametersInfoW(0x0067 /* SPI_SETMOUSEHOVERTIME */, (UINT)origHover, NULL, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);

        HKEY hKey = NULL;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS) {
            if (hasAnim) {
                DWORD v = (DWORD)origAnim;
                RegSetValueExW(hKey, L"TaskbarAnimations", 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
            } else {
                RegDeleteValueW(hKey, L"TaskbarAnimations");
            }
            if (hasExt) {
                DWORD v = (DWORD)origExt;
                RegSetValueExW(hKey, L"ExtendedUIHoverTime", 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
            } else {
                RegDeleteValueW(hKey, L"ExtendedUIHoverTime");
            }
            RegCloseKey(hKey);
        }
        WriteBackupInt(L"BackedUp", 0);
        BroadcastTraySettingsChange();
    }
}

static void SyncFastTaskbarResponsiveness() {
    bool active = (g_hcfg.enabled && g_hcfg.fastTaskbar);
    ApplyOrRestoreOsTaskbarDelays(active);
    if (g_hTrayWnd) {
        if (active) {
            SetTimer(g_hTrayWnd, TIMER_TASKBAR_WAKE, 20, NULL);
        } else {
            KillTimer(g_hTrayWnd, TIMER_TASKBAR_WAKE);
            g_lastEdgeWakeRetryTick = 0;
        }
    }
}

static HWND FindTaskbarForMonitor(HMONITOR hTargetMon) {
    if (!hTargetMon) return NULL;
    HWND hPrim = FindWindowW(L"Shell_TrayWnd", NULL);
    if (hPrim && MonitorFromWindow(hPrim, MONITOR_DEFAULTTONEAREST) == hTargetMon) {
        return hPrim;
    }
    HWND hSec = NULL;
    while ((hSec = FindWindowExW(NULL, hSec, L"Shell_SecondaryTrayWnd", NULL)) != NULL) {
        if (MonitorFromWindow(hSec, MONITOR_DEFAULTTONEAREST) == hTargetMon) {
            return hSec;
        }
    }
    return NULL;
}

static bool IsTrueFullscreenCoveringMonitor(HMONITOR hMon, const RECT& monRc, HWND hTray) {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == hTray || fg == g_hTrayWnd || fg == g_hSettingsWnd) return false;
    HWND root = GetAncestor(fg, GA_ROOT);
    if (root) fg = root;
    LONG style = GetWindowLongW(fg, GWL_STYLE);
    if (IsHostDesktopMaximizedStyle(style) || (style & WS_MINIMIZE)) return false;

    wchar_t cls[64];
    cls[0] = L'\0';
    if (GetClassNameW(fg, cls, 64) > 0) {
        if (_wcsicmp(cls, L"Progman") == 0 || _wcsicmp(cls, L"WorkerW") == 0 ||
            _wcsicmp(cls, L"Shell_TrayWnd") == 0 || _wcsicmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
            _wcsicmp(cls, L"Windows.UI.Core.CoreWindow") == 0 ||
            _wcsicmp(cls, L"XamlExplorerHostIslandWindow") == 0) {
            return false;
        }
    }
    if (MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST) != hMon) return false;
    RECT rc;
    if (!GetWindowRect(fg, &rc)) return false;
    if ((style & WS_CAPTION) == WS_CAPTION) return false;
    // Also detect single-column frameless fullscreen (e.g. YouTube / F11 on 1 Surround monitor) intersecting cursor
    POINT pt;
    bool coversHeight = (rc.top <= monRc.top && rc.bottom >= monRc.bottom);
    if (!coversHeight) return false;
    if (rc.left <= monRc.left && rc.right >= monRc.right) return true;
    if (GetCursorPos(&pt) && pt.x >= rc.left && pt.x < rc.right) return true;
    return false;
}

static bool IsTaskbarEffectivelyCollapsed(HWND hTray, const RECT& tr, const RECT& monRc) {
    int tbW = tr.right - tr.left;
    int tbH = tr.bottom - tr.top;
    if (tbW <= 0 || tbH <= 0) return true;

    // Classic Win10 / legacy TrayUI slide moves HWND mostly off-screen
    RECT overlap;
    if (!IntersectRect(&overlap, &tr, &monRc)) return true;
    int visW = overlap.right - overlap.left;
    int visH = overlap.bottom - overlap.top;
    if (visH < tbH / 2 || visW < tbW / 2) return true;

    // Windows 11 24H2-26H2 XAML ShyTaskbar keeps HWND 48px tall on-screen and clips SetWindowRgn to 2px ScreenEdgeStroke when collapsed
    RECT rgnBox;
    ZeroMemory(&rgnBox, sizeof(rgnBox));
    int rgnType = GetWindowRgnBox(hTray, &rgnBox);
    if (rgnType == SIMPLEREGION || rgnType == COMPLEXREGION) {
        int rgnW = rgnBox.right - rgnBox.left;
        int rgnH = rgnBox.bottom - rgnBox.top;
        if ((tbW >= tbH && rgnH < tbH / 2) || (tbH > tbW && rgnW < tbW / 2)) {
            return true;
        }
    }
    return false;
}

static void StepFastTaskbarEdgeWake() {
    if (!g_hcfg.enabled || !g_hcfg.fastTaskbar) return;

    DWORD now = GetTickCount();
    if (g_lastAutoHideCheckTick == 0 || (now - g_lastAutoHideCheckTick) > 1500) {
        g_lastAutoHideCheckTick = now;
        APPBARDATA abd;
        ZeroMemory(&abd, sizeof(abd));
        abd.cbSize = sizeof(abd);
        g_cachedOsAutoHideOn = ((SHAppBarMessage(ABM_GETSTATE, &abd) & ABS_AUTOHIDE) != 0);
    }
    if (!g_cachedOsAutoHideOn) return;

    // Never wake while dragging, clicking, or resizing
    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 || (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0) {
        return;
    }

    POINT pt;
    if (!GetCursorPos(&pt)) return;
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONULL);
    if (!hMon) return;

    MONITORINFOEXW mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) return;

    HWND hTray = FindTaskbarForMonitor(hMon);
    if (!hTray) return;

    RECT tr;
    if (!GetWindowRect(hTray, &tr)) return;

    int trayW = tr.right - tr.left;
    int trayH = tr.bottom - tr.top;
    int monW  = mi.rcMonitor.right - mi.rcMonitor.left;
    int monH  = mi.rcMonitor.bottom - mi.rcMonitor.top;
    int edge  = 0;
    if (trayW >= trayH) {
        int midY = (tr.top + tr.bottom) / 2;
        edge = (midY < mi.rcMonitor.top + monH / 2) ? 1 : 0;
    } else {
        int midX = (tr.left + tr.right) / 2;
        edge = (midX < mi.rcMonitor.left + monW / 2) ? 2 : 3;
    }

    bool atWakeEdge = false;
    const LONG kWakePx = 2;
    switch (edge) {
        case 0: atWakeEdge = (pt.y >= mi.rcMonitor.bottom - kWakePx && pt.y <= mi.rcMonitor.bottom); break;
        case 1: atWakeEdge = (pt.y >= mi.rcMonitor.top && pt.y <= mi.rcMonitor.top + kWakePx); break;
        case 2: atWakeEdge = (pt.x >= mi.rcMonitor.left && pt.x <= mi.rcMonitor.left + kWakePx); break;
        case 3: atWakeEdge = (pt.x >= mi.rcMonitor.right - kWakePx && pt.x <= mi.rcMonitor.right); break;
    }

    if (!atWakeEdge) {
        g_lastEdgeWakeRetryTick = 0;
        return;
    }

    if (IsTrueFullscreenCoveringMonitor(hMon, mi.rcMonitor, hTray)) return;

    if (g_lastEdgeWakeRetryTick == 0 || (now - g_lastEdgeWakeRetryTick) >= 120) {
        g_lastEdgeWakeRetryTick = now ? now : 1;
        if (IsTaskbarEffectivelyCollapsed(hTray, tr, mi.rcMonitor)) {
            HWND hHit = WindowFromPoint(pt);
            HWND hHitRoot = hHit ? GetAncestor(hHit, GA_ROOT) : NULL;
            if (hHitRoot != hTray) {
                SetWindowPos(hTray, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOSENDCHANGING | SWP_ASYNCWINDOWPOS);
            }
            PostMessageW(hTray, WM_TIMER, 3, 0);
        }
    }
}

// --- ibik ASTER Hotplug Monitor Wake Engine v2.5.6 ---
// Architecture (Root-Cause Verified on Windows 11 26H2 + ibik ASTER v2.70.4 + RTX 3060):
// 1. Elevated Session 1 WDDM Master ONLY: All WDDM QueryDisplayConfig/SetDisplayConfig mode switches execute
//    exclusively on Session 1's interactive GUI thread using the exact Windows 11 SettingsHandlers_PCDisplay.dll
//    virtual-mode-aware CCD pipeline (QDC 0x52 + non-overlapping sourceMode layout + SDC 0x280A0 / 0x284A0),
//    which commits cleanly with ERROR_SUCCESS (0) while mutenx.sys preserves independent (0,0) workplace origins.
// 2. Zero CDS_RESET & Zero dxva2.dll: Never calls ChangeDisplaySettings*(..., CDS_RESET) (which evicted ASTER's
//    secondary VidPN path np=2->1 during cable unplug and broke Ctrl+Shift+Win+B) and never touches dxva2.dll
//    DDC/CI over dark DisplayPort AUX channels (which stalled wake threads for 5 minutes).
// 3. Strict Physical Plug Guard + Auto-Reactivation: Fast 300 ms WDDM QDC_ALL_PATHS targetAvailable sensor
//    ignores unplug bounces whenever non-Surround targetAvailable == 0, suppresses post-mode-switch DisplayPort
//    HDAudio ELD re-enumeration bounces unless an actual physical unplug (1->0) occurred, and automatically
//    re-activates any available-but-inactive non-Surround target before performing the 60.000 Hz (3.8 s hold)
//    -> exact rational high-Hz (e.g. 239999/1000 = 239.999 Hz) link-training handshake.

struct KnownTargetKey {
    LONG   adapterHigh;
    DWORD  adapterLow;
    UINT32 targetId;
};

struct WddmNonSurroundSnapshot {
    bool   queryOk;
    LUID   surroundAdapter;
    UINT32 surroundTargetId;
    bool   hasSurroundActive;

    int    availNonSurroundCount;
    LUID   availAdapters[16];
    UINT32 availTargetIds[16];

    int    activeNonSurroundCount;
    UINT32 activeTargetId;
    UINT32 activeSourceId;
    LUID   activeAdapter;
    DWORD  activeWidth;
    DWORD  activeHeight;
    UINT32 activeNum;
    UINT32 activeDen;
    DWORD  activeHz;
    bool   activeTargetAvailable;
};

static KnownTargetKey g_knownAvailNonSurround[16];
static int            g_knownAvailNonSurroundCount      = -1;
static UINT32         g_cachedSurroundTargetId          = 0;
static LUID           g_cachedSurroundAdapter           = { 0, 0 };
static volatile LONG  g_asterWakeRunning                = 0;
static volatile LONG  g_asterWakeRescan                 = 0;
static volatile LONG  g_sawPhysicalUnplugSinceLastWake  = 1;
static volatile LONG  g_pendingAsterWorkplaceStartHz    = 0;
static volatile DWORD g_lastSuccessfulWakeDoneTick      = 0;
static HANDLE         g_hGlobalQuitEvent                = NULL;
static HANDLE         g_hRequestWakeEvent               = NULL;
static HANDLE         g_hRepaintDesktopEvent            = NULL;
static HANDLE         g_hStopLocalGuardEvent            = NULL;
static bool           g_isAsterGuardMode                = false;

static bool SameAdapterLuid(const LUID& a, const LUID& b) {
    return (a.LowPart == b.LowPart && a.HighPart == b.HighPart);
}

static bool IsSecondarySessionAtLockScreen() {
    DWORD mySid = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &mySid);
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe;
    ZeroMemory(&pe, sizeof(pe));
    pe.dwSize = sizeof(pe);
    bool foundLockScreen = false;
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"LogonUI.exe") == 0) {
                DWORD sid = 0;
                if (ProcessIdToSessionId(pe.th32ProcessID, &sid) && sid > 0 && sid != mySid) {
                    foundLockScreen = true;
                    break;
                }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
    return foundLockScreen;
}

static void InitSharedProgramDataPaths() {
    wchar_t pd[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH);
    if (n > 0 && n < MAX_PATH - 40) {
        swprintf_s(g_sharedDirPath,      MAX_PATH, L"%s\\SurroundSplit\\", pd);
        swprintf_s(g_sharedIniPath,      MAX_PATH, L"%s\\SurroundSplit\\config.ini", pd);
        swprintf_s(g_sharedStateIniPath, MAX_PATH, L"%s\\SurroundSplit\\state.ini", pd);
        swprintf_s(g_sharedLogPath,      MAX_PATH, L"%s\\SurroundSplit\\aster_wake.log", pd);
    }
}

static void AppendAsterWakeLog(const wchar_t* fmt, ...) {
    if (!g_sharedLogPath[0]) return;
    if (GetFileAttributesW(g_sharedDirPath) == INVALID_FILE_ATTRIBUTES) {
        CreateDirectoryW(g_sharedDirPath, NULL);
    }
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExW(g_sharedLogPath, GetFileExInfoStandard, &fad) && fad.nFileSizeLow > 65536) {
        wchar_t oldLog[MAX_PATH];
        swprintf_s(oldLog, MAX_PATH, L"%s.old", g_sharedLogPath);
        MoveFileExW(g_sharedLogPath, oldLog, MOVEFILE_REPLACE_EXISTING);
    }
    SYSTEMTIME st;
    GetLocalTime(&st);
    DWORD pid = GetCurrentProcessId();
    DWORD sid = 0;
    ProcessIdToSessionId(pid, &sid);
    wchar_t msg[768];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(msg, 768, _TRUNCATE, fmt, args);
    va_end(args);
    wchar_t line[960];
    swprintf_s(line, 960, L"[%04u-%02u-%02u %02u:%02u:%02u.%03u][S%lu:P%lu] %s\r\n",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
               (unsigned long)sid, (unsigned long)pid, msg);
    char utf8[1920];
    int cb = WideCharToMultiByte(CP_UTF8, 0, line, -1, utf8, (int)sizeof(utf8), NULL, NULL);
    if (cb > 1) {
        HANDLE hFile = CreateFileW(g_sharedLogPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hFile != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(hFile, utf8, (DWORD)(cb - 1), &written, NULL);
            CloseHandle(hFile);
        }
    }
}

static HANDLE OpenOrCreateCrossSessionEvent(const wchar_t* globalName, const wchar_t* localFallback, BOOL manualReset = FALSE) {
    SECURITY_DESCRIPTOR sd;
    SECURITY_ATTRIBUTES sa;
    ZeroMemory(&sd, sizeof(sd));
    ZeroMemory(&sa, sizeof(sa));
    HANDLE hEv = NULL;
    if (InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) &&
        SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE)) {
        sa.nLength = sizeof(sa);
        sa.lpSecurityDescriptor = &sd;
        sa.bInheritHandle = FALSE;
        hEv = CreateEventW(&sa, manualReset, FALSE, globalName);
    }
    if (!hEv) hEv = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, globalName);
    if (!hEv && localFallback) hEv = CreateEventW(NULL, manualReset, FALSE, localFallback);
    return hEv;
}

static bool IsModeSurroundSpan(DWORD w, DWORD h, int minSurroundW) {
    return (w >= (DWORD)minSurroundW && h > 0 && w >= h * 2);
}

static void WriteStateHzKeyBoth(const wchar_t* primaryStateIni, const wchar_t* key, DWORD hz) {
    if (hz <= 60 || hz > 600 || !key || !key[0]) return;
    wchar_t valBuf[16];
    _ultow_s(hz, valBuf, 10);
    if (primaryStateIni && primaryStateIni[0]) {
        WritePrivateProfileStringW(L"MonitorHz", key, valBuf, primaryStateIni);
    }
    if (g_sharedStateIniPath[0] && (!primaryStateIni || _wcsicmp(primaryStateIni, g_sharedStateIniPath) != 0) &&
        GetFileAttributesW(g_sharedDirPath) != INVALID_FILE_ATTRIBUTES) {
        WritePrivateProfileStringW(L"MonitorHz", key, valBuf, g_sharedStateIniPath);
    }
}

static UINT ReadStateHzKeyBoth(const wchar_t* primaryStateIni, const wchar_t* key) {
    UINT hz = 0;
    if (g_sharedStateIniPath[0]) {
        hz = GetPrivateProfileIntW(L"MonitorHz", key, 0, g_sharedStateIniPath);
    }
    if (hz <= 60 && primaryStateIni && primaryStateIni[0]) {
        hz = GetPrivateProfileIntW(L"MonitorHz", key, 0, primaryStateIni);
    }
    return hz;
}

static void WriteStateUintBothAllowZero(const wchar_t* primaryStateIni, const wchar_t* section, const wchar_t* key, UINT32 val) {
    if (!section || !key || !key[0]) return;
    wchar_t valBuf[24];
    _ultow_s((unsigned long)val, valBuf, 10);
    if (primaryStateIni && primaryStateIni[0]) {
        WritePrivateProfileStringW(section, key, valBuf, primaryStateIni);
    }
    if (g_sharedStateIniPath[0] && (!primaryStateIni || _wcsicmp(primaryStateIni, g_sharedStateIniPath) != 0) &&
        GetFileAttributesW(g_sharedDirPath) != INVALID_FILE_ATTRIBUTES) {
        WritePrivateProfileStringW(section, key, valBuf, g_sharedStateIniPath);
    }
}

static void WriteStateUintBoth(const wchar_t* primaryStateIni, const wchar_t* section, const wchar_t* key, UINT32 val) {
    if (val == 0) return;
    WriteStateUintBothAllowZero(primaryStateIni, section, key, val);
}

static UINT32 ReadStateUintBoth(const wchar_t* primaryStateIni, const wchar_t* section, const wchar_t* key, UINT32 defVal = 0) {
    UINT val = 0xFFFFFFFFu;
    if (g_sharedStateIniPath[0]) {
        val = GetPrivateProfileIntW(section, key, 0xFFFFFFFFu, g_sharedStateIniPath);
    }
    if (val == 0xFFFFFFFFu && primaryStateIni && primaryStateIni[0]) {
        val = GetPrivateProfileIntW(section, key, 0xFFFFFFFFu, primaryStateIni);
    }
    return (val == 0xFFFFFFFFu) ? defVal : (UINT32)val;
}

static void SaveTargetGeometryToState(const wchar_t* stateIni, UINT32 targetId, UINT32 srcId, DWORD w, DWORD h) {
    if (targetId == 0 || w == 0 || h == 0) return;
    wchar_t kW[64], kH[64], kS[64];
    swprintf_s(kW, 64, L"LastWidth_%X", targetId);
    swprintf_s(kH, 64, L"LastHeight_%X", targetId);
    swprintf_s(kS, 64, L"LastSrcId_%X", targetId);
    WriteStateUintBoth(stateIni, L"MonitorHz", kW, (UINT32)w);
    WriteStateUintBoth(stateIni, L"MonitorHz", kH, (UINT32)h);
    WriteStateUintBothAllowZero(stateIni, L"MonitorHz", kS, srcId);
}

static void LoadSavedTargetGeometry(const wchar_t* stateIni, UINT32 targetId, DWORD& outW, DWORD& outH, UINT32& outPrefSrcId) {
    wchar_t kW[64], kH[64], kS[64];
    swprintf_s(kW, 64, L"LastWidth_%X", targetId);
    swprintf_s(kH, 64, L"LastHeight_%X", targetId);
    swprintf_s(kS, 64, L"LastSrcId_%X", targetId);
    DWORD w = (DWORD)ReadStateUintBoth(stateIni, L"MonitorHz", kW, 1920u);
    DWORD h = (DWORD)ReadStateUintBoth(stateIni, L"MonitorHz", kH, 1080u);
    UINT32 s = ReadStateUintBoth(stateIni, L"MonitorHz", kS, 1u);
    if (w < 640 || w > 16384) w = 1920;
    if (h < 480 || h > 8192)  h = 1080;
    if (s > 15) s = 1;
    outW = w;
    outH = h;
    outPrefSrcId = s;
}

static void SaveWddmExactRationalToState(const wchar_t* stateIni, UINT32 targetId, DWORD w, DWORD h, UINT32 num, UINT32 den) {
    if (den == 0 || num == 0 || w == 0 || h == 0) return;
    DWORD hz = (DWORD)(((unsigned long long)num + (den / 2)) / den);
    if (hz <= 60 || hz > 600) return;
    wchar_t kTNum[64], kTDen[64], kRNum[64], kRDen[64];
    swprintf_s(kTNum, 64, L"TargetNum_%X_%lux%lu", targetId, (unsigned long)w, (unsigned long)h);
    swprintf_s(kTDen, 64, L"TargetDen_%X_%lux%lu", targetId, (unsigned long)w, (unsigned long)h);
    swprintf_s(kRNum, 64, L"ResNum_%lux%lu", (unsigned long)w, (unsigned long)h);
    swprintf_s(kRDen, 64, L"ResDen_%lux%lu", (unsigned long)w, (unsigned long)h);
    WriteStateUintBoth(stateIni, L"MonitorHz", kTNum, num);
    WriteStateUintBoth(stateIni, L"MonitorHz", kTDen, den);
    WriteStateUintBoth(stateIni, L"MonitorHz", kRNum, num);
    WriteStateUintBoth(stateIni, L"MonitorHz", kRDen, den);
}

static void ResolveWddmDesiredRational(const wchar_t* stateIni, UINT32 targetId, DWORD w, DWORD h, DWORD desiredHz, UINT32& outNum, UINT32& outDen) {
    outNum = desiredHz * 1000u;
    outDen = 1000u;
    if (desiredHz <= 62 || w == 0 || h == 0) return;
    wchar_t kTNum[64], kTDen[64], kRNum[64], kRDen[64];
    swprintf_s(kTNum, 64, L"TargetNum_%X_%lux%lu", targetId, (unsigned long)w, (unsigned long)h);
    swprintf_s(kTDen, 64, L"TargetDen_%X_%lux%lu", targetId, (unsigned long)w, (unsigned long)h);
    UINT32 n = ReadStateUintBoth(stateIni, L"MonitorHz", kTNum, 0);
    UINT32 d = ReadStateUintBoth(stateIni, L"MonitorHz", kTDen, 0);
    if (n == 0 || d == 0) {
        swprintf_s(kRNum, 64, L"ResNum_%lux%lu", (unsigned long)w, (unsigned long)h);
        swprintf_s(kRDen, 64, L"ResDen_%lux%lu", (unsigned long)w, (unsigned long)h);
        n = ReadStateUintBoth(stateIni, L"MonitorHz", kRNum, 0);
        d = ReadStateUintBoth(stateIni, L"MonitorHz", kRDen, 0);
    }
    if (n > 0 && d > 0) {
        DWORD approx = (DWORD)(((unsigned long long)n + (d / 2)) / d);
        DWORD diff = (approx > desiredHz) ? (approx - desiredHz) : (desiredHz - approx);
        if (diff <= 1) {
            outNum = n;
            outDen = d;
        }
    }
}

static void ExtractPathWidthHeightAndRate(
    UINT32 qFlags,
    const DISPLAYCONFIG_PATH_INFO& path,
    UINT32 nm,
    const DISPLAYCONFIG_MODE_INFO* modes,
    DWORD& outW,
    DWORD& outH,
    UINT32& outNum,
    UINT32& outDen)
{
    outW = 0; outH = 0;
    bool isVirt = ((qFlags & 0x00000010u) != 0);
    UINT32 smIdx = isVirt ? ((path.sourceInfo.modeInfoIdx >> 16) & 0xFFFFu) : path.sourceInfo.modeInfoIdx;
    UINT32 tmIdx = isVirt ? ((path.targetInfo.modeInfoIdx >> 16) & 0xFFFFu) : path.targetInfo.modeInfoIdx;

    if (smIdx != 0xFFFFu && smIdx < nm && (UINT32)modes[smIdx].infoType == 1u) {
        outW = modes[smIdx].sourceMode.width;
        outH = modes[smIdx].sourceMode.height;
    }
    if ((outW == 0 || outH == 0) && tmIdx != 0xFFFFu && tmIdx < nm && (UINT32)modes[tmIdx].infoType == 2u) {
        outW = modes[tmIdx].targetMode.targetVideoSignalInfo.activeSize.cx;
        outH = modes[tmIdx].targetMode.targetVideoSignalInfo.activeSize.cy;
    }
    if (outW == 0 || outH == 0) {
        for (UINT32 m = 0; m < nm; ++m) {
            if ((UINT32)modes[m].infoType == 1u &&
                modes[m].id == path.sourceInfo.id &&
                SameAdapterLuid(modes[m].adapterId, path.sourceInfo.adapterId)) {
                outW = modes[m].sourceMode.width;
                outH = modes[m].sourceMode.height;
                break;
            }
        }
    }

    outNum = path.targetInfo.refreshRate.Numerator;
    outDen = path.targetInfo.refreshRate.Denominator;
    if (outDen == 0 && tmIdx != 0xFFFFu && tmIdx < nm && (UINT32)modes[tmIdx].infoType == 2u) {
        outNum = modes[tmIdx].targetMode.targetVideoSignalInfo.vSyncFreq.Numerator;
        outDen = modes[tmIdx].targetMode.targetVideoSignalInfo.vSyncFreq.Denominator;
    }
}

static bool InspectWddmNonSurroundState(const wchar_t* stateIni, int minSurroundW, WddmNonSurroundSnapshot& out, bool saveHighHzToState) {
    ZeroMemory(&out, sizeof(out));
    const UINT32 kTryFlags[2] = { 0x00000051u /* QDC_ALL_PATHS | VIRTUAL_MODE | VIRTUAL_REFRESH */, QDC_ALL_PATHS };
    for (int fIdx = 0; fIdx < 2; ++fIdx) {
        UINT32 qFlags = kTryFlags[fIdx];
        UINT32 np = 0, nm = 0;
        if (GetDisplayConfigBufferSizes(qFlags, &np, &nm) != ERROR_SUCCESS || np == 0) continue;
        DISPLAYCONFIG_PATH_INFO* paths = (DISPLAYCONFIG_PATH_INFO*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, np * sizeof(DISPLAYCONFIG_PATH_INFO));
        DISPLAYCONFIG_MODE_INFO* modes = (DISPLAYCONFIG_MODE_INFO*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (nm > 0 ? nm : 1) * sizeof(DISPLAYCONFIG_MODE_INFO));
        if (!paths || !modes) {
            if (paths) HeapFree(GetProcessHeap(), 0, paths);
            if (modes) HeapFree(GetProcessHeap(), 0, modes);
            continue;
        }
        if (QueryDisplayConfig(qFlags, &np, paths, &nm, modes, NULL) == ERROR_SUCCESS) {
            out.queryOk = true;
            for (UINT32 i = 0; i < np; ++i) {
                if (!(paths[i].flags & DISPLAYCONFIG_PATH_ACTIVE)) continue;
                DWORD w = 0, h = 0;
                UINT32 num = 0, den = 0;
                ExtractPathWidthHeightAndRate(qFlags, paths[i], nm, modes, w, h, num, den);
                bool isSurr = IsModeSurroundSpan(w, h, minSurroundW) ||
                              (g_cachedSurroundTargetId != 0 &&
                               paths[i].targetInfo.id == g_cachedSurroundTargetId &&
                               SameAdapterLuid(paths[i].targetInfo.adapterId, g_cachedSurroundAdapter) &&
                               w >= (DWORD)minSurroundW);
                if (isSurr) {
                    out.hasSurroundActive = true;
                    out.surroundTargetId  = paths[i].targetInfo.id;
                    out.surroundAdapter   = paths[i].targetInfo.adapterId;
                    g_cachedSurroundTargetId = out.surroundTargetId;
                    g_cachedSurroundAdapter  = out.surroundAdapter;
                    if (saveHighHzToState) {
                        WriteStateUintBoth(stateIni, L"Internal", L"SurroundTargetId", out.surroundTargetId);
                    }
                    continue;
                }
                if (w == 0 || h == 0) continue;

                DWORD hz = (den > 0) ? (DWORD)(((unsigned long long)num + (den / 2)) / den) : 0;
                if (out.activeNonSurroundCount == 0) {
                    out.activeTargetId        = paths[i].targetInfo.id;
                    out.activeSourceId        = paths[i].sourceInfo.id;
                    out.activeAdapter         = paths[i].targetInfo.adapterId;
                    out.activeWidth           = w;
                    out.activeHeight          = h;
                    out.activeNum             = num;
                    out.activeDen             = den;
                    out.activeHz              = hz;
                    out.activeTargetAvailable = (paths[i].targetInfo.targetAvailable != FALSE);
                }
                ++out.activeNonSurroundCount;

                if (saveHighHzToState) {
                    SaveTargetGeometryToState(stateIni, paths[i].targetInfo.id, paths[i].sourceInfo.id, w, h);
                    if (hz > 60 && hz <= 600 && den > 0) {
                        wchar_t tgtKey[64], resKey[64];
                        swprintf_s(tgtKey, 64, L"Target_%X_%lux%lu", paths[i].targetInfo.id, (unsigned long)w, (unsigned long)h);
                        swprintf_s(resKey, 64, L"Res_%lux%lu", (unsigned long)w, (unsigned long)h);
                        WriteStateHzKeyBoth(stateIni, tgtKey, hz);
                        WriteStateHzKeyBoth(stateIni, resKey, hz);
                        SaveWddmExactRationalToState(stateIni, paths[i].targetInfo.id, w, h, num, den);
                    }
                }
            }

            if (!out.hasSurroundActive) {
                if (g_cachedSurroundTargetId == 0) {
                    g_cachedSurroundTargetId = ReadStateUintBoth(stateIni, L"Internal", L"SurroundTargetId", 0);
                }
                out.surroundTargetId = g_cachedSurroundTargetId;
                out.surroundAdapter  = g_cachedSurroundAdapter;
            }

            for (UINT32 i = 0; i < np && out.availNonSurroundCount < 16; ++i) {
                if (!paths[i].targetInfo.targetAvailable) continue;
                UINT32 tid = paths[i].targetInfo.id;
                LUID   adp = paths[i].targetInfo.adapterId;
                if (out.surroundTargetId != 0 && tid == out.surroundTargetId) {
                    if (!out.hasSurroundActive || SameAdapterLuid(adp, out.surroundAdapter)) {
                        continue;
                    }
                }
                bool dup = false;
                for (int k = 0; k < out.availNonSurroundCount; ++k) {
                    if (out.availTargetIds[k] == tid && SameAdapterLuid(out.availAdapters[k], adp)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    out.availAdapters[out.availNonSurroundCount]  = adp;
                    out.availTargetIds[out.availNonSurroundCount] = tid;
                    ++out.availNonSurroundCount;
                }
            }
            HeapFree(GetProcessHeap(), 0, paths);
            HeapFree(GetProcessHeap(), 0, modes);
            return true;
        }
        HeapFree(GetProcessHeap(), 0, paths);
        HeapFree(GetProcessHeap(), 0, modes);
    }
    return false;
}

static void SnapshotNonSurroundMonitorHzInSession(const wchar_t* stateIni, int minSurroundW) {
    if (!g_isAsterGuardMode) {
        WddmNonSurroundSnapshot snap;
        InspectWddmNonSurroundState(stateIni, minSurroundW, snap, true);
    }
    DISPLAY_DEVICEW dd;
    for (DWORD iDev = 0; iDev < 32; ++iDev) {
        ZeroMemory(&dd, sizeof(dd));
        dd.cb = sizeof(dd);
        if (!EnumDisplayDevicesW(NULL, iDev, &dd, 0)) break;
        if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;
        if (dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) continue;
        DEVMODEW dm;
        ZeroMemory(&dm, sizeof(dm));
        dm.dmSize = sizeof(dm);
        if (!EnumDisplaySettingsExW(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm, 0)) continue;
        if (IsModeSurroundSpan(dm.dmPelsWidth, dm.dmPelsHeight, minSurroundW)) continue;
        if (dm.dmDisplayFrequency > 60 && dm.dmDisplayFrequency <= 600) {
            wchar_t resKey[64];
            swprintf_s(resKey, 64, L"Res_%lux%lu", (unsigned long)dm.dmPelsWidth, (unsigned long)dm.dmPelsHeight);
            WriteStateHzKeyBoth(stateIni, resKey, dm.dmDisplayFrequency);
        }
    }
}

static const PROPERTYKEY kPkeyAudioEndpointFormFactor = {
    { 0x1da5d803, 0xd492, 0x4edd, { 0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e } }, 0
};
static const PROPERTYKEY kPkeyDeviceFriendlyName = {
    { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14
};
static const PROPERTYKEY kPkeyDeviceInterfaceFriendlyName = {
    { 0x026e516e, 0xb814, 0x414b, { 0x83, 0xcd, 0x85, 0x6d, 0x6f, 0xef, 0x48, 0x22 } }, 2
};

struct KnownAudioJack {
    wchar_t id[160];
    DWORD   lastState;
    bool    isDisplayAudio;
};

class DisplayAudioHotplugClient : public IMMNotificationClient {
public:
    DisplayAudioHotplugClient() : m_ref(1), m_pEnum(NULL), m_count(0), m_notifyWnd(NULL) {
        InitializeCriticalSection(&m_cs);
        ZeroMemory(m_jacks, sizeof(m_jacks));
    }
    virtual ~DisplayAudioHotplugClient() {
        DeleteCriticalSection(&m_cs);
    }
    void Attach(IMMDeviceEnumerator* pEnum, HWND notifyWnd) {
        m_pEnum     = pEnum;
        m_notifyWnd = notifyWnd;
        SeedEndpoints();
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return (ULONG)InterlockedIncrement(&m_ref);
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = (ULONG)InterlockedDecrement(&m_ref);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) {
            *ppv = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = NULL;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR pwstrDeviceId, DWORD dwNewState) override {
        if (!pwstrDeviceId || !pwstrDeviceId[0]) return S_OK;
        bool shouldTrigger = false;
        EnterCriticalSection(&m_cs);
        int idx = FindOrAddLocked(pwstrDeviceId);
        if (idx >= 0) {
            DWORD prev = m_jacks[idx].lastState;
            m_jacks[idx].lastState = dwNewState;
            if (dwNewState == DEVICE_STATE_ACTIVE && !m_jacks[idx].isDisplayAudio) {
                DWORD stTmp = 0;
                m_jacks[idx].isDisplayAudio = InspectIsDisplayAudio(pwstrDeviceId, stTmp);
            }
            if (dwNewState == DEVICE_STATE_ACTIVE && prev != DEVICE_STATE_ACTIVE && m_jacks[idx].isDisplayAudio) {
                shouldTrigger = true;
            }
        }
        LeaveCriticalSection(&m_cs);
        if (shouldTrigger && m_notifyWnd && IsWindow(m_notifyWnd)) {
            PostMessageW(m_notifyWnd, WM_ASTER_HPD_ARRIVAL, 0, 0);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR pwstrDeviceId) override {
        if (pwstrDeviceId && pwstrDeviceId[0]) {
            EnterCriticalSection(&m_cs);
            FindOrAddLocked(pwstrDeviceId);
            LeaveCriticalSection(&m_cs);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }

private:
    static bool ContainsCaseInsensitive(const wchar_t* hay, const wchar_t* needle) {
        if (!hay || !needle) return false;
        size_t nLen = wcslen(needle);
        for (const wchar_t* p = hay; *p; ++p) {
            if (_wcsnicmp(p, needle, nLen) == 0) return true;
        }
        return false;
    }
    bool InspectIsDisplayAudio(LPCWSTR devId, DWORD& outState) {
        outState = 0;
        if (!m_pEnum || !devId) return false;
        IMMDevice* pDev = NULL;
        if (FAILED(m_pEnum->GetDevice(devId, &pDev)) || !pDev) return false;
        pDev->GetState(&outState);
        bool isDisp = false;
        IPropertyStore* pProps = NULL;
        if (SUCCEEDED(pDev->OpenPropertyStore(STGM_READ, &pProps)) && pProps) {
            PROPVARIANT pv;
            PropVariantInit(&pv);
            if (SUCCEEDED(pProps->GetValue(kPkeyAudioEndpointFormFactor, &pv))) {
                if (pv.vt == VT_UI4 && (pv.ulVal == 8 || pv.ulVal == 9)) isDisp = true;
            }
            PropVariantClear(&pv);
            if (!isDisp) {
                PropVariantInit(&pv);
                if (SUCCEEDED(pProps->GetValue(kPkeyDeviceInterfaceFriendlyName, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
                    if (ContainsCaseInsensitive(pv.pwszVal, L"NVIDIA High Definition Audio") ||
                        ContainsCaseInsensitive(pv.pwszVal, L"Display Audio") ||
                        ContainsCaseInsensitive(pv.pwszVal, L"AMD High Definition Audio") ||
                        ContainsCaseInsensitive(pv.pwszVal, L"HDMI") ||
                        ContainsCaseInsensitive(pv.pwszVal, L"DisplayPort")) {
                        isDisp = true;
                    }
                }
                PropVariantClear(&pv);
            }
            if (!isDisp) {
                PropVariantInit(&pv);
                if (SUCCEEDED(pProps->GetValue(kPkeyDeviceFriendlyName, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
                    if (ContainsCaseInsensitive(pv.pwszVal, L"NVIDIA High Definition Audio") ||
                        ContainsCaseInsensitive(pv.pwszVal, L"Display Audio") ||
                        ContainsCaseInsensitive(pv.pwszVal, L"HDMI") ||
                        ContainsCaseInsensitive(pv.pwszVal, L"DisplayPort")) {
                        isDisp = true;
                    }
                }
                PropVariantClear(&pv);
            }
            pProps->Release();
        }
        pDev->Release();
        return isDisp;
    }
    int FindOrAddLocked(LPCWSTR devId) {
        for (int i = 0; i < m_count; ++i) {
            if (_wcsicmp(m_jacks[i].id, devId) == 0) return i;
        }
        if (m_count >= 48) return -1;
        DWORD st = 0;
        bool isDisp = InspectIsDisplayAudio(devId, st);
        int idx = m_count++;
        wcsncpy_s(m_jacks[idx].id, 160, devId, _TRUNCATE);
        m_jacks[idx].lastState      = st;
        m_jacks[idx].isDisplayAudio = isDisp;
        return idx;
    }
    void SeedEndpoints() {
        if (!m_pEnum) return;
        IMMDeviceCollection* pCol = NULL;
        if (SUCCEEDED(m_pEnum->EnumAudioEndpoints(eRender,
            DEVICE_STATE_ACTIVE | DEVICE_STATE_UNPLUGGED | DEVICE_STATE_NOTPRESENT | DEVICE_STATE_DISABLED, &pCol)) && pCol) {
            UINT cnt = 0;
            pCol->GetCount(&cnt);
            EnterCriticalSection(&m_cs);
            for (UINT i = 0; i < cnt && m_count < 48; ++i) {
                IMMDevice* pDev = NULL;
                if (SUCCEEDED(pCol->Item(i, &pDev)) && pDev) {
                    LPWSTR pId = NULL;
                    if (SUCCEEDED(pDev->GetId(&pId)) && pId) {
                        FindOrAddLocked(pId);
                        CoTaskMemFree(pId);
                    }
                    pDev->Release();
                }
            }
            LeaveCriticalSection(&m_cs);
            pCol->Release();
        }
    }
    volatile LONG        m_ref;
    IMMDeviceEnumerator* m_pEnum;
    CRITICAL_SECTION     m_cs;
    KnownAudioJack       m_jacks[48];
    int                  m_count;
    HWND                 m_notifyWnd;
};

static IMMDeviceEnumerator*       g_pAudioEnum   = NULL;
static DisplayAudioHotplugClient* g_pAudioClient = NULL;
static bool                       g_comInited    = false;

static void StartDisplayAudioHotplugNotifier(HWND notifyWnd) {
    if (g_pAudioEnum || !notifyWnd) return;
    HRESULT hrCo = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hrCo)) g_comInited = true;
    IMMDeviceEnumerator* pEnum = NULL;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_INPROC_SERVER,
                                  __uuidof(IMMDeviceEnumerator), (void**)&pEnum);
    if (SUCCEEDED(hr) && pEnum) {
        DisplayAudioHotplugClient* client = new DisplayAudioHotplugClient();
        client->Attach(pEnum, notifyWnd);
        if (SUCCEEDED(pEnum->RegisterEndpointNotificationCallback(client))) {
            g_pAudioEnum   = pEnum;
            g_pAudioClient = client;
        } else {
            client->Release();
            pEnum->Release();
        }
    }
}

static void StopDisplayAudioHotplugNotifier() {
    if (g_pAudioEnum && g_pAudioClient) {
        g_pAudioEnum->UnregisterEndpointNotificationCallback(g_pAudioClient);
    }
    if (g_pAudioClient) { g_pAudioClient->Release(); g_pAudioClient = NULL; }
    if (g_pAudioEnum)   { g_pAudioEnum->Release();   g_pAudioEnum   = NULL; }
    if (g_comInited)    { CoUninitialize();          g_comInited    = false; }
}

static void AttachCurrentThreadToInputDesktop() {
    HDESK hDesk = OpenInputDesktop(0, FALSE, MAXIMUM_ALLOWED);
    if (hDesk) {
        SetThreadDesktop(hDesk);
        CloseDesktop(hDesk);
    }
}

// Non-destructive desktop wake & DWM repaint for secondary ASTER workplaces (zero CDS_RESET, zero dxva2.dll)
static void WakeAndRepaintAsterSessionDesktop() {
    AttachCurrentThreadToInputDesktop();
    SetThreadExecutionState(ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    INPUT inp;
    ZeroMemory(&inp, sizeof(inp));
    inp.type       = INPUT_MOUSE;
    inp.mi.dx      = 0;
    inp.mi.dy      = 0;
    inp.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &inp, sizeof(inp));

    InvalidateRect(NULL, NULL, TRUE);
    HWND hDeskWnd = GetDesktopWindow();
    if (hDeskWnd) {
        RedrawWindow(hDeskWnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
    DwmFlush();
}

static INT32 FixAsterOverlappingSourcePositions(UINT32 qFlags, UINT32 np, DISPLAYCONFIG_PATH_INFO* paths, UINT32 nm, DISPLAYCONFIG_MODE_INFO* modes, int minSurroundW) {
    bool isVirt = ((qFlags & 0x00000010u) != 0);
    RECT placed[32];
    UINT32 placedSrcId[32];
    LUID placedLuid[32];
    int placedCount = 0;
    INT32 maxRight = 0;

    for (int pass = 0; pass < 2; ++pass) {
        for (UINT32 i = 0; i < np && placedCount < 32; ++i) {
            if (!(paths[i].flags & DISPLAYCONFIG_PATH_ACTIVE)) continue;
            UINT32 smIdx = isVirt ? ((paths[i].sourceInfo.modeInfoIdx >> 16) & 0xFFFFu) : paths[i].sourceInfo.modeInfoIdx;
            if (smIdx >= nm || (UINT32)modes[smIdx].infoType != 1u) continue;
            DWORD w = modes[smIdx].sourceMode.width;
            DWORD h = modes[smIdx].sourceMode.height;
            if (w == 0 || h == 0) continue;
            bool isSurr = IsModeSurroundSpan(w, h, minSurroundW) || (np == 1);
            if ((pass == 0 && !isSurr) || (pass == 1 && isSurr)) continue;

            bool sameSourceAlreadyPlaced = false;
            for (int k = 0; k < placedCount; ++k) {
                if (placedSrcId[k] == paths[i].sourceInfo.id &&
                    SameAdapterLuid(placedLuid[k], paths[i].sourceInfo.adapterId)) {
                    sameSourceAlreadyPlaced = true;
                    break;
                }
            }
            if (sameSourceAlreadyPlaced) continue;
            if (isVirt && ((paths[i].sourceInfo.modeInfoIdx & 0xFFFFu) != 0xFFFFu)) continue;

            RECT curRc = {
                modes[smIdx].sourceMode.position.x,
                modes[smIdx].sourceMode.position.y,
                modes[smIdx].sourceMode.position.x + (LONG)w,
                modes[smIdx].sourceMode.position.y + (LONG)h
            };

            bool overlapsExisting = false;
            for (int k = 0; k < placedCount; ++k) {
                RECT inter;
                if (IntersectRect(&inter, &curRc, &placed[k])) {
                    overlapsExisting = true;
                    break;
                }
            }

            if (overlapsExisting && pass == 1) {
                modes[smIdx].sourceMode.position.x = maxRight;
                modes[smIdx].sourceMode.position.y = 0;
                curRc.left   = maxRight;
                curRc.top    = 0;
                curRc.right  = maxRight + (LONG)w;
                curRc.bottom = (LONG)h;
            }

            placed[placedCount]      = curRc;
            placedSrcId[placedCount] = paths[i].sourceInfo.id;
            placedLuid[placedCount]  = paths[i].sourceInfo.adapterId;
            ++placedCount;
            if (curRc.right > maxRight) maxRight = curRc.right;
        }
    }
    return maxRight;
}

// Re-activates any physically connected (targetAvailable == 1) non-Surround WDDM target whose active path was cleared
static bool ReactivateAvailableNonSurroundPathsAtHz(int minSurroundW, DWORD desiredHz) {
    const UINT32 kQdcVirtActive  = 0x00000052u;
    const UINT32 kQdcVirtAll     = 0x00000051u;
    const UINT32 kSdcUseSupplied = 0x00000020u;
    const UINT32 kSdcVirtAll     = 0x00028000u;

    UINT32 npAct = 0, nmAct = 0, npAll = 0, nmAll = 0;
    if (GetDisplayConfigBufferSizes(kQdcVirtActive, &npAct, &nmAct) != ERROR_SUCCESS || npAct == 0) return false;
    if (GetDisplayConfigBufferSizes(kQdcVirtAll, &npAll, &nmAll) != ERROR_SUCCESS || npAll == 0) return false;

    DISPLAYCONFIG_PATH_INFO* outP = (DISPLAYCONFIG_PATH_INFO*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (npAct + 16) * sizeof(DISPLAYCONFIG_PATH_INFO));
    DISPLAYCONFIG_MODE_INFO* outM = (DISPLAYCONFIG_MODE_INFO*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (nmAct + 32) * sizeof(DISPLAYCONFIG_MODE_INFO));
    DISPLAYCONFIG_PATH_INFO* allP = (DISPLAYCONFIG_PATH_INFO*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, npAll * sizeof(DISPLAYCONFIG_PATH_INFO));
    DISPLAYCONFIG_MODE_INFO* allM = (DISPLAYCONFIG_MODE_INFO*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (nmAll > 0 ? nmAll : 1) * sizeof(DISPLAYCONFIG_MODE_INFO));
    if (!outP || !outM || !allP || !allM) {
        if (outP) HeapFree(GetProcessHeap(), 0, outP);
        if (outM) HeapFree(GetProcessHeap(), 0, outM);
        if (allP) HeapFree(GetProcessHeap(), 0, allP);
        if (allM) HeapFree(GetProcessHeap(), 0, allM);
        return false;
    }

    bool ok = false;
    if (QueryDisplayConfig(kQdcVirtActive, &npAct, outP, &nmAct, outM, NULL) == ERROR_SUCCESS &&
        QueryDisplayConfig(kQdcVirtAll, &npAll, allP, &nmAll, allM, NULL) == ERROR_SUCCESS) {
        UINT32 npOut = npAct;
        UINT32 nmOut = nmAct;
        INT32 maxRight = FixAsterOverlappingSourcePositions(kQdcVirtActive, npOut, outP, nmOut, outM, minSurroundW);
        if (maxRight <= 0) maxRight = 3840;

        int addedCount = 0;
        for (UINT32 i = 0; i < npAll && npOut < npAct + 12 && nmOut < nmAct + 24; ++i) {
            if (!allP[i].targetInfo.targetAvailable) continue;
            UINT32 tid = allP[i].targetInfo.id;
            LUID   tAdp = allP[i].targetInfo.adapterId;

            if (g_cachedSurroundTargetId != 0 && tid == g_cachedSurroundTargetId && SameAdapterLuid(tAdp, g_cachedSurroundAdapter)) {
                continue;
            }
            bool alreadyActive = false;
            for (UINT32 a = 0; a < npOut; ++a) {
                if ((outP[a].flags & DISPLAYCONFIG_PATH_ACTIVE) &&
                    outP[a].targetInfo.id == tid &&
                    SameAdapterLuid(outP[a].targetInfo.adapterId, tAdp)) {
                    alreadyActive = true;
                    break;
                }
            }
            if (alreadyActive) continue;

            DWORD w = 1920, h = 1080;
            UINT32 prefSrc = 1;
            LoadSavedTargetGeometry(g_stateIniPath, tid, w, h, prefSrc);

            int chosenIdx = -1;
            for (int pass = 0; pass < 2 && chosenIdx < 0; ++pass) {
                for (UINT32 k = 0; k < npAll; ++k) {
                    if (allP[k].targetInfo.id != tid || !SameAdapterLuid(allP[k].targetInfo.adapterId, tAdp)) continue;
                    UINT32 candSrc = allP[k].sourceInfo.id;
                    if (pass == 0 && candSrc != prefSrc) continue;
                    bool srcBusy = false;
                    for (UINT32 a = 0; a < npOut; ++a) {
                        if ((outP[a].flags & DISPLAYCONFIG_PATH_ACTIVE) &&
                            outP[a].sourceInfo.id == candSrc &&
                            SameAdapterLuid(outP[a].sourceInfo.adapterId, allP[k].sourceInfo.adapterId)) {
                            srcBusy = true;
                            break;
                        }
                    }
                    if (!srcBusy) {
                        chosenIdx = (int)k;
                        break;
                    }
                }
            }
            if (chosenIdx < 0) continue;

            UINT32 ratNum = desiredHz * 1000u, ratDen = 1000u;
            ResolveWddmDesiredRational(g_stateIniPath, tid, w, h, desiredHz, ratNum, ratDen);

            UINT32 smIdx = nmOut++;
            ZeroMemory(&outM[smIdx], sizeof(DISPLAYCONFIG_MODE_INFO));
            outM[smIdx].infoType               = DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE;
            outM[smIdx].id                     = allP[chosenIdx].sourceInfo.id;
            outM[smIdx].adapterId              = allP[chosenIdx].sourceInfo.adapterId;
            outM[smIdx].sourceMode.width       = w;
            outM[smIdx].sourceMode.height      = h;
            outM[smIdx].sourceMode.pixelFormat = DISPLAYCONFIG_PIXELFORMAT_32BPP;
            outM[smIdx].sourceMode.position.x  = maxRight;
            outM[smIdx].sourceMode.position.y  = 0;
            maxRight += (INT32)w;

            DISPLAYCONFIG_PATH_INFO npNew = allP[chosenIdx];
            npNew.flags                              = DISPLAYCONFIG_PATH_ACTIVE | 0x00000008u;
            npNew.sourceInfo.modeInfoIdx             = (smIdx << 16) | 0x0000FFFFu;
            npNew.sourceInfo.statusFlags             = 0;
            npNew.targetInfo.modeInfoIdx             = 0xFFFFFFFFu;
            npNew.targetInfo.refreshRate.Numerator   = ratNum;
            npNew.targetInfo.refreshRate.Denominator = ratDen;
            npNew.targetInfo.scanLineOrdering        = DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE;
            if (npNew.targetInfo.rotation == 0) npNew.targetInfo.rotation = DISPLAYCONFIG_ROTATION_IDENTITY;
            if (npNew.targetInfo.scaling == 0)  npNew.targetInfo.scaling  = DISPLAYCONFIG_SCALING_IDENTITY;
            outP[npOut++] = npNew;
            ++addedCount;
        }

        if (addedCount > 0) {
            LONG rStrict = SetDisplayConfig(npOut, outP, nmOut, outM, SDC_APPLY | kSdcUseSupplied | kSdcVirtAll);
            LONG rAllow  = -99;
            if (rStrict != ERROR_SUCCESS) {
                rAllow = SetDisplayConfig(npOut, outP, nmOut, outM, SDC_APPLY | kSdcUseSupplied | kSdcVirtAll | SDC_ALLOW_CHANGES);
            }
            ok = (rStrict == ERROR_SUCCESS || rAllow == ERROR_SUCCESS);
            AppendAsterWakeLog(L"[Tier1-Reactivate] hz=%lu added=%d np=%u -> vStrict=%ld vAllow=%ld",
                               (unsigned long)desiredHz, addedCount, npOut, (long)rStrict, (long)rAllow);
        }
    }

    HeapFree(GetProcessHeap(), 0, outP);
    HeapFree(GetProcessHeap(), 0, outM);
    HeapFree(GetProcessHeap(), 0, allP);
    HeapFree(GetProcessHeap(), 0, allM);
    return ok;
}

static bool ApplyWddmSetDisplayConfigHz(int minSurroundW, DWORD desiredHz) {
    const UINT32 kQdcVirtActive  = 0x00000052u; // QDC_ONLY_ACTIVE_PATHS | QDC_VIRTUAL_MODE_AWARE | QDC_VIRTUAL_REFRESH_RATE_AWARE
    const UINT32 kSdcUseSupplied = 0x00000020u; // SDC_USE_SUPPLIED_DISPLAY_CONFIG
    const UINT32 kSdcSaveDb      = 0x00000200u; // SDC_SAVE_TO_DATABASE
    const UINT32 kSdcVirtAll     = 0x00028000u; // SDC_VIRTUAL_MODE_AWARE | SDC_VIRTUAL_REFRESH_RATE_AWARE

    LONG rV1Strict = -99, rV1Allow = -99, rV1Keep = -99, rV2Allow = -99, rV1Save = -99, rC1Allow = -99;
    UINT32 loggedNum = desiredHz * 1000u, loggedDen = 1000u, loggedNp = 0;
    int matchedTargets = 0;

    UINT32 np = 0, nm = 0;
    if (GetDisplayConfigBufferSizes(kQdcVirtActive, &np, &nm) == ERROR_SUCCESS && np > 0 && np <= 32 && nm <= 96) {
        DISPLAYCONFIG_PATH_INFO basePaths[32];
        DISPLAYCONFIG_MODE_INFO baseModes[96];
        ZeroMemory(basePaths, sizeof(basePaths));
        ZeroMemory(baseModes, sizeof(baseModes));
        if (QueryDisplayConfig(kQdcVirtActive, &np, basePaths, &nm, baseModes, NULL) == ERROR_SUCCESS) {
            loggedNp = np;
            FixAsterOverlappingSourcePositions(kQdcVirtActive, np, basePaths, nm, baseModes, minSurroundW);

            DISPLAYCONFIG_PATH_INFO pTry[32];
            DISPLAYCONFIG_MODE_INFO mTry[96];
            memcpy(pTry, basePaths, np * sizeof(DISPLAYCONFIG_PATH_INFO));
            memcpy(mTry, baseModes, nm * sizeof(DISPLAYCONFIG_MODE_INFO));

            for (UINT32 i = 0; i < np; ++i) {
                if (!(pTry[i].flags & DISPLAYCONFIG_PATH_ACTIVE)) continue;
                DWORD w = 0, h = 0;
                UINT32 curNum = 0, curDen = 0;
                ExtractPathWidthHeightAndRate(kQdcVirtActive, pTry[i], nm, mTry, w, h, curNum, curDen);
                if (w == 0 || h == 0 || IsModeSurroundSpan(w, h, minSurroundW)) continue;

                UINT32 ratNum = desiredHz * 1000u, ratDen = 1000u;
                ResolveWddmDesiredRational(g_stateIniPath, pTry[i].targetInfo.id, w, h, desiredHz, ratNum, ratDen);
                loggedNum = ratNum;
                loggedDen = ratDen;

                UINT32 tmIdx = (pTry[i].targetInfo.modeInfoIdx >> 16) & 0xFFFFu;
                pTry[i].targetInfo.refreshRate.Numerator   = ratNum;
                pTry[i].targetInfo.refreshRate.Denominator = ratDen;
                pTry[i].targetInfo.scanLineOrdering        = DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE;
                pTry[i].targetInfo.modeInfoIdx            |= 0x0000FFFFu;
                pTry[i].flags                             &= ~0x00000010u;
                if (tmIdx != 0xFFFFu && tmIdx < nm && (UINT32)mTry[tmIdx].infoType == 2u) {
                    mTry[tmIdx].targetMode.targetVideoSignalInfo.vSyncFreq.Numerator   = ratNum;
                    mTry[tmIdx].targetMode.targetVideoSignalInfo.vSyncFreq.Denominator = ratDen;
                    mTry[tmIdx].targetMode.targetVideoSignalInfo.activeSize.cx         = 0;
                    mTry[tmIdx].targetMode.targetVideoSignalInfo.activeSize.cy         = 0;
                    mTry[tmIdx].targetMode.targetVideoSignalInfo.scanLineOrdering      = DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE;
                }
                ++matchedTargets;
            }

            if (matchedTargets > 0) {
                UINT32 fNoDb = SDC_APPLY | kSdcUseSupplied | kSdcVirtAll;
                bool allActiveAvail = (np >= 2);
                for (UINT32 i = 0; i < np; ++i) {
                    if ((pTry[i].flags & DISPLAYCONFIG_PATH_ACTIVE) && !pTry[i].targetInfo.targetAvailable) {
                        allActiveAvail = false;
                        break;
                    }
                }
                if (desiredHz > 62 && allActiveAvail) {
                    rV1Save = SetDisplayConfig(np, pTry, nm, mTry, fNoDb | kSdcSaveDb);
                }
                if (rV1Save != ERROR_SUCCESS) {
                    rV1Strict = SetDisplayConfig(np, pTry, nm, mTry, fNoDb);
                    if (rV1Strict != ERROR_SUCCESS) {
                        rV1Allow = SetDisplayConfig(np, pTry, nm, mTry, fNoDb | SDC_ALLOW_CHANGES);
                    }
                }
                if (rV1Save != ERROR_SUCCESS && rV1Strict != ERROR_SUCCESS && rV1Allow != ERROR_SUCCESS) {
                    memcpy(pTry, basePaths, np * sizeof(DISPLAYCONFIG_PATH_INFO));
                    memcpy(mTry, baseModes, nm * sizeof(DISPLAYCONFIG_MODE_INFO));
                    for (UINT32 i = 0; i < np; ++i) {
                        if (!(pTry[i].flags & DISPLAYCONFIG_PATH_ACTIVE)) continue;
                        DWORD w = 0, h = 0;
                        UINT32 curNum = 0, curDen = 0;
                        ExtractPathWidthHeightAndRate(kQdcVirtActive, pTry[i], nm, mTry, w, h, curNum, curDen);
                        if (w == 0 || h == 0 || IsModeSurroundSpan(w, h, minSurroundW)) continue;
                        UINT32 ratNum = desiredHz * 1000u, ratDen = 1000u;
                        ResolveWddmDesiredRational(g_stateIniPath, pTry[i].targetInfo.id, w, h, desiredHz, ratNum, ratDen);
                        UINT32 tmIdx = (pTry[i].targetInfo.modeInfoIdx >> 16) & 0xFFFFu;
                        pTry[i].targetInfo.refreshRate.Numerator   = ratNum;
                        pTry[i].targetInfo.refreshRate.Denominator = ratDen;
                        pTry[i].targetInfo.scanLineOrdering        = DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE;
                        pTry[i].targetInfo.modeInfoIdx            |= 0x0000FFFFu;
                        pTry[i].flags                             &= ~0x00000010u;
                        if (tmIdx != 0xFFFFu && tmIdx < nm && (UINT32)mTry[tmIdx].infoType == 2u) {
                            mTry[tmIdx].targetMode.targetVideoSignalInfo.vSyncFreq.Numerator   = ratNum;
                            mTry[tmIdx].targetMode.targetVideoSignalInfo.vSyncFreq.Denominator = ratDen;
                            mTry[tmIdx].targetMode.targetVideoSignalInfo.scanLineOrdering      = DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE;
                        }
                    }
                    rV1Keep = SetDisplayConfig(np, pTry, nm, mTry, fNoDb | SDC_ALLOW_CHANGES);
                }
                if (rV1Save != ERROR_SUCCESS && rV1Strict != ERROR_SUCCESS && rV1Allow != ERROR_SUCCESS && rV1Keep != ERROR_SUCCESS) {
                    memcpy(pTry, basePaths, np * sizeof(DISPLAYCONFIG_PATH_INFO));
                    memcpy(mTry, baseModes, nm * sizeof(DISPLAYCONFIG_MODE_INFO));
                    for (UINT32 i = 0; i < np; ++i) {
                        if (!(pTry[i].flags & DISPLAYCONFIG_PATH_ACTIVE)) continue;
                        DWORD w = 0, h = 0;
                        UINT32 curNum = 0, curDen = 0;
                        ExtractPathWidthHeightAndRate(kQdcVirtActive, pTry[i], nm, mTry, w, h, curNum, curDen);
                        if (w == 0 || h == 0 || IsModeSurroundSpan(w, h, minSurroundW)) continue;
                        UINT32 ratNum = desiredHz * 1000u, ratDen = 1000u;
                        ResolveWddmDesiredRational(g_stateIniPath, pTry[i].targetInfo.id, w, h, desiredHz, ratNum, ratDen);
                        pTry[i].targetInfo.modeInfoIdx             = 0xFFFFFFFFu;
                        pTry[i].targetInfo.refreshRate.Numerator   = ratNum;
                        pTry[i].targetInfo.refreshRate.Denominator = ratDen;
                        pTry[i].targetInfo.scanLineOrdering        = DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE;
                        pTry[i].flags                             &= ~0x00000010u;
                    }
                    rV2Allow = SetDisplayConfig(np, pTry, nm, mTry, fNoDb | SDC_ALLOW_CHANGES);
                    if (rV2Allow != ERROR_SUCCESS) {
                        rV1Save = SetDisplayConfig(np, pTry, nm, mTry, fNoDb | SDC_ALLOW_CHANGES | kSdcSaveDb);
                    }
                }
            }
        }
    }

    if (matchedTargets == 0) {
        return ReactivateAvailableNonSurroundPathsAtHz(minSurroundW, desiredHz);
    }

    if (rV1Strict != ERROR_SUCCESS && rV1Allow != ERROR_SUCCESS && rV1Keep != ERROR_SUCCESS &&
        rV2Allow != ERROR_SUCCESS && rV1Save != ERROR_SUCCESS) {
        UINT32 npc = 0, nmc = 0;
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &npc, &nmc) == ERROR_SUCCESS && npc > 0 && npc <= 32 && nmc <= 96) {
            DISPLAYCONFIG_PATH_INFO pc[32];
            DISPLAYCONFIG_MODE_INFO mc[96];
            ZeroMemory(pc, sizeof(pc));
            ZeroMemory(mc, sizeof(mc));
            if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &npc, pc, &nmc, mc, NULL) == ERROR_SUCCESS) {
                FixAsterOverlappingSourcePositions(QDC_ONLY_ACTIVE_PATHS, npc, pc, nmc, mc, minSurroundW);
                int matched = 0;
                for (UINT32 i = 0; i < npc; ++i) {
                    if (!(pc[i].flags & DISPLAYCONFIG_PATH_ACTIVE)) continue;
                    DWORD w = 0, h = 0;
                    UINT32 curNum = 0, curDen = 0;
                    ExtractPathWidthHeightAndRate(QDC_ONLY_ACTIVE_PATHS, pc[i], nmc, mc, w, h, curNum, curDen);
                    if (w == 0 || h == 0 || IsModeSurroundSpan(w, h, minSurroundW)) continue;
                    UINT32 ratNum = desiredHz * 1000u, ratDen = 1000u;
                    ResolveWddmDesiredRational(g_stateIniPath, pc[i].targetInfo.id, w, h, desiredHz, ratNum, ratDen);
                    pc[i].targetInfo.modeInfoIdx             = 0xFFFFFFFFu;
                    pc[i].targetInfo.refreshRate.Numerator   = ratNum;
                    pc[i].targetInfo.refreshRate.Denominator = ratDen;
                    pc[i].targetInfo.scanLineOrdering        = DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE;
                    ++matched;
                }
                if (matched > 0) {
                    rC1Allow = SetDisplayConfig(npc, pc, nmc, mc, SDC_APPLY | kSdcUseSupplied | SDC_ALLOW_CHANGES);
                }
            }
        }
    }

    bool ok = (rV1Strict == ERROR_SUCCESS || rV1Allow == ERROR_SUCCESS || rV1Keep == ERROR_SUCCESS ||
               rV2Allow == ERROR_SUCCESS || rV1Save == ERROR_SUCCESS || rC1Allow == ERROR_SUCCESS);
    AppendAsterWakeLog(L"[Tier1-Win11SDC] hz=%lu (%u/%u, np=%u) -> v1=%ld v1Allow=%ld v1Keep=%ld v2Allow=%ld v1Save=%ld c1Allow=%ld",
                       (unsigned long)desiredHz, loggedNum, loggedDen, loggedNp,
                       (long)rV1Strict, (long)rV1Allow, (long)rV1Keep, (long)rV2Allow, (long)rV1Save, (long)rC1Allow);
    return ok;
}

struct WakeStepParams {
    int   minSurroundW;
    DWORD desiredHz;
};

static bool ExecuteSessionWakeStepOnGuiThread(WakeStepParams* p) {
    if (!p || g_isAsterGuardMode) return false;
    AttachCurrentThreadToInputDesktop();
    return ApplyWddmSetDisplayConfigHz(p->minSurroundW, p->desiredHz);
}

static bool InvokeWddmHzOnGuiThread(int minSurroundW, DWORD desiredHz) {
    WakeStepParams step = { minSurroundW, desiredHz };
    if (g_hTrayWnd && IsWindow(g_hTrayWnd) && GetWindowThreadProcessId(g_hTrayWnd, NULL) != GetCurrentThreadId()) {
        DWORD_PTR guiRes = 0;
        if (SendMessageTimeoutW(g_hTrayWnd, WM_ASTER_EXEC_WAKE_STEP, 0, (LPARAM)&step, SMTO_NORMAL, 8000, &guiRes)) {
            return (guiRes != 0);
        }
    }
    return ExecuteSessionWakeStepOnGuiThread(&step);
}

static DWORD LookupBestRestoreHzForWddmTarget(const wchar_t* stateIni, UINT32 wddmTid, DWORD w, DWORD h, DWORD curHz, int forcedTargetHz) {
    if (forcedTargetHz >= 60) return (DWORD)forcedTargetHz;
    if (curHz > 62 && curHz <= 600) return curHz;
    if (wddmTid != 0 && w > 0 && h > 0) {
        wchar_t tgtKey[64];
        swprintf_s(tgtKey, 64, L"Target_%X_%lux%lu", wddmTid, (unsigned long)w, (unsigned long)h);
        UINT s = ReadStateHzKeyBoth(stateIni, tgtKey);
        if (s > 60 && s <= 600) return (DWORD)s;
    }
    if (w > 0 && h > 0) {
        wchar_t resKey[64];
        swprintf_s(resKey, 64, L"Res_%lux%lu", (unsigned long)w, (unsigned long)h);
        UINT s = ReadStateHzKeyBoth(stateIni, resKey);
        if (s > 60 && s <= 600) return (DWORD)s;
    }
    return (curHz >= 50) ? curHz : 60;
}

static void NotifySecondaryWorkplacesToRepaint() {
    if (g_hRepaintDesktopEvent) {
        SetEvent(g_hRepaintDesktopEvent);
    }
}

// Holds 60.000 Hz undisturbed so cold DisplayPort/HDMI scalers & backlights lock cleanly
// with zero redundant SetDisplayConfig cursor blinks (only re-asserting if path became inactive).
static bool HoldAt60HzStabilizingHpdBounces(const wchar_t* stateIni, int minSurroundW, DWORD baseHoldMs) {
    DWORD holdRemaining = baseHoldMs;
    int reactivations = 0;
    while (holdRemaining > 0) {
        DWORD slice = (holdRemaining > 200) ? 200 : holdRemaining;
        Sleep(slice);
        holdRemaining -= slice;
        InterlockedExchange(&g_asterWakeRescan, 0);

        WddmNonSurroundSnapshot holdSnap;
        if (InspectWddmNonSurroundState(stateIni, minSurroundW, holdSnap, false)) {
            if (holdSnap.availNonSurroundCount == 0) {
                InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
                AppendAsterWakeLog(L"[Workplace1] Cable unplugged during 60Hz hold (avail=0); aborting restore cleanly");
                return false;
            }
            if (holdSnap.activeNonSurroundCount == 0 && reactivations < 2) {
                ++reactivations;
                AppendAsterWakeLog(L"[Workplace1] Re-activating dropped path during 60Hz hold (attempt=%d)", reactivations);
                InvokeWddmHzOnGuiThread(minSurroundW, 60);
                NotifySecondaryWorkplacesToRepaint();
                holdRemaining = 3000;
            }
        }
    }
    return true;
}

static int RunWorkplace1WddmWakeSequence(const wchar_t* iniPath, const wchar_t* stateIni, bool isManual, bool fastHighHzOnly) {
    if (g_isAsterGuardMode) return 0;
    AttachCurrentThreadToInputDesktop();

    const wchar_t* cfgFile = (iniPath && iniPath[0] && GetFileAttributesW(iniPath) != INVALID_FILE_ATTRIBUTES) ? iniPath : g_sharedIniPath;
    int minSurroundW = GetPrivateProfileIntW(L"General", L"MinSurroundWidth", 3000, cfgFile);
    if (minSurroundW < 1600) minSurroundW = 1600;
    int forcedTargetHz = GetPrivateProfileIntW(L"General", L"AsterWakeTargetHz", 0, cfgFile);
    if (forcedTargetHz < 0 || forcedTargetHz > 600) forcedTargetHz = 0;

    WddmNonSurroundSnapshot snap;
    if (!InspectWddmNonSurroundState(stateIni, minSurroundW, snap, false)) {
        AppendAsterWakeLog(L"[Workplace1] QueryDisplayConfig failed; skipping wake");
        return 0;
    }
    if (snap.availNonSurroundCount == 0) {
        InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
        InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 0);
        AppendAsterWakeLog(L"[Workplace1] Non-Surround target is unplugged (avail=0); skipping mode switch to preserve ASTER VidPN");
        return 0;
    }

    // Save high-Hz rational if currently running > 60 Hz before we drop to 60 Hz
    if (snap.activeNonSurroundCount > 0 && snap.activeHz > 60 && snap.activeDen > 0) {
        InspectWddmNonSurroundState(stateIni, minSurroundW, snap, true);
    }

    UINT32 targetId = (snap.activeNonSurroundCount > 0) ? snap.activeTargetId : snap.availTargetIds[0];
    DWORD w = 1920, h = 1080;
    UINT32 prefSrc = 1;
    if (snap.activeNonSurroundCount > 0 && snap.activeWidth > 0 && snap.activeHeight > 0) {
        w = snap.activeWidth;
        h = snap.activeHeight;
    } else {
        LoadSavedTargetGeometry(stateIni, targetId, w, h, prefSrc);
    }
    DWORD liveHz = (snap.activeNonSurroundCount > 0) ? snap.activeHz : 0;
    DWORD restoreHz = LookupBestRestoreHzForWddmTarget(stateIni, targetId, w, h, liveHz, forcedTargetHz);

    // If target is physically connected (avail=1) but inactive (active=0), ibik ASTER may still be spinning up
    // Workplace 2's session & Lock Screen. Probe reactivation once; if mutenx.sys holds the path inactive until
    // Session 2 starts, arm g_pendingAsterWorkplaceStartHz instead of blinking Workplace 1 repeatedly.
    if (!isManual && snap.activeNonSurroundCount == 0) {
        InvokeWddmHzOnGuiThread(minSurroundW, 60);
        Sleep(300);
        WddmNonSurroundSnapshot probeSnap;
        if (InspectWddmNonSurroundState(stateIni, minSurroundW, probeSnap, false)) {
            if (probeSnap.availNonSurroundCount == 0) {
                InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
                return 0;
            }
            if (probeSnap.activeNonSurroundCount == 0) {
                InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 1);
                InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
                AppendAsterWakeLog(L"[Workplace1] Target 0x%X (avail=1, active=0) awaiting ASTER Workplace 2 Lock Screen activation; armed %luHz upgrade",
                                   targetId, (unsigned long)restoreHz);
                return 0;
            }
            snap   = probeSnap;
            liveHz = snap.activeHz;
        }
    }

    // Fast single-step 60Hz -> 240Hz upgrade when Workplace 2 boots or starts its Windows Lock Screen at 60Hz
    bool pendingAsterStart = (InterlockedCompareExchange(&g_pendingAsterWorkplaceStartHz, 1, 1) != 0);
    if ((fastHighHzOnly || pendingAsterStart) && !isManual && snap.activeNonSurroundCount > 0 && restoreHz > 62) {
        if (liveHz + 2 >= restoreHz) {
            InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 0);
            InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 0);
            g_lastSuccessfulWakeDoneTick = GetTickCount();
            return 1;
        }
        AppendAsterWakeLog(L"[Workplace1] Fast-upgrading Workplace 2 target 0x%X (%lux%lu) from %luHz -> %luHz",
                           targetId, (unsigned long)w, (unsigned long)h, (unsigned long)liveHz, (unsigned long)restoreHz);
        bool okFast = InvokeWddmHzOnGuiThread(minSurroundW, restoreHz);
        if (!okFast && restoreHz > 144) {
            if (InvokeWddmHzOnGuiThread(minSurroundW, 144)) { restoreHz = 144; okFast = true; }
            else if (InvokeWddmHzOnGuiThread(minSurroundW, 120)) { restoreHz = 120; okFast = true; }
        }
        NotifySecondaryWorkplacesToRepaint();
        Sleep(1100);
        WddmNonSurroundSnapshot fastVerify;
        if (InspectWddmNonSurroundState(stateIni, minSurroundW, fastVerify, false)) {
            if (fastVerify.availNonSurroundCount == 0) {
                InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
                return 0;
            }
            if (okFast && fastVerify.activeNonSurroundCount > 0 && fastVerify.activeHz + 2 >= restoreHz) {
                InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 0);
                InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 0);
                g_lastSuccessfulWakeDoneTick = GetTickCount();
                AppendAsterWakeLog(L"[Workplace1] Fast-upgrade verified target 0x%X active=%d live=%luHz (%u/%u)",
                                   targetId, fastVerify.activeNonSurroundCount, (unsigned long)fastVerify.activeHz,
                                   fastVerify.activeNum, fastVerify.activeDen);
                return 1;
            }
            AppendAsterWakeLog(L"[Workplace1] Fast %luHz switch did not lock (active=%d, live=%luHz); falling back to 60Hz->%luHz handshake",
                               (unsigned long)restoreHz, fastVerify.activeNonSurroundCount, (unsigned long)fastVerify.activeHz,
                               (unsigned long)restoreHz);
        }
    }

    AppendAsterWakeLog(L"[Workplace1] Starting WDDM wake on target 0x%X (%lux%lu, active=%d, live=%luHz, restore=%luHz, manual=%d)",
                       targetId, (unsigned long)w, (unsigned long)h, snap.activeNonSurroundCount,
                       (unsigned long)liveHz, (unsigned long)restoreHz, isManual ? 1 : 0);

    // If already active at <= 62 Hz (e.g. manual Win+Alt+R on a dark 60 Hz link), pulse a distinct refresh rate
    // first so nvlddmkm.sys executes a full DisplayPort/HDMI link-training transition into 60.000 Hz.
    if (isManual && snap.activeNonSurroundCount > 0 && liveHz > 0 && liveHz <= 62) {
        bool pulsed = InvokeWddmHzOnGuiThread(minSurroundW, 50);
        if (!pulsed) {
            DWORD altPulse = (restoreHz > 62) ? ((restoreHz >= 120) ? 120u : restoreHz) : 75u;
            pulsed = InvokeWddmHzOnGuiThread(minSurroundW, altPulse);
        }
        if (pulsed) Sleep(700);
    }

    // Stage 1: 60.000 Hz (148.5 MHz HBR1) hardware link-training handshake
    bool ok60 = InvokeWddmHzOnGuiThread(minSurroundW, 60);
    if (!ok60) {
        Sleep(900);
        WddmNonSurroundSnapshot retrySnap;
        if (InspectWddmNonSurroundState(stateIni, minSurroundW, retrySnap, false) && retrySnap.availNonSurroundCount > 0) {
            ok60 = InvokeWddmHzOnGuiThread(minSurroundW, 60);
        }
    }
    AppendAsterWakeLog(L"[Workplace1] Stage1 60Hz on target 0x%X -> ok=%d", targetId, ok60 ? 1 : 0);
    if (!ok60) return 0;

    NotifySecondaryWorkplacesToRepaint();

    if (restoreHz <= 60) {
        InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 0);
        InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 0);
        g_lastSuccessfulWakeDoneTick = GetTickCount();
        return 1;
    }

    // Hold 60.000 Hz undisturbed for 3.9 seconds so cold monitor scaler + PLL + backlight lock and light up completely
    if (!HoldAt60HzStabilizingHpdBounces(stateIni, minSurroundW, 3900)) {
        return 0;
    }

    WddmNonSurroundSnapshot preRestoreSnap;
    if (!InspectWddmNonSurroundState(stateIni, minSurroundW, preRestoreSnap, false) || preRestoreSnap.availNonSurroundCount == 0) {
        InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
        AppendAsterWakeLog(L"[Workplace1] Target unplugged prior to Stage2; skipping high-Hz restore");
        return 0;
    }

    bool okHi = InvokeWddmHzOnGuiThread(minSurroundW, restoreHz);
    if (!okHi && restoreHz > 144) {
        // Fallback if monitor was moved to an HDMI port limited to 144 Hz or 120 Hz
        if (InvokeWddmHzOnGuiThread(minSurroundW, 144)) { restoreHz = 144; okHi = true; }
        else if (InvokeWddmHzOnGuiThread(minSurroundW, 120)) { restoreHz = 120; okHi = true; }
    }
    NotifySecondaryWorkplacesToRepaint();
    AppendAsterWakeLog(L"[Workplace1] Stage2 restore %luHz on target 0x%X -> ok=%d",
                       (unsigned long)restoreHz, targetId, okHi ? 1 : 0);

    Sleep(1100);
    WddmNonSurroundSnapshot verifySnap;
    if (InspectWddmNonSurroundState(stateIni, minSurroundW, verifySnap, false) && verifySnap.availNonSurroundCount > 0) {
        if (okHi && (verifySnap.activeNonSurroundCount == 0 || verifySnap.activeHz + 2 < restoreHz)) {
            bool okRetry = InvokeWddmHzOnGuiThread(minSurroundW, restoreHz);
            NotifySecondaryWorkplacesToRepaint();
            AppendAsterWakeLog(L"[Workplace1] Stage3 verify-retry %luHz (live=%luHz) -> ok=%d",
                               (unsigned long)restoreHz, (unsigned long)verifySnap.activeHz, okRetry ? 1 : 0);
            Sleep(400);
            InspectWddmNonSurroundState(stateIni, minSurroundW, verifySnap, false);
        }
        if (verifySnap.activeNonSurroundCount > 0 && (restoreHz <= 62 || verifySnap.activeHz + 2 >= restoreHz)) {
            InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 0);
            InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 0);
            g_lastSuccessfulWakeDoneTick = GetTickCount();
            AppendAsterWakeLog(L"[Workplace1] Verified target 0x%X active=%d live=%luHz (%u/%u)",
                               targetId, verifySnap.activeNonSurroundCount, (unsigned long)verifySnap.activeHz,
                               verifySnap.activeNum, verifySnap.activeDen);
        } else {
            InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 1);
            AppendAsterWakeLog(L"[Workplace1] Target 0x%X still awaiting high-Hz lock (active=%d, live=%luHz); keeping Workplace 2 watch armed",
                               targetId, verifySnap.activeNonSurroundCount, (unsigned long)verifySnap.activeHz);
        }
    }
    return 1;
}

static DWORD WINAPI AsterWakeThreadProc(LPVOID lpParam) {
    ULONG_PTR wakeMode  = (ULONG_PTR)lpParam;
    bool isManual       = (wakeMode == 1);
    bool fastHighHzOnly = (wakeMode == 2);
    InterlockedExchange(&g_asterWakeRescan, 0);
    if (isManual) {
        Sleep(80);
    } else if (fastHighHzOnly) {
        Sleep(1200);
    } else {
        Sleep(950);
        for (int b = 0; b < 2; ++b) {
            if (InterlockedCompareExchange(&g_asterWakeRescan, 0, 1) == 1) {
                Sleep(450);
            } else {
                break;
            }
        }
    }
    RunWorkplace1WddmWakeSequence(g_iniPath, g_stateIniPath, isManual, fastHighHzOnly);
    InterlockedExchange(&g_asterWakeRescan, 0);
    InterlockedExchange(&g_asterWakeRunning, 0);
    return 0;
}

static void TriggerAsterMonitorWake(bool isManual, const wchar_t* sourceTag = L"Manual", bool fastHighHzOnly = false) {
    if (!isManual && (!g_hcfg.enabled || !g_hcfg.asterMonitorWake)) return;

    if (g_isAsterGuardMode) {
        if (g_hRequestWakeEvent) {
            AppendAsterWakeLog(L"[AsterGuard] Forwarding hotplug signal (%s) to Session 1 WDDM master", sourceTag ? sourceTag : L"Event");
            SetEvent(g_hRequestWakeEvent);
        }
        return;
    }

    if (!isManual && !fastHighHzOnly) {
        bool sawUnplug = (InterlockedCompareExchange(&g_sawPhysicalUnplugSinceLastWake, 1, 1) != 0);
        DWORD doneTick = g_lastSuccessfulWakeDoneTick;
        DWORD elapsed  = (doneTick != 0) ? (GetTickCount() - doneTick) : 0xFFFFFFFFu;
        if (!sawUnplug && elapsed < 14000) {
            AppendAsterWakeLog(L"[Wake] Suppressing post-wake ELD/audio bounce (%s, %lums since wake; no unplug)",
                               sourceTag ? sourceTag : L"Auto", (unsigned long)elapsed);
            return;
        }
    }

    AppendAsterWakeLog(L"[Wake] TriggerAsterMonitorWake manual=%d fast=%d src=%s",
                       isManual ? 1 : 0, fastHighHzOnly ? 1 : 0, sourceTag ? sourceTag : L"Auto");
    if (InterlockedCompareExchange(&g_asterWakeRunning, 1, 0) != 0) {
        if (!isManual) InterlockedExchange(&g_asterWakeRescan, 1);
        return;
    }
    ULONG_PTR wakeMode = isManual ? 1u : (fastHighHzOnly ? 2u : 0u);
    HANDLE hTh = CreateThread(NULL, 0, AsterWakeThreadProc, (LPVOID)wakeMode, 0, NULL);
    if (hTh) CloseHandle(hTh);
    else InterlockedExchange(&g_asterWakeRunning, 0);
}

static HANDLE           g_hHpdSensorThread = NULL;
static HANDLE           g_hHpdSensorStopEv = NULL;
static CRITICAL_SECTION g_hpdPollCs;
static bool             g_hpdPollCsInited  = false;

static void PollPhysicalMonitorTargets(bool allowTriggerOnReconnect, bool checkStartupInactiveHeal = false) {
    if (g_isAsterGuardMode || !g_hpdPollCsInited) return;

    static int       s_prevActiveNonSurroundCount = -1;
    static ULONGLONG s_hostStartTick64            = 0;
    static ULONGLONG s_lastTransitionTick64       = 0;
    static ULONGLONG s_lastFastHealTick64         = 0;
    static ULONGLONG s_lastLockScreenCheckTick64  = 0;
    static bool      s_cachedLockScreenActive     = false;
    static int       s_fastHighHzHealAttempts     = 0;

    bool shouldTriggerReconnect   = false;
    bool shouldHealInactive       = false;
    bool shouldFastUpgradeHighHz  = false;

    EnterCriticalSection(&g_hpdPollCs);
    ULONGLONG now64 = GetTickCount64();
    if (s_hostStartTick64 == 0) {
        s_hostStartTick64      = now64;
        s_lastTransitionTick64 = now64;
    }

    WddmNonSurroundSnapshot snap;
    bool saveSnapshot = (g_asterWakeRunning == 0);
    if (InspectWddmNonSurroundState(g_stateIniPath, g_hcfg.minSurroundWidth, snap, saveSnapshot)) {
        if (g_knownAvailNonSurroundCount >= 0) {
            for (int p = 0; p < g_knownAvailNonSurroundCount; ++p) {
                bool stillHere = false;
                for (int c = 0; c < snap.availNonSurroundCount; ++c) {
                    if (snap.availTargetIds[c] == g_knownAvailNonSurround[p].targetId &&
                        snap.availAdapters[c].LowPart == g_knownAvailNonSurround[p].adapterLow &&
                        snap.availAdapters[c].HighPart == g_knownAvailNonSurround[p].adapterHigh) {
                        stillHere = true;
                        break;
                    }
                }
                if (!stillHere) {
                    InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
                    InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 0);
                    s_fastHighHzHealAttempts = 0;
                    AppendAsterWakeLog(L"[WDDM] Non-Surround target unplugged: targetId=0x%X (avail 1->0)",
                                       g_knownAvailNonSurround[p].targetId);
                }
            }
            for (int c = 0; c < snap.availNonSurroundCount; ++c) {
                bool existedBefore = false;
                for (int p = 0; p < g_knownAvailNonSurroundCount; ++p) {
                    if (snap.availTargetIds[c] == g_knownAvailNonSurround[p].targetId &&
                        snap.availAdapters[c].LowPart == g_knownAvailNonSurround[p].adapterLow &&
                        snap.availAdapters[c].HighPart == g_knownAvailNonSurround[p].adapterHigh) {
                        existedBefore = true;
                        break;
                    }
                }
                if (!existedBefore) {
                    InterlockedExchange(&g_sawPhysicalUnplugSinceLastWake, 1);
                    s_lastTransitionTick64   = now64;
                    s_fastHighHzHealAttempts = 0;
                    shouldTriggerReconnect   = true;
                    AppendAsterWakeLog(L"[WDDM] Non-Surround target plugged in: targetId=0x%X (avail 0->1)",
                                       snap.availTargetIds[c]);
                }
            }
        } else if (checkStartupInactiveHeal && snap.availNonSurroundCount > 0 && snap.activeNonSurroundCount == 0) {
            InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 1);
            shouldHealInactive = true;
            AppendAsterWakeLog(L"[WDDM] Startup detected physically connected but inactive targetId=0x%X; arming Workplace 2 watch",
                               snap.availTargetIds[0]);
        }

        if (snap.availNonSurroundCount == 0) {
            s_prevActiveNonSurroundCount = 0;
            s_fastHighHzHealAttempts     = 0;
        } else {
            if (s_prevActiveNonSurroundCount == 0 && snap.activeNonSurroundCount > 0) {
                s_lastTransitionTick64   = now64;
                s_fastHighHzHealAttempts = 0;
                AppendAsterWakeLog(L"[WDDM] Workplace 2 display path activated: targetId=0x%X (%lux%lu @ %luHz)",
                                   snap.activeTargetId, (unsigned long)snap.activeWidth,
                                   (unsigned long)snap.activeHeight, (unsigned long)snap.activeHz);
            }
            if (snap.activeNonSurroundCount > 0 && snap.activeHz > 62) {
                InterlockedExchange(&g_pendingAsterWorkplaceStartHz, 0);
                s_fastHighHzHealAttempts = 0;
            }

            // Catch cold boot / restart / ASTER Workplace 2 Windows Lock Screen initializing the 3rd monitor at 60 Hz
            if (!shouldTriggerReconnect && !shouldHealInactive && g_asterWakeRunning == 0 &&
                snap.activeNonSurroundCount > 0 && snap.activeTargetAvailable &&
                snap.activeHz > 0 && snap.activeHz <= 62) {
                DWORD savedRestoreHz = LookupBestRestoreHzForWddmTarget(
                    g_stateIniPath, snap.activeTargetId, snap.activeWidth, snap.activeHeight, 0, g_hcfg.asterWakeTargetHz);
                if (savedRestoreHz > 62) {
                    bool inBootOrTransitionWin =
                        (now64 < 180000ULL) ||
                        ((now64 - s_hostStartTick64) < 90000ULL) ||
                        ((now64 - s_lastTransitionTick64) < 60000ULL) ||
                        (InterlockedCompareExchange(&g_pendingAsterWorkplaceStartHz, 1, 1) != 0);
                    bool atLockScreen = false;
                    if (!inBootOrTransitionWin) {
                        if (now64 - s_lastLockScreenCheckTick64 >= 2000ULL) {
                            s_lastLockScreenCheckTick64 = now64;
                            s_cachedLockScreenActive    = IsSecondarySessionAtLockScreen();
                        }
                        atLockScreen = s_cachedLockScreenActive;
                    }
                    if ((inBootOrTransitionWin || atLockScreen) &&
                        s_fastHighHzHealAttempts < 3 &&
                        (s_lastFastHealTick64 == 0 || (now64 - s_lastFastHealTick64) >= 4500ULL)) {
                        ++s_fastHighHzHealAttempts;
                        s_lastFastHealTick64    = now64;
                        shouldFastUpgradeHighHz = true;
                        AppendAsterWakeLog(
                            L"[WDDM] Workplace 2 target 0x%X came up at %luHz (saved=%luHz, bootWin=%d, lockScreen=%d, attempt=%d); upgrading",
                            snap.activeTargetId, (unsigned long)snap.activeHz, (unsigned long)savedRestoreHz,
                            inBootOrTransitionWin ? 1 : 0, atLockScreen ? 1 : 0, s_fastHighHzHealAttempts);
                    }
                }
            }
            s_prevActiveNonSurroundCount = snap.activeNonSurroundCount;
        }

        for (int c = 0; c < snap.availNonSurroundCount; ++c) {
            g_knownAvailNonSurround[c].adapterHigh = snap.availAdapters[c].HighPart;
            g_knownAvailNonSurround[c].adapterLow  = snap.availAdapters[c].LowPart;
            g_knownAvailNonSurround[c].targetId    = snap.availTargetIds[c];
        }
        g_knownAvailNonSurroundCount = snap.availNonSurroundCount;
    }
    LeaveCriticalSection(&g_hpdPollCs);

    if (shouldFastUpgradeHighHz && g_hcfg.enabled && g_hcfg.asterMonitorWake) {
        TriggerAsterMonitorWake(false, L"AsterWorkplace2BootOrLockScreen60Hz", true);
    } else if (shouldHealInactive && g_hcfg.enabled && g_hcfg.asterMonitorWake) {
        TriggerAsterMonitorWake(false, L"StartupHealInactive", false);
    } else if (shouldTriggerReconnect && allowTriggerOnReconnect && g_hcfg.enabled && g_hcfg.asterMonitorWake) {
        TriggerAsterMonitorWake(false, L"WDDM-Avail0to1", false);
    }
}

static DWORD WINAPI AsterHpdSensorThreadProc(LPVOID) {
    PollPhysicalMonitorTargets(false, true);
    while (g_hHpdSensorStopEv && WaitForSingleObject(g_hHpdSensorStopEv, 300) == WAIT_TIMEOUT) {
        if (!g_hcfg.enabled || !g_hcfg.asterMonitorWake) continue;
        PollPhysicalMonitorTargets(true, false);
    }
    return 0;
}

static void StopAsterHpdSensorThread() {
    if (g_hHpdSensorStopEv) SetEvent(g_hHpdSensorStopEv);
    if (g_hHpdSensorThread) {
        WaitForSingleObject(g_hHpdSensorThread, 3000);
        CloseHandle(g_hHpdSensorThread);
        g_hHpdSensorThread = NULL;
    }
    if (g_hHpdSensorStopEv) {
        CloseHandle(g_hHpdSensorStopEv);
        g_hHpdSensorStopEv = NULL;
    }
}

static void SyncAsterHotplugWatcher() {
    if (!g_hpdPollCsInited) {
        InitializeCriticalSection(&g_hpdPollCs);
        g_hpdPollCsInited = true;
    }
    if (!g_hTrayWnd) return;
    if (g_hcfg.enabled && g_hcfg.asterMonitorWake) {
        StartDisplayAudioHotplugNotifier(g_hTrayWnd);
        if (!g_isAsterGuardMode && !g_hHpdSensorThread) {
            g_hHpdSensorStopEv = CreateEventW(NULL, TRUE, FALSE, NULL);
            g_hHpdSensorThread = CreateThread(NULL, 0, AsterHpdSensorThreadProc, NULL, 0, NULL);
        }
    } else {
        StopAsterHpdSensorThread();
    }
}

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

// Lightweight secondary ASTER session helper: never runs SetDisplayConfig or ChangeDisplaySettings*,
// forwards session hotplug arrival events to Session 1, and repaints Workplace 2's DWM desktop on cue.
static int RunAsterWorkplaceMonitorGuard(HINSTANCE hInst) {
    g_isAsterGuardMode = true;
    InitSharedProgramDataPaths();

    HANDLE hMainMtx = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\SurroundSplitHost64_Mutex");
    if (hMainMtx) { CloseHandle(hMainMtx); return 0; }
    HANDLE hStopLocal = CreateEventW(NULL, TRUE, FALSE, L"Local\\SurroundSplit_StopLocalGuardEvent");
    if (hStopLocal && WaitForSingleObject(hStopLocal, 0) == WAIT_OBJECT_0) {
        CloseHandle(hStopLocal);
        return 0;
    }
    HANDLE hGuardMtx = CreateMutexW(NULL, TRUE, L"Local\\SurroundSplitAsterGuard_Mutex");
    if (!hGuardMtx || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hStopLocal) CloseHandle(hStopLocal);
        if (hGuardMtx) CloseHandle(hGuardMtx);
        return 0;
    }
    wchar_t dirPath[MAX_PATH];
    GetModuleFileNameW(NULL, dirPath, MAX_PATH);
    wchar_t* slash = wcsrchr(dirPath, L'\\');
    if (slash) *(slash + 1) = L'\0';
    wcscpy_s(g_dirPath, dirPath);
    wcscpy_s(g_iniPath, dirPath);      wcscat_s(g_iniPath, L"config.ini");
    wcscpy_s(g_stateIniPath, dirPath); wcscat_s(g_stateIniPath, L"state.ini");
    LoadHostConfig();

    HANDLE hQuit            = OpenOrCreateCrossSessionEvent(L"Global\\SurroundSplit_QuitAllEvent", L"Local\\SurroundSplit_QuitEvent", TRUE);
    if (hQuit) ResetEvent(hQuit);
    g_hRequestWakeEvent     = OpenOrCreateCrossSessionEvent(L"Global\\SurroundSplit_RequestWakeEvent", NULL, FALSE);
    g_hRepaintDesktopEvent  = OpenOrCreateCrossSessionEvent(L"Global\\SurroundSplit_RepaintDesktopEvent", NULL, FALSE);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = TrayWndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = L"SurroundSplitAsterGuardWnd";
    RegisterClassExW(&wc);

    g_hTrayWnd = CreateWindowExW(0, L"SurroundSplitAsterGuardWnd", L"SurroundSplitGuard", 0, 0, 0, 0, 0, NULL, NULL, hInst, NULL);
    if (g_hTrayWnd) {
        DEV_BROADCAST_DEVICEINTERFACE_W dbi;
        ZeroMemory(&dbi, sizeof(dbi));
        dbi.dbcc_size       = sizeof(dbi);
        dbi.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        dbi.dbcc_classguid  = kGuidDevInterfaceMonitor;
        g_hMonDevNotify = RegisterDeviceNotificationW(g_hTrayWnd, &dbi, DEVICE_NOTIFY_WINDOW_HANDLE);
    }
    SnapshotNonSurroundMonitorHzInSession(g_stateIniPath, g_hcfg.minSurroundWidth);
    SyncAsterHotplugWatcher();
    AppendAsterWakeLog(L"[AsterGuard] Started lightweight secondary workplace helper in %s", g_dirPath);

    HANDLE waits[3];
    DWORD waitCount  = 0;
    DWORD idxQuit    = 0xFFFFFFFFu;
    DWORD idxStopL   = 0xFFFFFFFFu;
    DWORD idxRepaint = 0xFFFFFFFFu;
    if (hQuit)                  { idxQuit    = waitCount; waits[waitCount++] = hQuit; }
    if (hStopLocal)             { idxStopL   = waitCount; waits[waitCount++] = hStopLocal; }
    if (g_hRepaintDesktopEvent) { idxRepaint = waitCount; waits[waitCount++] = g_hRepaintDesktopEvent; }

    bool running = true;
    while (running) {
        DWORD w = MsgWaitForMultipleObjects(waitCount, waitCount > 0 ? waits : NULL, FALSE, INFINITE, QS_ALLINPUT);
        if (idxQuit != 0xFFFFFFFFu && w == WAIT_OBJECT_0 + idxQuit) {
            running = false;
        } else if (idxStopL != 0xFFFFFFFFu && w == WAIT_OBJECT_0 + idxStopL) {
            AppendAsterWakeLog(L"[AsterGuard] Primary SurroundSplit host active in this session; retiring local guard");
            running = false;
        } else if (idxRepaint != 0xFFFFFFFFu && w == WAIT_OBJECT_0 + idxRepaint) {
            WakeAndRepaintAsterSessionDesktop();
            AppendAsterWakeLog(L"[AsterGuard] Repainted secondary workplace desktop surface");
        } else if (w == WAIT_OBJECT_0 + waitCount) {
            MSG msg;
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) running = false;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        } else {
            break;
        }
    }

    StopAsterHpdSensorThread();
    StopDisplayAudioHotplugNotifier();
    if (g_hMonDevNotify)        { UnregisterDeviceNotification(g_hMonDevNotify); g_hMonDevNotify = NULL; }
    if (g_hTrayWnd)             { KillTimer(g_hTrayWnd, TIMER_ASTER_HOTPLUG); DestroyWindow(g_hTrayWnd); }
    if (g_hRepaintDesktopEvent) { CloseHandle(g_hRepaintDesktopEvent); g_hRepaintDesktopEvent = NULL; }
    if (g_hRequestWakeEvent)    { CloseHandle(g_hRequestWakeEvent); g_hRequestWakeEvent = NULL; }
    if (hStopLocal)             CloseHandle(hStopLocal);
    if (hQuit)                  CloseHandle(hQuit);
    CloseHandle(hGuardMtx);
    return 0;
}

// --- Native Win32 Settings Dashboard & Live Monitor Map ---
struct MonEntry {
    RECT rc;
    int  cols;
    bool isPrimary;
};
struct MonList {
    MonEntry items[16];
    int      count;
    LONG     minX, minY, maxX, maxY;
};

static BOOL CALLBACK CollectMonEnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM lParam) {
    MonList* ml = (MonList*)lParam;
    if (ml->count >= 16) return FALSE;
    MONITORINFOEXW mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        MonEntry& e = ml->items[ml->count++];
        e.rc        = mi.rcMonitor;
        e.cols      = GetHostSurroundCols(mi);
        e.isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        if (ml->count == 1) {
            ml->minX = e.rc.left;  ml->minY = e.rc.top;
            ml->maxX = e.rc.right; ml->maxY = e.rc.bottom;
        } else {
            if (e.rc.left < ml->minX)   ml->minX = e.rc.left;
            if (e.rc.top < ml->minY)    ml->minY = e.rc.top;
            if (e.rc.right > ml->maxX)  ml->maxX = e.rc.right;
            if (e.rc.bottom > ml->maxY) ml->maxY = e.rc.bottom;
        }
    }
    return TRUE;
}

static bool IsNvSmartMaxDllPresent() {
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(L"C:\\Windows\\System32\\DriverStore\\FileRepository\\nv_dispi.inf_amd64_*", &fd);
    if (hFind == INVALID_HANDLE_VALUE) return false;
    static const wchar_t* const kNvBins[] = { L"nvsmartmax64.dll", L"nvsmartmax.dll", L"nvsmartmaxapp64.exe", L"nvsmartmaxapp.exe" };
    bool active = false;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') {
            for (size_t i = 0; i < sizeof(kNvBins) / sizeof(kNvBins[0]); ++i) {
                wchar_t testPath[MAX_PATH];
                swprintf_s(testPath, MAX_PATH, L"C:\\Windows\\System32\\DriverStore\\FileRepository\\%s\\%s", fd.cFileName, kNvBins[i]);
                if (GetFileAttributesW(testPath) != INVALID_FILE_ATTRIBUTES) {
                    active = true;
                    break;
                }
            }
            if (active) break;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return active;
}

static UINT GetUiDpiForHwnd(HWND hwnd) {
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser) {
        typedef UINT (WINAPI *PFN_GetDpiForWindow)(HWND);
        PFN_GetDpiForWindow fn = (PFN_GetDpiForWindow)GetProcAddress(hUser, "GetDpiForWindow");
        if (fn && hwnd) {
            UINT d = fn(hwnd);
            if (d >= 96) return d;
        }
    }
    HDC screen = GetDC(NULL);
    UINT dpi = 96;
    if (screen) {
        int logX = GetDeviceCaps(screen, LOGPIXELSX);
        if (logX >= 96) dpi = (UINT)logX;
        ReleaseDC(NULL, screen);
    }
    return dpi;
}

static int ScalePx(int px, UINT dpi) {
    return MulDiv(px, (int)dpi, 96);
}

static void DrawMonitorMapBanner(HDC hdc, const RECT& box, UINT dpi) {
    HBRUSH bgBr = CreateSolidBrush(RGB(18, 24, 34));
    FillRect(hdc, &box, bgBr);
    DeleteObject(bgBr);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(hdc, g_hFontBold);
    SetTextColor(hdc, RGB(240, 246, 255));
    RECT titleRc = { box.left + ScalePx(22, dpi), box.top + ScalePx(12, dpi), box.right - ScalePx(290, dpi), box.top + ScalePx(36, dpi) };
    DrawTextW(hdc, L"SurroundSplit v2.5.8 \u2014 Live Display Topology", -1, &titleRc, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);

    bool nvBugActive = g_nvBugActive;
    RECT pillRc = { box.right - ScalePx(276, dpi), box.top + ScalePx(11, dpi), box.right - ScalePx(22, dpi), box.top + ScalePx(35, dpi) };
    HBRUSH pillBr = CreateSolidBrush(nvBugActive ? RGB(68, 42, 16) : RGB(16, 56, 42));
    HPEN pillPen  = CreatePen(PS_SOLID, 1, nvBugActive ? RGB(210, 140, 45) : RGB(46, 160, 108));
    HGDIOBJ oldP  = SelectObject(hdc, pillPen);
    HGDIOBJ oldB  = SelectObject(hdc, pillBr);
    RoundRect(hdc, pillRc.left, pillRc.top, pillRc.right, pillRc.bottom, ScalePx(10, dpi), ScalePx(10, dpi));
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(pillBr);
    DeleteObject(pillPen);

    SelectObject(hdc, g_hFontSmall);
    SetTextColor(hdc, nvBugActive ? RGB(255, 196, 92) : RGB(104, 236, 166));
    DrawTextW(
        hdc,
        nvBugActive ? L"nvsmartmax Active (Click Fix Taskbar)" : L"Spanned Taskbar: Unlocked",
        -1, &pillRc, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    MonList ml;
    ZeroMemory(&ml, sizeof(ml));
    EnumDisplayMonitors(NULL, NULL, CollectMonEnumProc, (LPARAM)&ml);

    if (ml.count > 0 && ml.maxX > ml.minX && ml.maxY > ml.minY) {
        int padX = ScalePx(48, dpi);
        int topOff = ScalePx(44, dpi);
        int availW = (box.right - box.left) - padX;
        int availH = (box.bottom - box.top) - ScalePx(56, dpi);
        double sx = (double)availW / (double)(ml.maxX - ml.minX);
        double sy = (double)availH / (double)(ml.maxY - ml.minY);
        double scale = (sx < sy) ? sx : sy;

        int drawTotalW = (int)((ml.maxX - ml.minX) * scale);
        int drawTotalH = (int)((ml.maxY - ml.minY) * scale);
        int originX = box.left + ((box.right - box.left) - drawTotalW) / 2;
        int originY = box.top + topOff + (availH - drawTotalH) / 2;

        for (int i = 0; i < ml.count; ++i) {
            const MonEntry& e = ml.items[i];
            int x1 = originX + (int)((e.rc.left   - ml.minX) * scale);
            int y1 = originY + (int)((e.rc.top    - ml.minY) * scale);
            int x2 = originX + (int)((e.rc.right  - ml.minX) * scale);
            int y2 = originY + (int)((e.rc.bottom - ml.minY) * scale);

            RECT mrc = { x1 + 2, y1 + 2, x2 - 2, y2 - 2 };
            HBRUSH monBr = CreateSolidBrush(e.cols > 1 ? RGB(18, 66, 96) : RGB(38, 48, 64));
            FillRect(hdc, &mrc, monBr);
            DeleteObject(monBr);

            HPEN borderPen = CreatePen(PS_SOLID, 1, e.cols > 1 ? RGB(0, 198, 255) : RGB(115, 130, 150));
            HGDIOBJ oldPen = SelectObject(hdc, borderPen);
            HGDIOBJ oldBr  = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, mrc.left, mrc.top, mrc.right, mrc.bottom);

            int textOffset = ScalePx(15, dpi);
            if (e.cols > 1) {
                HPEN dashPen = CreatePen(PS_DOT, 1, RGB(0, 224, 255));
                SelectObject(hdc, dashPen);
                int mw = mrc.right - mrc.left;
                int monPxW = (e.rc.right - e.rc.left) / e.cols;
                int monPxH = e.rc.bottom - e.rc.top;
                for (int c = 0; c < e.cols; ++c) {
                    int cx1 = mrc.left + (mw * c) / e.cols;
                    int cx2 = mrc.left + (mw * (c + 1)) / e.cols;
                    if (c > 0) {
                        MoveToEx(hdc, cx1, mrc.top + 1, NULL);
                        LineTo(hdc, cx1, mrc.bottom - 1);
                    }
                    wchar_t lbl[64];
                    swprintf_s(lbl, 64, L"Surround %d\n%dx%d", c + 1, monPxW, monPxH);
                    RECT crc = { cx1 + 4, mrc.top + (mrc.bottom - mrc.top) / 2 - textOffset, cx2 - 4, mrc.bottom - 4 };
                    SetTextColor(hdc, RGB(224, 248, 255));
                    DrawTextW(hdc, lbl, -1, &crc, DT_CENTER | DT_NOPREFIX);
                }
                SelectObject(hdc, borderPen);
                DeleteObject(dashPen);
            } else {
                wchar_t lbl[64];
                swprintf_s(lbl, 64, L"Display\n%dx%d", e.rc.right - e.rc.left, e.rc.bottom - e.rc.top);
                RECT crc = { mrc.left + 4, mrc.top + (mrc.bottom - mrc.top) / 2 - textOffset, mrc.right - 4, mrc.bottom - 4 };
                SetTextColor(hdc, RGB(198, 210, 226));
                DrawTextW(hdc, lbl, -1, &crc, DT_CENTER | DT_NOPREFIX);
            }

            SelectObject(hdc, oldBr);
            SelectObject(hdc, oldPen);
            DeleteObject(borderPen);
        }
    }
    SelectObject(hdc, oldFont);
}

static void PopulateSettingsControls() {
    if (!g_hSettingsWnd) return;
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ENABLED,    BM_SETCHECK, g_hcfg.enabled             ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SPLITMAX,   BM_SETCHECK, g_hcfg.splitMaximize       ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SPLITFS,    BM_SETCHECK, g_hcfg.splitFullscreen     ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ZEROSPILL,  BM_SETCHECK, g_hcfg.zeroSpillBorders    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_BEZELSPAWN,  BM_SETCHECK, g_hcfg.autoFixBezelSpawns  ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_FASTTASKBAR, BM_SETCHECK, g_hcfg.fastTaskbar         ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_MOVEKEYS,    BM_SETCHECK, g_hcfg.moveMonitorHotkeys  ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SNAPKEYS,   BM_SETCHECK, g_hcfg.snapHotkeys         ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ASTERWAKE,  BM_SETCHECK, g_hcfg.asterMonitorWake    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_TRAYICON,   BM_SETCHECK, g_hcfg.trayIcon            ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_AUTONV,     BM_SETCHECK, g_hcfg.autoPatchNvSmartMax ? BST_CHECKED : BST_UNCHECKED, 0);

    int gridIdx = (g_hcfg.gridColumns >= 2 && g_hcfg.gridColumns <= 4) ? (g_hcfg.gridColumns - 1) : 0;
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_GRID, CB_SETCURSEL, gridIdx, 0);

    int modIdx = 0;
    if (g_hcfg.spanModifier == 1) modIdx = 0;
    else if (g_hcfg.spanModifier == 2) modIdx = 1;
    else if (g_hcfg.spanModifier == 3) modIdx = 2;
    else modIdx = 3;
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_SPANMOD, CB_SETCURSEL, modIdx, 0);

    int tbIdx = 2;
    if (g_hcfg.taskbarAnimMs <= 10) tbIdx = 0;
    else if (g_hcfg.taskbarAnimMs <= 75) tbIdx = 1;
    else if (g_hcfg.taskbarAnimMs <= 125) tbIdx = 2;
    else if (g_hcfg.taskbarAnimMs <= 200) tbIdx = 3;
    else tbIdx = 4;
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_TBANIM, CB_SETCURSEL, tbIdx, 0);

    SetDlgItemInt(g_hSettingsWnd, IDC_EDT_BEZELGAP, (UINT)g_hcfg.bezelGapPx, FALSE);
    SetDlgItemTextW(g_hSettingsWnd, IDC_EDT_EXCLUDED, g_hcfg.excludedProcesses);
}

static void SaveSettingsFromControls() {
    if (!g_hSettingsWnd) return;
    WriteIniInt(L"Enabled",             SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ENABLED,    BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"SplitMaximize",       SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SPLITMAX,   BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"SplitFullscreen",     SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SPLITFS,    BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"ZeroSpillBorders",    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ZEROSPILL,  BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"AutoFixBezelSpawns",  SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_BEZELSPAWN,  BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"FastTaskbar",         SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_FASTTASKBAR, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"MoveMonitorHotkeys",  SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_MOVEKEYS,    BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"SnapHotkeys",         SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SNAPKEYS,   BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"AsterMonitorWake",    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ASTERWAKE,  BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"TrayIcon",            SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_TRAYICON,   BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"AutoPatchNvSmartMax", SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_AUTONV,     BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);

    int gridIdx = (int)SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_GRID, CB_GETCURSEL, 0, 0);
    int gridVal = (gridIdx >= 1 && gridIdx <= 3) ? (gridIdx + 1) : 0;
    WriteIniInt(L"GridColumns", gridVal);

    int modIdx = (int)SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_SPANMOD, CB_GETCURSEL, 0, 0);
    int modVal = (modIdx == 0) ? 1 : (modIdx == 1 ? 2 : (modIdx == 2 ? 3 : 0));
    WriteIniInt(L"SpanModifier", modVal);

    int tbIdx = (int)SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_TBANIM, CB_GETCURSEL, 0, 0);
    int tbVal = (tbIdx == 0) ? 1 : (tbIdx == 1 ? 55 : (tbIdx == 2 ? 95 : (tbIdx == 3 ? 155 : 250)));
    WriteIniInt(L"TaskbarAnimMs", tbVal);

    BOOL ok = FALSE;
    UINT gap = GetDlgItemInt(g_hSettingsWnd, IDC_EDT_BEZELGAP, &ok, FALSE);
    if (!ok || gap > 600) gap = 0;
    WriteIniInt(L"BezelGapPx", (int)gap);

    wchar_t excl[1024];
    excl[0] = L'\0';
    GetDlgItemTextW(g_hSettingsWnd, IDC_EDT_EXCLUDED, excl, 1024);
    WritePrivateProfileStringW(L"General", L"ExcludedProcesses", excl, g_iniPath);

    ReloadAndBroadcast();
}

static void LaunchFixNvSmartMax() {
    wchar_t bat[MAX_PATH];
    wcscpy_s(bat, g_dirPath);
    wcscat_s(bat, L"Install.bat");
    if (GetFileAttributesW(bat) != INVALID_FILE_ATTRIBUTES) {
        ShellExecuteW(NULL, L"runas", bat, NULL, g_dirPath, SW_SHOWNORMAL);
    } else {
        ShellExecuteW(NULL, L"open", g_dirPath, NULL, NULL, SW_SHOWNORMAL);
    }
}

enum StaticLabelId {
    IDC_LBL_GRID     = 2101,
    IDC_LBL_BEZELGAP = 2102,
    IDC_LBL_SPANMOD  = 2103,
    IDC_LBL_TOGGLE   = 2104,
    IDC_LBL_EXCLUDED = 2105,
    IDC_LBL_TBANIM   = 2106
};

static HWND AddChildCtrl(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent, (HMENU)(UINT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (c && g_hFontUi) SendMessageW(c, WM_SETFONT, (WPARAM)g_hFontUi, TRUE);
    return c;
}

static void RebuildUiFontsAndLayout(HWND hwnd, UINT dpi) {
    HFONT oldUi = g_hFontUi, oldBold = g_hFontBold, oldSmall = g_hFontSmall;
    g_hFontUi    = CreateFontW(-ScalePx(13, dpi), 0, 0, 0, FW_NORMAL,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_hFontBold  = CreateFontW(-ScalePx(15, dpi), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_hFontSmall = CreateFontW(-ScalePx(12, dpi), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    int xL    = ScalePx(22, dpi);
    int fullW = ScalePx(676, dpi);
    int rowH  = ScalePx(23, dpi);
    int stepY = ScalePx(26, dpi);
    int y     = ScalePx(160, dpi);

    struct CtrlBox { int id; int x, y, w, h; };
    CtrlBox boxes[] = {
        { IDC_CHK_ENABLED,     xL, y + stepY * 0, fullW, rowH },
        { IDC_CHK_SPLITMAX,    xL, y + stepY * 1, fullW, rowH },
        { IDC_CHK_SPLITFS,     xL, y + stepY * 2, fullW, rowH },
        { IDC_CHK_ZEROSPILL,   xL, y + stepY * 3, fullW, rowH },
        { IDC_CHK_BEZELSPAWN,  xL, y + stepY * 4, fullW, rowH },
        { IDC_CHK_FASTTASKBAR, xL, y + stepY * 5, fullW, rowH },
        { IDC_CHK_ASTERWAKE,   xL, y + stepY * 6, fullW, rowH },
        { IDC_CHK_MOVEKEYS,    xL, y + stepY * 7, fullW, rowH },
        { IDC_CHK_SNAPKEYS,    xL, y + stepY * 8, fullW, rowH },
        { IDC_CHK_TRAYICON,    xL,                y + stepY * 9, ScalePx(325, dpi), rowH },
        { IDC_CHK_AUTONV,      ScalePx(360, dpi), y + stepY * 9, ScalePx(338, dpi), rowH }
    };
    for (size_t i = 0; i < sizeof(boxes) / sizeof(boxes[0]); ++i) {
        HWND c = GetDlgItem(hwnd, boxes[i].id);
        if (c) {
            SendMessageW(c, WM_SETFONT, (WPARAM)g_hFontUi, FALSE);
            SetWindowPos(c, NULL, boxes[i].x, boxes[i].y, boxes[i].w, boxes[i].h, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    y += stepY * 9 + ScalePx(33, dpi);

    CtrlBox tail[] = {
        { IDC_LBL_GRID,     xL,                y + ScalePx(4, dpi),  ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_CMB_GRID,     ScalePx(194, dpi), y,                    ScalePx(266, dpi), ScalePx(180, dpi) },
        { IDC_LBL_BEZELGAP, ScalePx(480, dpi), y + ScalePx(4, dpi),  ScalePx(118, dpi), ScalePx(22, dpi) },
        { IDC_EDT_BEZELGAP, ScalePx(602, dpi), y,                    ScalePx(96, dpi),  ScalePx(25, dpi) },
        { IDC_LBL_SPANMOD,  xL,                y + ScalePx(40, dpi), ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_CMB_SPANMOD,  ScalePx(194, dpi), y + ScalePx(36, dpi), ScalePx(266, dpi), ScalePx(180, dpi) },
        { IDC_LBL_TOGGLE,   ScalePx(480, dpi), y + ScalePx(40, dpi), ScalePx(218, dpi), ScalePx(22, dpi) },
        { IDC_LBL_TBANIM,   xL,                y + ScalePx(76, dpi), ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_CMB_TBANIM,   ScalePx(194, dpi), y + ScalePx(72, dpi), ScalePx(504, dpi), ScalePx(180, dpi) },
        { IDC_LBL_EXCLUDED, xL,                y + ScalePx(112, dpi),ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_EDT_EXCLUDED, ScalePx(194, dpi), y + ScalePx(108, dpi),ScalePx(504, dpi), ScalePx(25, dpi) },
        { IDC_BTN_SAVE,     xL,                y + ScalePx(150, dpi),ScalePx(148, dpi), ScalePx(34, dpi) },
        { IDC_BTN_WAKEMON,  ScalePx(178, dpi), y + ScalePx(150, dpi),ScalePx(136, dpi), ScalePx(34, dpi) },
        { IDC_BTN_GATHER,   ScalePx(322, dpi), y + ScalePx(150, dpi),ScalePx(126, dpi), ScalePx(34, dpi) },
        { IDC_BTN_FIXNV,    ScalePx(456, dpi), y + ScalePx(150, dpi),ScalePx(142, dpi), ScalePx(34, dpi) },
        { IDC_BTN_CLOSE,    ScalePx(606, dpi), y + ScalePx(150, dpi),ScalePx(92, dpi),  ScalePx(34, dpi) }
    };
    for (size_t i = 0; i < sizeof(tail) / sizeof(tail[0]); ++i) {
        HWND c = GetDlgItem(hwnd, tail[i].id);
        if (c) {
            SendMessageW(c, WM_SETFONT, (WPARAM)g_hFontUi, FALSE);
            SetWindowPos(c, NULL, tail[i].x, tail[i].y, tail[i].w, tail[i].h, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    if (oldUi)    DeleteObject(oldUi);
    if (oldBold)  DeleteObject(oldBold);
    if (oldSmall) DeleteObject(oldSmall);
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_CREATE) {
        UINT dpi = GetUiDpiForHwnd(hwnd);
        AddChildCtrl(hwnd, L"BUTTON", L"Enable SurroundSplit (Master Switch)",                                   BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_ENABLED);
        AddChildCtrl(hwnd, L"BUTTON", L"Single-Monitor Maximize (True WS_MAXIMIZE with zero flash)",             BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_SPLITMAX);
        AddChildCtrl(hwnd, L"BUTTON", L"Single-Monitor Fullscreen && F11 (YouTube, browsers && apps)",           BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_SPLITFS);
        AddChildCtrl(hwnd, L"BUTTON", L"Zero-Spill Seamless Borders (Eliminate 10px bezel overhang)",            BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_ZEROSPILL);
        AddChildCtrl(hwnd, L"BUTTON", L"Auto-Center Popups && New Apps Spawning Across Bezel Seams",             BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_BEZELSPAWN);
        AddChildCtrl(hwnd, L"BUTTON", L"Instant Auto-Hide Taskbar (Remove Hover Delay, Slide Lag && Buried Z-Order)", BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_FASTTASKBAR);
        AddChildCtrl(hwnd, L"BUTTON", L"ASTER Hotplug Monitor Wake (60Hz Link Handshake + Auto High-Hz Restore)", BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_ASTERWAKE);
        AddChildCtrl(hwnd, L"BUTTON", L"Monitor Hop && Power Hotkeys (Ctrl+Alt+L/R, Win+Alt+S/C/T/R/Home)",      BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_MOVEKEYS);
        AddChildCtrl(hwnd, L"BUTTON", L"Per-Monitor Half && Quarter Tiling Hotkeys (Ctrl+Alt+Up/Dn && +Shift)",  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_SNAPKEYS);
        AddChildCtrl(hwnd, L"BUTTON", L"Show SurroundSplit Icon in System Tray",                                 BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_TRAYICON);
        AddChildCtrl(hwnd, L"BUTTON", L"Auto-Heal Taskbar After Driver Updates",                                 BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_AUTONV);

        AddChildCtrl(hwnd, L"STATIC", L"Surround Grid Layout:", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_GRID);
        HWND hGrid = AddChildCtrl(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 0, 0, 10, 100, IDC_CMB_GRID);
        SendMessageW(hGrid, CB_ADDSTRING, 0, (LPARAM)L"Auto-Detect (1x2 / 1x3 / 1x4)");
        SendMessageW(hGrid, CB_ADDSTRING, 0, (LPARAM)L"Force 1x2 (2 Monitors)");
        SendMessageW(hGrid, CB_ADDSTRING, 0, (LPARAM)L"Force 1x3 (3 Monitors)");
        SendMessageW(hGrid, CB_ADDSTRING, 0, (LPARAM)L"Force 1x4 (4 Monitors)");

        AddChildCtrl(hwnd, L"STATIC", L"Bezel Gap (px):", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_BEZELGAP);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"0", WS_CHILD | WS_VISIBLE | ES_NUMBER | WS_TABSTOP, 0, 0, 10, 10, hwnd, (HMENU)IDC_EDT_BEZELGAP, GetModuleHandleW(NULL), NULL);

        AddChildCtrl(hwnd, L"STATIC", L"Multi-Monitor Span Key:", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_SPANMOD);
        HWND hMod = AddChildCtrl(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 0, 0, 10, 100, IDC_CMB_SPANMOD);
        SendMessageW(hMod, CB_ADDSTRING, 0, (LPARAM)L"Hold Shift (+Maximize / Fullscreen)");
        SendMessageW(hMod, CB_ADDSTRING, 0, (LPARAM)L"Hold Ctrl (+Maximize / Fullscreen)");
        SendMessageW(hMod, CB_ADDSTRING, 0, (LPARAM)L"Hold Alt (+Maximize / Fullscreen)");
        SendMessageW(hMod, CB_ADDSTRING, 0, (LPARAM)L"Disabled");

        AddChildCtrl(hwnd, L"STATIC", L"Toggle: Shift+F11 / Win+Alt+S", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_TOGGLE);

        AddChildCtrl(hwnd, L"STATIC", L"Taskbar Slide Speed:", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_TBANIM);
        HWND hTbAnim = AddChildCtrl(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 0, 0, 10, 100, IDC_CMB_TBANIM);
        SendMessageW(hTbAnim, CB_ADDSTRING, 0, (LPARAM)L"Instant (0 ms - Zero Slide Animation)");
        SendMessageW(hTbAnim, CB_ADDSTRING, 0, (LPARAM)L"Ultra-Fast (55 ms - ~6x Faster VSync Slide)");
        SendMessageW(hTbAnim, CB_ADDSTRING, 0, (LPARAM)L"Fast (95 ms - ~3.5x Faster VSync Slide, Default)");
        SendMessageW(hTbAnim, CB_ADDSTRING, 0, (LPARAM)L"Medium-Fast (155 ms - ~2x Faster VSync Slide)");
        SendMessageW(hTbAnim, CB_ADDSTRING, 0, (LPARAM)L"Stock Pace, VSync Smooth (250 ms - High-FPS Slide)");

        AddChildCtrl(hwnd, L"STATIC", L"Excluded Apps (.exe):", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_EXCLUDED);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP, 0, 0, 10, 10, hwnd, (HMENU)IDC_EDT_EXCLUDED, GetModuleHandleW(NULL), NULL);

        AddChildCtrl(hwnd, L"BUTTON", L"Save && Apply Live",  BS_DEFPUSHBUTTON | WS_TABSTOP, 0, 0, 10, 10, IDC_BTN_SAVE);
        AddChildCtrl(hwnd, L"BUTTON", L"Wake 3rd Monitor",    BS_PUSHBUTTON | WS_TABSTOP,    0, 0, 10, 10, IDC_BTN_WAKEMON);
        AddChildCtrl(hwnd, L"BUTTON", L"Gather Stranded",     BS_PUSHBUTTON | WS_TABSTOP,    0, 0, 10, 10, IDC_BTN_GATHER);
        AddChildCtrl(hwnd, L"BUTTON", L"Fix NVIDIA Taskbar",  BS_PUSHBUTTON | WS_TABSTOP,    0, 0, 10, 10, IDC_BTN_FIXNV);
        AddChildCtrl(hwnd, L"BUTTON", L"Close",               BS_PUSHBUTTON | WS_TABSTOP,    0, 0, 10, 10, IDC_BTN_CLOSE);

        RebuildUiFontsAndLayout(hwnd, dpi);
        return 0;
    }
    if (uMsg == 0x02E0 /* WM_DPICHANGED */ && lParam != 0) {
        UINT newDpi = HIWORD(wParam);
        RECT* prc = (RECT*)lParam;
        SetWindowPos(hwnd, NULL, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
        RebuildUiFontsAndLayout(hwnd, newDpi);
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    }
    if (uMsg == WM_ACTIVATE && LOWORD(wParam) != WA_INACTIVE) {
        bool latestNv = IsNvSmartMaxDllPresent();
        if (latestNv != g_nvBugActive) {
            g_nvBugActive = latestNv;
            InvalidateRect(hwnd, NULL, FALSE);
        }
    }
    if (uMsg == WM_CTLCOLORSTATIC || uMsg == WM_CTLCOLORBTN) {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, GetSysColor(COLOR_WINDOW));
        SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    }
    if (uMsg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        UINT dpi = GetUiDpiForHwnd(hwnd);
        RECT cli;
        GetClientRect(hwnd, &cli);
        FillRect(hdc, &cli, GetSysColorBrush(COLOR_WINDOW));
        RECT banner = { 0, 0, cli.right, ScalePx(146, dpi) };
        DrawMonitorMapBanner(hdc, banner, dpi);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (uMsg == WM_COMMAND) {
        switch (LOWORD(wParam)) {
            case IDC_BTN_SAVE:    SaveSettingsFromControls(); break;
            case IDC_BTN_WAKEMON: TriggerAsterMonitorWake(true, L"SettingsButton"); break;
            case IDC_BTN_GATHER:  HandleGatherWindowsHotkey(); break;
            case IDC_BTN_FIXNV:  LaunchFixNvSmartMax(); break;
            case IDC_BTN_CLOSE:  ShowWindow(hwnd, SW_HIDE); break;
        }
        return 0;
    }
    if (uMsg == WM_CLOSE) {
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static void OpenSettingsWindow() {
    HINSTANCE hInst = GetModuleHandleW(NULL);
    if (!g_hSettingsWnd || !IsWindow(g_hSettingsWnd)) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize        = sizeof(wc);
        wc.lpfnWndProc   = SettingsWndProc;
        wc.hInstance     = hInst;
        wc.hCursor       = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
        wc.hIcon         = g_nid.hIcon;
        wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
        wc.lpszClassName = L"SurroundSplitSettingsWnd";
        RegisterClassExW(&wc);

        UINT dpi = GetUiDpiForHwnd(NULL);
        RECT wr = { 0, 0, ScalePx(720, dpi), ScalePx(641, dpi) };
        DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        AdjustWindowRect(&wr, style, FALSE);
        int winW = wr.right - wr.left;
        int winH = wr.bottom - wr.top;

        POINT pt;
        if (!GetCursorPos(&pt)) { pt.x = 200; pt.y = 200; }
        HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFOEXW mi;
        ZeroMemory(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        int startX = 120, startY = 120;
        if (hMon && GetMonitorInfoW(hMon, &mi)) {
            int cols = GetHostSurroundCols(mi);
            RECT cw = mi.rcWork;
            if (cols > 1) {
                int col = HostXToCol(pt.x, mi, cols);
                GetHostColWorkRect(mi, cols, col, cw);
            }
            startX = cw.left + ((cw.right - cw.left) - winW) / 2;
            startY = cw.top  + ((cw.bottom - cw.top) - winH) / 2;
        }

        g_hSettingsWnd = CreateWindowExW(
            0, L"SurroundSplitSettingsWnd",
            L"SurroundSplit v2.5.8 \u2014 Settings & Multi-Monitor Dashboard",
            style, startX, startY, winW, winH,
            NULL, NULL, hInst, NULL);
    }
    g_nvBugActive = IsNvSmartMaxDllPresent();
    LoadHostConfig();
    PopulateSettingsControls();
    ShowWindow(g_hSettingsWnd, SW_SHOWNORMAL);
    SetForegroundWindow(g_hSettingsWnd);
    InvalidateRect(g_hSettingsWnd, NULL, TRUE);
}

static void ShowTrayMenu(HWND hwnd) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    AppendMenuW(hMenu, MF_STRING, IDM_OPEN_SETTINGS, L"Settings Dashboard && Monitor Map...");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.enabled ? MF_CHECKED : 0), IDM_TOGGLE_ENABLE, L"Enabled");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(hMenu, MF_STRING | (g_hcfg.splitMaximize ? MF_CHECKED : 0),      IDM_TOGGLE_MAX,        L"Single-Monitor Maximize");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.splitFullscreen ? MF_CHECKED : 0),    IDM_TOGGLE_FS,         L"Single-Monitor Fullscreen && F11");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.zeroSpillBorders ? MF_CHECKED : 0),   IDM_TOGGLE_ZEROSPILL,  L"Zero-Spill Seamless Borders");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.autoFixBezelSpawns ? MF_CHECKED : 0), IDM_TOGGLE_BEZELSPAWN,  L"Auto-Center Bezel-Split Popups");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.fastTaskbar ? MF_CHECKED : 0),        IDM_TOGGLE_FASTTASKBAR, L"Instant Auto-Hide Taskbar (Zero Delay)");
    HMENU hTbAnim = CreatePopupMenu();
    int curAnim = g_hcfg.taskbarAnimMs;
    AppendMenuW(hTbAnim, MF_STRING | (curAnim <= 10 ? MF_CHECKED : 0),                      IDM_TBANIM_INSTANT, L"Instant (0 ms - Zero Slide)");
    AppendMenuW(hTbAnim, MF_STRING | (curAnim > 10 && curAnim <= 75 ? MF_CHECKED : 0),      IDM_TBANIM_ULTRA,   L"Ultra-Fast (55 ms - 6x Faster)");
    AppendMenuW(hTbAnim, MF_STRING | (curAnim > 75 && curAnim <= 125 ? MF_CHECKED : 0),     IDM_TBANIM_FAST,    L"Fast (95 ms - 3.5x Faster, Default)");
    AppendMenuW(hTbAnim, MF_STRING | (curAnim > 125 && curAnim <= 200 ? MF_CHECKED : 0),    IDM_TBANIM_CRISP,   L"Medium-Fast (155 ms - 2x Faster)");
    AppendMenuW(hTbAnim, MF_STRING | (curAnim > 200 ? MF_CHECKED : 0),                      IDM_TBANIM_SMOOTH,  L"Stock Pace, VSync Smooth (250 ms)");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hTbAnim, L"Taskbar Animation Speed");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.asterMonitorWake ? MF_CHECKED : 0),   IDM_TOGGLE_ASTERWAKE,  L"ASTER Hotplug Monitor Wake (60Hz -> High-Hz)");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.moveMonitorHotkeys ? MF_CHECKED : 0), IDM_TOGGLE_MOVEKEYS,   L"Monitor Hop && Power Hotkeys");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.snapHotkeys ? MF_CHECKED : 0),        IDM_TOGGLE_SNAPKEYS,   L"Half && Quarter Tiling Hotkeys");

    HMENU hGrid = CreatePopupMenu();
    AppendMenuW(hGrid, MF_STRING | (g_hcfg.gridColumns == 0 ? MF_CHECKED : 0), IDM_GRID_AUTO, L"Auto-Detect (1x2 / 1x3 / 1x4)");
    AppendMenuW(hGrid, MF_STRING | (g_hcfg.gridColumns == 2 ? MF_CHECKED : 0), IDM_GRID_2,    L"Force 1x2 (2 Monitors)");
    AppendMenuW(hGrid, MF_STRING | (g_hcfg.gridColumns == 3 ? MF_CHECKED : 0), IDM_GRID_3,    L"Force 1x3 (3 Monitors)");
    AppendMenuW(hGrid, MF_STRING | (g_hcfg.gridColumns == 4 ? MF_CHECKED : 0), IDM_GRID_4,    L"Force 1x4 (4 Monitors)");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hGrid, L"Surround Grid Layout");

    HMENU hMod = CreatePopupMenu();
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 1 ? MF_CHECKED : 0), IDM_MOD_SHIFT, L"Hold Shift (Maximize / Fullscreen)");
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 2 ? MF_CHECKED : 0), IDM_MOD_CTRL,  L"Hold Ctrl (Maximize / Fullscreen)");
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 3 ? MF_CHECKED : 0), IDM_MOD_ALT,   L"Hold Alt (Maximize / Fullscreen)");
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 0 ? MF_CHECKED : 0), IDM_MOD_NONE,  L"Disabled");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hMod, L"Multi-Monitor Span Modifier");

    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_WAKE_MONITOR_NOW, L"Wake / Revive 3rd Monitor Now (Win+Alt+R)");
    AppendMenuW(hMenu, MF_STRING, IDM_GATHER_WINDOWS,   L"Gather Stranded Windows Here (Win+Alt+Home)");
    AppendMenuW(hMenu, MF_STRING, IDM_FIX_NVSMARTMAX, L"Re-Disable NVIDIA nvsmartmax (Fix Taskbar)");
    AppendMenuW(hMenu, MF_STRING, IDM_EDIT_CONFIG,    L"Open Raw config.ini...");
    AppendMenuW(hMenu, MF_STRING, IDM_RELOAD_CONFIG,  L"Reload config.ini");
    AppendMenuW(hMenu, MF_STRING, IDM_HIDE_TRAY,      L"Hide Tray Icon");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT,           L"Exit SurroundSplit");

    SetMenuDefaultItem(hMenu, IDM_OPEN_SETTINGS, FALSE);

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(hMenu);
}

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (g_msgTaskbarCreated != 0 && uMsg == g_msgTaskbarCreated) {
        g_trayAdded = false;
        UpdateTrayIcon();
        return 0;
    }
    if (uMsg == WM_TIMER) {
        if (wParam == TIMER_TASKBAR_WAKE) {
            StepFastTaskbarEdgeWake();
            return 0;
        }
        if (wParam == TIMER_ASTER_HOTPLUG) {
            PollPhysicalMonitorTargets(true, false);
            return 0;
        }
    }
    if (uMsg == WM_ASTER_EXEC_WAKE_STEP && lParam != 0) {
        return ExecuteSessionWakeStepOnGuiThread((WakeStepParams*)lParam) ? 1 : 0;
    }
    if (uMsg == WM_ASTER_HPD_ARRIVAL) {
        if (g_hcfg.enabled && g_hcfg.asterMonitorWake) {
            AppendAsterWakeLog(L"[CoreAudio] HDMI/DisplayPort audio endpoint plugged in (ACTIVE)");
            TriggerAsterMonitorWake(false, L"CoreAudio-Active");
        }
        return 0;
    }
    if (uMsg == WM_DEVICECHANGE && lParam != 0) {
        if (wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE) {
            DEV_BROADCAST_HDR* hdr = (DEV_BROADCAST_HDR*)lParam;
            if (hdr->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE) {
                DEV_BROADCAST_DEVICEINTERFACE_W* dbi = (DEV_BROADCAST_DEVICEINTERFACE_W*)lParam;
                if (memcmp(&dbi->dbcc_classguid, &kGuidDevInterfaceMonitor, sizeof(GUID)) == 0) {
                    if (wParam == DBT_DEVICEREMOVECOMPLETE) {
                        if (!g_isAsterGuardMode) PollPhysicalMonitorTargets(false, false);
                    } else if (wParam == DBT_DEVICEARRIVAL && g_hcfg.enabled && g_hcfg.asterMonitorWake) {
                        TriggerAsterMonitorWake(false, L"WM_DEVICECHANGE-Arrival");
                    }
                }
            }
        }
    }
    if (uMsg == WM_DISPLAYCHANGE) {
        if (g_asterWakeRunning == 0) {
            SnapshotNonSurroundMonitorHzInSession(g_stateIniPath, g_hcfg.minSurroundWidth);
        }
    }
    if (g_msgOpenGui != 0 && uMsg == g_msgOpenGui) {
        OpenSettingsWindow();
        return 0;
    }
    if (uMsg == WM_TRAYICON) {
        if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) {
            ShowTrayMenu(hwnd);
        } else if (LOWORD(lParam) == WM_LBUTTONDBLCLK) {
            OpenSettingsWindow();
        }
        return 0;
    }
    if (uMsg == WM_COMMAND) {
        switch (LOWORD(wParam)) {
            case IDM_OPEN_SETTINGS:      OpenSettingsWindow(); break;
            case IDM_TOGGLE_ENABLE:      WriteIniInt(L"Enabled",            g_hcfg.enabled ? 0 : 1);            ReloadAndBroadcast(); break;
            case IDM_TOGGLE_MAX:         WriteIniInt(L"SplitMaximize",      g_hcfg.splitMaximize ? 0 : 1);      ReloadAndBroadcast(); break;
            case IDM_TOGGLE_FS:          WriteIniInt(L"SplitFullscreen",    g_hcfg.splitFullscreen ? 0 : 1);    ReloadAndBroadcast(); break;
            case IDM_TOGGLE_ZEROSPILL:   WriteIniInt(L"ZeroSpillBorders",   g_hcfg.zeroSpillBorders ? 0 : 1);   ReloadAndBroadcast(); break;
            case IDM_TOGGLE_BEZELSPAWN:  WriteIniInt(L"AutoFixBezelSpawns", g_hcfg.autoFixBezelSpawns ? 0 : 1); ReloadAndBroadcast(); break;
            case IDM_TOGGLE_FASTTASKBAR: WriteIniInt(L"FastTaskbar",        g_hcfg.fastTaskbar ? 0 : 1);        ReloadAndBroadcast(); break;
            case IDM_TBANIM_INSTANT:     WriteIniInt(L"TaskbarAnimMs", 1);   ReloadAndBroadcast(); break;
            case IDM_TBANIM_ULTRA:       WriteIniInt(L"TaskbarAnimMs", 55);  ReloadAndBroadcast(); break;
            case IDM_TBANIM_FAST:        WriteIniInt(L"TaskbarAnimMs", 95);  ReloadAndBroadcast(); break;
            case IDM_TBANIM_CRISP:       WriteIniInt(L"TaskbarAnimMs", 155); ReloadAndBroadcast(); break;
            case IDM_TBANIM_SMOOTH:      WriteIniInt(L"TaskbarAnimMs", 250); ReloadAndBroadcast(); break;
            case IDM_TOGGLE_ASTERWAKE:   WriteIniInt(L"AsterMonitorWake",   g_hcfg.asterMonitorWake ? 0 : 1);   ReloadAndBroadcast(); break;
            case IDM_WAKE_MONITOR_NOW:   TriggerAsterMonitorWake(true, L"TrayMenu"); break;
            case IDM_TOGGLE_MOVEKEYS:    WriteIniInt(L"MoveMonitorHotkeys", g_hcfg.moveMonitorHotkeys ? 0 : 1); ReloadAndBroadcast(); break;
            case IDM_TOGGLE_SNAPKEYS:    WriteIniInt(L"SnapHotkeys",        g_hcfg.snapHotkeys ? 0 : 1);        ReloadAndBroadcast(); break;
            case IDM_GRID_AUTO:          WriteIniInt(L"GridColumns", 0); ReloadAndBroadcast(); break;
            case IDM_GRID_2:             WriteIniInt(L"GridColumns", 2); ReloadAndBroadcast(); break;
            case IDM_GRID_3:             WriteIniInt(L"GridColumns", 3); ReloadAndBroadcast(); break;
            case IDM_GRID_4:             WriteIniInt(L"GridColumns", 4); ReloadAndBroadcast(); break;
            case IDM_MOD_NONE:           WriteIniInt(L"SpanModifier", 0); ReloadAndBroadcast(); break;
            case IDM_MOD_SHIFT:          WriteIniInt(L"SpanModifier", 1); ReloadAndBroadcast(); break;
            case IDM_MOD_CTRL:           WriteIniInt(L"SpanModifier", 2); ReloadAndBroadcast(); break;
            case IDM_MOD_ALT:            WriteIniInt(L"SpanModifier", 3); ReloadAndBroadcast(); break;
            case IDM_GATHER_WINDOWS:     HandleGatherWindowsHotkey(); break;
            case IDM_RELOAD_CONFIG:      ReloadAndBroadcast(); break;
            case IDM_HIDE_TRAY:          WriteIniInt(L"TrayIcon", 0); ReloadAndBroadcast(); break;
            case IDM_EDIT_CONFIG:
                ShellExecuteW(NULL, L"open", L"notepad.exe", g_iniPath, g_dirPath, SW_SHOWNORMAL);
                break;
            case IDM_FIX_NVSMARTMAX:
                LaunchFixNvSmartMax();
                break;
            case IDM_EXIT:
                if (g_hQuitEvent) SetEvent(g_hQuitEvent);
                break;
        }
        return 0;
    }
    if (uMsg == WM_QUERYENDSESSION) {
        return TRUE;
    }
    if (uMsg == WM_ENDSESSION && wParam != FALSE) {
        ExitProcess(0);
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}
#endif

static void EnablePerMonitorDpiV2() {
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (!hUser) return;
    typedef BOOL (WINAPI *PFN_SetDpiCtx)(HANDLE);
    PFN_SetDpiCtx fn = (PFN_SetDpiCtx)GetProcAddress(hUser, "SetProcessDpiAwarenessContext");
    if (fn) {
        fn((HANDLE)(LONG_PTR)-4); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    }
}

#ifdef _WIN64
static bool IsCurrentProcessElevated() {
    HANDLE hTok = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hTok) || !hTok) return false;
    TOKEN_ELEVATION elev;
    ZeroMemory(&elev, sizeof(elev));
    DWORD cb = 0;
    BOOL ok = GetTokenInformation(hTok, TokenElevation, &elev, sizeof(elev), &cb);
    CloseHandle(hTok);
    return (ok && elev.TokenIsElevated != 0);
}

static void CleanupStaleHotSwapDllsOnStartup(const wchar_t* dirPath, const wchar_t* statePath) {
    if (!dirPath || !dirPath[0]) return;
    static const wchar_t* const kPatterns[] = { L"*.old_*", L"SurroundSplit64_*.dll", L"SurroundSplit32_*.dll" };
    int remainingLocked = 0;
    for (size_t p = 0; p < sizeof(kPatterns) / sizeof(kPatterns[0]); ++p) {
        wchar_t searchPat[MAX_PATH];
        swprintf_s(searchPat, MAX_PATH, L"%s%s", dirPath, kPatterns[p]);
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(searchPat, &fd);
        if (hFind == INVALID_HANDLE_VALUE) continue;
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                wchar_t fullFile[MAX_PATH];
                swprintf_s(fullFile, MAX_PATH, L"%s%s", dirPath, fd.cFileName);
                if (!DeleteFileW(fullFile) && GetFileAttributesW(fullFile) != INVALID_FILE_ATTRIBUTES) {
                    ++remainingLocked;
                }
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    if (remainingLocked == 0 && statePath && GetFileAttributesW(statePath) != INVALID_FILE_ATTRIBUTES) {
        WritePrivateProfileStringW(L"Internal", L"ActiveDll64", NULL, statePath);
        WritePrivateProfileStringW(L"Internal", L"ActiveDll32", NULL, statePath);
    }
}

static void MaybeAutoHealNvSmartMaxOnStartup() {
    if (!g_hcfg.autoPatchNvSmartMax || !IsNvSmartMaxDllPresent() || !IsCurrentProcessElevated()) return;
    wchar_t ps1Path[MAX_PATH];
    swprintf_s(ps1Path, MAX_PATH, L"%sSurroundSplit.ps1", g_dirPath);
    if (GetFileAttributesW(ps1Path) == INVALID_FILE_ATTRIBUTES) return;

    wchar_t sysDir[MAX_PATH];
    UINT nSys = GetSystemDirectoryW(sysDir, MAX_PATH);
    wchar_t psExe[MAX_PATH];
    if (nSys > 0 && nSys < MAX_PATH - 48) {
        swprintf_s(psExe, MAX_PATH, L"%s\\WindowsPowerShell\\v1.0\\powershell.exe", sysDir);
    } else {
        wcscpy_s(psExe, L"powershell.exe");
    }
    wchar_t cmdLine[MAX_PATH * 2 + 128];
    swprintf_s(cmdLine, MAX_PATH * 2 + 128,
               L"\"%s\" -WindowStyle Hidden -NoProfile -ExecutionPolicy Bypass -File \"%s\" -Action DisableNvSmartMax",
               psExe, ps1Path);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, g_dirPath, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static int RunAutoStartBootstrap() {
    HANDLE hExisting = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\SurroundSplitHost64_Mutex");
    if (hExisting) {
        CloseHandle(hExisting);
        return 0;
    }

    wchar_t sysDir[MAX_PATH];
    UINT nSys = GetSystemDirectoryW(sysDir, MAX_PATH);
    wchar_t schtasksPath[MAX_PATH];
    if (nSys > 0 && nSys < MAX_PATH - 24) {
        swprintf_s(schtasksPath, MAX_PATH, L"%s\\schtasks.exe", sysDir);
    } else {
        wcscpy_s(schtasksPath, L"schtasks.exe");
    }

    wchar_t cmdBuf[256];
    swprintf_s(cmdBuf, 256, L"\"%s\" /Run /TN \"SurroundSplit\"", schtasksPath);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (CreateProcessW(NULL, cmdBuf, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 2500);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }

    for (int i = 0; i < 20; ++i) {
        Sleep(150);
        hExisting = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\SurroundSplitHost64_Mutex");
        if (hExisting) {
            CloseHandle(hExisting);
            return 0;
        }
    }

    wchar_t selfExe[MAX_PATH];
    if (GetModuleFileNameW(NULL, selfExe, MAX_PATH) > 0) {
        wchar_t dirBuf[MAX_PATH];
        wcscpy_s(dirBuf, selfExe);
        wchar_t* sl = wcsrchr(dirBuf, L'\\');
        if (sl) *(sl + 1) = L'\0';
        wchar_t selfCmd[MAX_PATH + 8];
        swprintf_s(selfCmd, MAX_PATH + 8, L"\"%s\"", selfExe);
        ZeroMemory(&si, sizeof(si));
        ZeroMemory(&pi, sizeof(pi));
        si.cb = sizeof(si);
        if (CreateProcessW(selfExe, selfCmd, NULL, NULL, FALSE, 0, NULL, dirBuf, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
    return 0;
}
#endif

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int) {
    SetProcessShutdownParameters(0x100, SHUTDOWN_NORETRY);
    EnablePerMonitorDpiV2();

#ifdef _WIN64
    if (lpCmdLine && wcsstr(lpCmdLine, L"--aster-monitor-guard") != NULL) {
        return RunAsterWorkplaceMonitorGuard(hInst);
    }
    if (lpCmdLine && wcsstr(lpCmdLine, L"--autostart") != NULL) {
        return RunAutoStartBootstrap();
    }

    const wchar_t* kMutexName    = L"Local\\SurroundSplitHost64_Mutex";
    const wchar_t* kDefaultDll   = L"SurroundSplit64.dll";
    const wchar_t* kStateDllKey  = L"ActiveDll64";
    bool wantOpenGui = (lpCmdLine && (wcsstr(lpCmdLine, L"--settings") != NULL || wcsstr(lpCmdLine, L"-settings") != NULL));
    UINT msgOpenGui = RegisterWindowMessageW(L"SurroundSplit_OpenGuiMsg");
#else
    (void)hInst;
    HANDLE hParentProc = NULL;
    if (lpCmdLine) {
        const wchar_t* pFlag = wcsstr(lpCmdLine, L"--parent ");
        if (pFlag) {
            DWORD parentPid = (DWORD)_wtol(pFlag + 9);
            if (parentPid != 0) {
                hParentProc = OpenProcess(SYNCHRONIZE, FALSE, parentPid);
            }
        }
    }
    const wchar_t* kMutexName    = L"Local\\SurroundSplitHost32_Mutex";
    const wchar_t* kDefaultDll   = L"SurroundSplit32.dll";
    const wchar_t* kStateDllKey  = L"ActiveDll32";
#endif

    HANDLE hMutex = CreateMutexW(NULL, TRUE, kMutexName);
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
#ifdef _WIN64
        if (wantOpenGui && msgOpenGui != 0) {
            HWND hExisting = FindWindowW(L"SurroundSplitTrayWnd", NULL);
            if (hExisting) PostMessageW(hExisting, msgOpenGui, 0, 0);
        }
#endif
#ifndef _WIN64
        if (hParentProc) CloseHandle(hParentProc);
#endif
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    HANDLE hQuitEvent = CreateEventW(NULL, TRUE, FALSE, L"Local\\SurroundSplit_QuitEvent");
    if (!hQuitEvent) {
#ifndef _WIN64
        if (hParentProc) CloseHandle(hParentProc);
#endif
        CloseHandle(hMutex);
        return 1;
    }
    ResetEvent(hQuitEvent);

    UINT msgAttach = RegisterWindowMessageW(L"SurroundSplit_AttachMsg");
    UINT msgDetach = RegisterWindowMessageW(L"SurroundSplit_DetachMsg");

    wchar_t dirPath[MAX_PATH];
    GetModuleFileNameW(NULL, dirPath, MAX_PATH);
    wchar_t* slash = wcsrchr(dirPath, L'\\');
    if (slash) *(slash + 1) = L'\0';

    wchar_t statePath[MAX_PATH];
    wcscpy_s(statePath, dirPath);
    wcscat_s(statePath, L"state.ini");

#ifdef _WIN64
    g_hStopLocalGuardEvent = CreateEventW(NULL, TRUE, TRUE, L"Local\\SurroundSplit_StopLocalGuardEvent");
    if (g_hStopLocalGuardEvent) SetEvent(g_hStopLocalGuardEvent);
    CleanupStaleHotSwapDllsOnStartup(dirPath, statePath);
#endif

    wchar_t activeDllName[MAX_PATH];
    GetPrivateProfileStringW(L"Internal", kStateDllKey, kDefaultDll, activeDllName, MAX_PATH, statePath);

    wchar_t dllPath[MAX_PATH];
    wcscpy_s(dllPath, dirPath);
    wcscat_s(dllPath, activeDllName);
    if (GetFileAttributesW(dllPath) == INVALID_FILE_ATTRIBUTES) {
        wcscpy_s(dllPath, dirPath);
        wcscat_s(dllPath, kDefaultDll);
    }

    HMODULE hDll = LoadLibraryW(dllPath);
    if (!hDll) {
#ifndef _WIN64
        if (hParentProc) CloseHandle(hParentProc);
#endif
        CloseHandle(hQuitEvent);
        CloseHandle(hMutex);
        return 2;
    }

    HOOKPROC pCallWnd = (HOOKPROC)GetProcAddress(hDll, "CallWndProcHook");
    if (!pCallWnd) pCallWnd = (HOOKPROC)GetProcAddress(hDll, "_CallWndProcHook@12");

    if (!pCallWnd) {
#ifndef _WIN64
        if (hParentProc) CloseHandle(hParentProc);
#endif
        FreeLibrary(hDll);
        CloseHandle(hQuitEvent);
        CloseHandle(hMutex);
        return 3;
    }

    HHOOK hHook1 = SetWindowsHookExW(WH_CALLWNDPROC, pCallWnd, hDll, 0);

#ifdef _WIN64
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    g_hQuitEvent = hQuitEvent;
    wcscpy_s(g_dirPath, dirPath);
    wcscpy_s(g_iniPath, dirPath);
    wcscat_s(g_iniPath, L"config.ini");
    wcscpy_s(g_stateIniPath, dirPath);
    wcscat_s(g_stateIniPath, L"state.ini");
    wcscpy_s(g_backupIniPath, dirPath);
    wcscat_s(g_backupIniPath, L"taskbar_backup.ini");
    g_msgReload         = RegisterWindowMessageW(L"SurroundSplit_ReloadMsg");
    g_msgOpenGui        = msgOpenGui;
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    LoadHostConfig();
    MaybeAutoHealNvSmartMaxOnStartup();
    ApplyHotkeys();

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = TrayWndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = L"SurroundSplitTrayWnd";
    RegisterClassExW(&wc);

    g_hTrayWnd = CreateWindowExW(0, L"SurroundSplitTrayWnd", L"SurroundSplit", 0, 0, 0, 0, 0, NULL, NULL, hInst, NULL);
    InitSharedProgramDataPaths();
    AllowUipiMessage(g_hTrayWnd, g_msgOpenGui);
    g_hGlobalQuitEvent      = OpenOrCreateCrossSessionEvent(L"Global\\SurroundSplit_QuitAllEvent", NULL, TRUE);
    if (g_hGlobalQuitEvent) ResetEvent(g_hGlobalQuitEvent);
    g_hRequestWakeEvent     = OpenOrCreateCrossSessionEvent(L"Global\\SurroundSplit_RequestWakeEvent", NULL, FALSE);
    g_hRepaintDesktopEvent  = OpenOrCreateCrossSessionEvent(L"Global\\SurroundSplit_RepaintDesktopEvent", NULL, FALSE);
    if (g_hTrayWnd) {
        DEV_BROADCAST_DEVICEINTERFACE_W dbi;
        ZeroMemory(&dbi, sizeof(dbi));
        dbi.dbcc_size       = sizeof(dbi);
        dbi.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        dbi.dbcc_classguid  = kGuidDevInterfaceMonitor;
        g_hMonDevNotify = RegisterDeviceNotificationW(g_hTrayWnd, &dbi, DEVICE_NOTIFY_WINDOW_HANDLE);
    }
    SyncFastTaskbarResponsiveness();
    SyncAsterHotplugWatcher();

    HICON hTrayIcon = ExtractIconW(hInst, L"imageres.dll", 109);
    bool ownTrayIcon = (hTrayIcon != NULL && hTrayIcon != (HICON)1);
    if (!ownTrayIcon) hTrayIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));

    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize           = sizeof(g_nid);
    g_nid.hWnd             = g_hTrayWnd;
    g_nid.uID              = 1;
    g_nid.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon            = hTrayIcon;
    UpdateTrayIcon();

    wchar_t host32Path[MAX_PATH];
    wcscpy_s(host32Path, dirPath);
    wcscat_s(host32Path, L"SurroundSplitHost32.exe");
    if (GetFileAttributesW(host32Path) != INVALID_FILE_ATTRIBUTES) {
        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si));
        ZeroMemory(&pi, sizeof(pi));
        si.cb = sizeof(si);
        wchar_t cmd32[MAX_PATH + 64];
        swprintf_s(cmd32, MAX_PATH + 64, L"\"%s\" --parent %lu", host32Path, GetCurrentProcessId());
        if (CreateProcessW(host32Path, cmd32, NULL, NULL, FALSE, 0, NULL, dirPath, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }

    if (wantOpenGui) {
        OpenSettingsWindow();
    }
#endif

    BroadcastMessageWithTaskbarThreads(msgAttach);

    HANDLE waitHandles[4] = { hQuitEvent, NULL, NULL, NULL };
    DWORD  waitCount = 1;
#ifdef _WIN64
    DWORD idxGlobalQuit = 0xFFFFFFFFu;
    DWORD idxReqWake    = 0xFFFFFFFFu;
    if (g_hGlobalQuitEvent) {
        idxGlobalQuit = waitCount;
        waitHandles[waitCount++] = g_hGlobalQuitEvent;
    }
    if (g_hRequestWakeEvent) {
        idxReqWake = waitCount;
        waitHandles[waitCount++] = g_hRequestWakeEvent;
    }
#else
    if (hParentProc) {
        waitHandles[waitCount++] = hParentProc;
    }
#endif
    bool running = true;
    while (running) {
        DWORD wait = MsgWaitForMultipleObjects(waitCount, waitHandles, FALSE, INFINITE, QS_ALLINPUT);
        if (wait == WAIT_OBJECT_0) {
            running = false;
        }
#ifdef _WIN64
        else if (idxGlobalQuit != 0xFFFFFFFFu && wait == WAIT_OBJECT_0 + idxGlobalQuit) {
            running = false;
        } else if (idxReqWake != 0xFFFFFFFFu && wait == WAIT_OBJECT_0 + idxReqWake) {
            LoadHostConfig();
            if (g_hcfg.enabled && g_hcfg.asterMonitorWake) {
                AppendAsterWakeLog(L"[Workplace1] Received hotplug wake signal from secondary ASTER session");
                TriggerAsterMonitorWake(false, L"AsterGuardSignal");
            }
        }
#else
        else if (wait < WAIT_OBJECT_0 + waitCount) {
            running = false;
        }
#endif
        else if (wait == WAIT_OBJECT_0 + waitCount) {
            MSG msg;
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                    running = false;
                }
#ifdef _WIN64
                else if (msg.message == WM_HOTKEY) {
                    switch (msg.wParam) {
                        case HK_SPAN_FS:     HandleSpanFullscreenHotkey(); break;
                        case HK_MOVE_LEFT:   HandleMoveColumnHotkey(-1); break;
                        case HK_MOVE_RIGHT:  HandleMoveColumnHotkey(1); break;
                        case HK_MAX_COL:     HandleMaximizeOrRestoreCol(true); break;
                        case HK_RESTORE_COL: HandleMaximizeOrRestoreCol(false); break;
                        case HK_SNAP_LEFT:   HandleSnapTileHotkey(VK_LEFT); break;
                        case HK_SNAP_RIGHT:  HandleSnapTileHotkey(VK_RIGHT); break;
                        case HK_SNAP_UP:     HandleSnapTileHotkey(VK_UP); break;
                        case HK_SNAP_DOWN:   HandleSnapTileHotkey(VK_DOWN); break;
                        case HK_SPAN_UNIV:   HandleUniversalSpanToggle(); break;
                        case HK_CENTER_COL:  HandleCenterWindowHotkey(); break;
                        case HK_PIN_TOP:     HandlePinTopmostHotkey(); break;
                        case HK_GATHER_WINS: HandleGatherWindowsHotkey(); break;
                        case HK_WAKE_MON:    TriggerAsterMonitorWake(true, L"Hotkey-WinAltR"); break;
                    }
                }
                if (g_hSettingsWnd && IsWindowVisible(g_hSettingsWnd) && IsDialogMessageW(g_hSettingsWnd, &msg)) {
                    continue;
                }
#endif
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        } else {
            break;
        }
    }

#ifdef _WIN64
    for (int id = HK_SPAN_FS; id <= HK_WAKE_MON; ++id) {
        UnregisterHotKey(NULL, id);
    }
    if (g_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_trayAdded = false;
    }
    StopAsterHpdSensorThread();
    StopDisplayAudioHotplugNotifier();
    if (g_hRepaintDesktopEvent) {
        CloseHandle(g_hRepaintDesktopEvent);
        g_hRepaintDesktopEvent = NULL;
    }
    if (g_hRequestWakeEvent) {
        CloseHandle(g_hRequestWakeEvent);
        g_hRequestWakeEvent = NULL;
    }
    if (g_hGlobalQuitEvent) {
        CloseHandle(g_hGlobalQuitEvent);
        g_hGlobalQuitEvent = NULL;
    }
    if (g_hStopLocalGuardEvent) {
        ResetEvent(g_hStopLocalGuardEvent);
        CloseHandle(g_hStopLocalGuardEvent);
        g_hStopLocalGuardEvent = NULL;
    }
    if (g_hMonDevNotify) {
        UnregisterDeviceNotification(g_hMonDevNotify);
        g_hMonDevNotify = NULL;
    }
    if (g_hTrayWnd) {
        KillTimer(g_hTrayWnd, TIMER_TASKBAR_WAKE);
        KillTimer(g_hTrayWnd, TIMER_ASTER_HOTPLUG);
    }
    if (g_hSettingsWnd) DestroyWindow(g_hSettingsWnd);
    if (g_hTrayWnd)     DestroyWindow(g_hTrayWnd);
    if (g_hFontUi)      DeleteObject(g_hFontUi);
    if (g_hFontBold)    DeleteObject(g_hFontBold);
    if (g_hFontSmall)   DeleteObject(g_hFontSmall);
    if (ownTrayIcon && hTrayIcon) DestroyIcon(hTrayIcon);
#endif
    BroadcastMessageWithTaskbarThreads(msgDetach);
    if (hHook1) UnhookWindowsHookEx(hHook1);
    DWORD_PTR res = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 50, &res);
    FreeLibrary(hDll);
#ifndef _WIN64
    if (hParentProc) CloseHandle(hParentProc);
#endif
    CloseHandle(hQuitEvent);
    CloseHandle(hMutex);
    return 0;
}
