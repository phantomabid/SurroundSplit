#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <wchar.h>
#include <stdlib.h>
#include <math.h>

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

#ifdef _WIN64
#define WM_TRAYICON (WM_APP + 1)
static const COLORREF kPinnedBorderRgb = RGB(0, 188, 242);

enum TrayMenuId {
    IDM_OPEN_SETTINGS    = 1000,
    IDM_TOGGLE_ENABLE    = 1001,
    IDM_TOGGLE_MAX       = 1002,
    IDM_TOGGLE_FS        = 1003,
    IDM_TOGGLE_ZEROSPILL = 1004,
    IDM_TOGGLE_MOVEKEYS  = 1005,
    IDM_TOGGLE_SNAPKEYS  = 1006,
    IDM_SNAPMODE_FULL    = 1007,
    IDM_TOGGLE_BEZELSPAWN= 1008,
    IDM_SNAPMODE_BEZEL   = 1025,
    IDM_SNAPMODE_NATIVE  = 1026,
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
    IDM_EXIT             = 1099
};

enum GuiCtrlId {
    IDC_CHK_ENABLED      = 2001,
    IDC_CHK_SPLITMAX     = 2002,
    IDC_CHK_SPLITFS      = 2003,
    IDC_CHK_ZEROSPILL    = 2004,
    IDC_CHK_BEZELSPAWN   = 2005,
    IDC_CMB_DRAGSNAP     = 2006,
    IDC_CHK_MOVEKEYS     = 2007,
    IDC_CHK_SNAPKEYS     = 2008,
    IDC_CHK_TRAYICON     = 2009,
    IDC_CHK_AUTONV       = 2010,
    IDC_CMB_GRID         = 2011,
    IDC_CMB_SPANMOD      = 2012,
    IDC_EDT_BEZELGAP     = 2013,
    IDC_EDT_EXCLUDED     = 2014,
    IDC_BTN_SAVE         = 2020,
    IDC_BTN_GATHER       = 2021,
    IDC_BTN_FIXNV        = 2022,
    IDC_BTN_CLOSE        = 2023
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
    HK_GATHER_WINS = 13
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
    int     seamDragSnap;
    int     spanModifier;
    int     spanHotkeyModifiers;
    int     spanHotkeyVk;
    bool    moveMonitorHotkeys;
    bool    snapHotkeys;
    bool    trayIcon;
    bool    autoPatchNvSmartMax;
    wchar_t excludedProcesses[1024];
};

static HostConfig       g_hcfg = { true, 0, 3000, 0, true, true, true, true, 0, 1, MOD_SHIFT, VK_F11, true, true, true, true, {0} };
static wchar_t          g_dirPath[MAX_PATH] = { 0 };
static wchar_t          g_iniPath[MAX_PATH] = { 0 };
static HANDLE           g_hQuitEvent        = NULL;
static HWND             g_hTrayWnd          = NULL;
static HWND             g_hPreviewWnd       = NULL;
static HWND             g_hSettingsWnd      = NULL;
static HFONT            g_hFontUi           = NULL;
static HFONT            g_hFontBold         = NULL;
static HFONT            g_hFontSmall        = NULL;
static NOTIFYICONDATAW  g_nid;
static bool             g_trayAdded         = false;
static UINT             g_msgTaskbarCreated = 0;
static UINT             g_msgReload         = 0;
static UINT             g_msgSnapPreview    = 0;
static UINT             g_msgSnapCommit     = 0;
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
    int rawSnap                = GetPrivateProfileIntW(L"General", L"SeamDragSnap", 0, g_iniPath);
    g_hcfg.seamDragSnap        = (rawSnap == 2) ? 2 : 0;
    g_hcfg.spanModifier        = GetPrivateProfileIntW(L"General", L"SpanModifier", 1, g_iniPath);
    g_hcfg.spanHotkeyModifiers = GetPrivateProfileIntW(L"General", L"SpanHotkeyModifiers", MOD_SHIFT, g_iniPath);
    g_hcfg.spanHotkeyVk        = GetPrivateProfileIntW(L"General", L"SpanHotkeyVk", VK_F11, g_iniPath);
    g_hcfg.moveMonitorHotkeys  = GetPrivateProfileIntW(L"General", L"MoveMonitorHotkeys", 1, g_iniPath) != 0;
    g_hcfg.snapHotkeys         = GetPrivateProfileIntW(L"General", L"SnapHotkeys", 1, g_iniPath) != 0;
    g_hcfg.trayIcon            = GetPrivateProfileIntW(L"General", L"TrayIcon", 1, g_iniPath) != 0;
    g_hcfg.autoPatchNvSmartMax = GetPrivateProfileIntW(L"General", L"AutoPatchNvSmartMax", 1, g_iniPath) != 0;
    GetPrivateProfileStringW(L"General", L"ExcludedProcesses", L"", g_hcfg.excludedProcesses, 1024, g_iniPath);
}

static void WriteIniInt(const wchar_t* key, int val) {
    wchar_t buf[16];
    _itow_s(val, buf, 10);
    WritePrivateProfileStringW(L"General", key, buf, g_iniPath);
}

static void ApplyHotkeys() {
    for (int id = HK_SPAN_FS; id <= HK_GATHER_WINS; ++id) {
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
            ? L"SurroundSplit v2.2.0 (Active - Double-click for Settings)"
            : L"SurroundSplit v2.2.0 (Paused - Double-click for Settings)");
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
static void HidePreviewImmediately();

static void ReloadAndBroadcast() {
    LoadHostConfig();
    if (!g_hcfg.enabled || g_hcfg.seamDragSnap != 2) {
        HidePreviewImmediately();
    }
    ApplyHotkeys();
    UpdateTrayIcon();
    if (g_hSettingsWnd && IsWindow(g_hSettingsWnd)) {
        g_nvBugActive = IsNvSmartMaxDllPresent();
        PopulateSettingsControls();
        InvalidateRect(g_hSettingsWnd, NULL, TRUE);
    }
    if (g_msgReload != 0) {
        EnumWindows(BroadcastMsgEnumProc, (LPARAM)g_msgReload);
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

static void AdjustHostWorkRectForAutoHideTaskbar(const MONITORINFOEXW& full, RECT& work) {
    if (EqualRect(&full.rcWork, &full.rcMonitor)) {
        HWND hTray = FindWindowW(L"Shell_TrayWnd", NULL);
        HMONITOR hTrayMon = hTray ? MonitorFromWindow(hTray, MONITOR_DEFAULTTONULL) : NULL;
        if (hTrayMon != NULL) {
            MONITORINFOEXW tmi;
            ZeroMemory(&tmi, sizeof(tmi));
            tmi.cbSize = sizeof(tmi);
            if (GetMonitorInfoW(hTrayMon, &tmi) && EqualRect(&tmi.rcMonitor, &full.rcMonitor)) {
                RECT tr;
                if (GetWindowRect(hTray, &tr)) {
                    if (tr.top >= full.rcMonitor.bottom - 64) work.bottom -= 1;
                    else if (tr.bottom <= full.rcMonitor.top + 64) work.top += 1;
                    else if (tr.right <= full.rcMonitor.left + 64 && work.left == full.rcMonitor.left) work.left += 1;
                    else if (tr.left >= full.rcMonitor.right - 64 && work.right == full.rcMonitor.right) work.right -= 1;
                }
            }
        }
    }
}

static void GetHostFullWorkRect(const MONITORINFOEXW& full, RECT& outWork) {
    outWork = full.rcWork;
    AdjustHostWorkRectForAutoHideTaskbar(full, outWork);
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

static bool IsHostBorderlessFullscreen(HWND hwnd, const RECT& rc, const MONITORINFOEXW& full, int cols) {
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if (style & WS_MAXIMIZE) return false;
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
    if (!fg || fg == g_hTrayWnd || fg == g_hPreviewWnd || fg == g_hSettingsWnd) return false;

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

    if (!(style & WS_MAXIMIZE) && h >= (monH - 8)) {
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

    if (style & WS_MAXIMIZE) {
        int fx = 0, fy = 0;
        GetHostFramePadding(fg, fx, fy);
        if (GetPropW(fg, L"SSM_SpanMax")) {
            RemovePropW(fg, L"SSM_SpanMax");
            ULONG_PTR saved = (ULONG_PTR)GetPropW(fg, L"SSM_Col");
            int col = (saved >= 1 && (int)saved <= cols) ? (int)(saved - 1) : 0;
            RECT cw;
            GetHostColWorkRect(full, cols, col, cw);
            int colX = g_hcfg.zeroSpillBorders ? cw.left : (cw.left - fx);
            int colW = g_hcfg.zeroSpillBorders ? (cw.right - cw.left) : ((cw.right - cw.left) + fx * 2);
            SetWindowPos(fg, NULL, colX, cw.top - fy, colW, (cw.bottom - cw.top) + fy * 2, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        } else {
            int col = HostXToCol(rc.left + (rc.right - rc.left) / 2, full, cols);
            SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
            SetPropW(fg, L"SSM_SpanMax", (HANDLE)1);
            RECT fw;
            GetHostFullWorkRect(full, fw);
            int spanX = g_hcfg.zeroSpillBorders ? fw.left : (fw.left - fx);
            int spanW = g_hcfg.zeroSpillBorders ? (fw.right - fw.left) : ((fw.right - fw.left) + fx * 2);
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

static void StartWindowSnapGlide(HWND targetHwnd, const RECT& finalOuterRc, bool dismissPreviewOnEnd);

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
    StartWindowSnapGlide(fg, finalOuter, false);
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

    if (style & WS_MAXIMIZE) {
        RemovePropW(fg, L"SSM_SpanMax");
        int fx = 0, fy = 0;
        GetHostFramePadding(fg, fx, fy);
        RECT nw;
        GetHostColWorkRect(full, cols, nextCol, nw);
        int maxX = g_hcfg.zeroSpillBorders ? nw.left : (nw.left - fx);
        int maxW = g_hcfg.zeroSpillBorders ? (nw.right - nw.left) : ((nw.right - nw.left) + fx * 2);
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
            int maxX = g_hcfg.zeroSpillBorders ? cw.left : (cw.left - fx);
            int maxW = g_hcfg.zeroSpillBorders ? (cw.right - cw.left) : ((cw.right - cw.left) + fx * 2);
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
    if (hwnd == g_hTrayWnd || hwnd == g_hPreviewWnd || hwnd == g_hSettingsWnd) return TRUE;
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

// --- Native Windows 11 DWM Frosted Acrylic Snap Preview & 120Hz Fluent Spring Animator ---
struct SSM_ACCENT_POLICY {
    int   AccentState;
    DWORD AccentFlags;
    DWORD GradientColor;
    DWORD AnimationId;
};
struct SSM_WINCOMPATTRDATA {
    DWORD  Attrib;
    PVOID  pvData;
    SIZE_T cbData;
};
typedef BOOL (WINAPI *PFN_SetWindowCompositionAttribute)(HWND, SSM_WINCOMPATTRDATA*);

enum PreviewTimerId {
    TIMER_PREVIEW_WATCHDOG = 1,
    TIMER_PREVIEW_SPRING   = 2,
    TIMER_COMMIT_GLIDE     = 3,
    TIMER_PREVIEW_DWELL    = 4
};

static bool          g_previewVisible      = false;
static bool          g_previewDwellPending = false;
static WPARAM        g_dwellWParam         = 0;
static LPARAM        g_dwellLParam         = 0;
static bool          g_previewClosing   = false;
static bool          g_previewTopBand   = false;
// Official Windows 11 WinUI 3 Fluent Motion Timing Tokens (learn.microsoft.com/windows/apps/design/motion/timing-and-easing)
static const double kWin11FastDurationMs   = 167.0; // ControlFastAnimationDuration (167ms)
static const double kWin11FasterDurationMs = 83.0;  // ControlFasterAnimationDuration (83ms)

static int           g_previewThemeKey  = -1;
static HWND          g_previewDragHwnd  = NULL;
static RECT          g_previewStartRc   = { 0, 0, 0, 0 };
static RECT          g_previewCurRc     = { 0, 0, 0, 0 };
static RECT          g_previewTargetRc  = { 0, 0, 0, 0 };
static RECT          g_previewAppliedRc = { 0, 0, 0, 0 };
static LARGE_INTEGER g_qpcFreq          = { 0 };
static LARGE_INTEGER g_previewStartQpc  = { 0 };

static HWND          g_glideHwnd        = NULL;
static RECT          g_glideStartRc     = { 0, 0, 0, 0 };
static RECT          g_glideEndRc       = { 0, 0, 0, 0 };
static bool          g_glideHidePreview = false;
static LARGE_INTEGER g_glideStartQpc    = { 0 };

static UINT GetUiDpiForHwnd(HWND hwnd);
static int  ScalePx(int px, UINT dpi);

// Exact closed-form Windows 11 Fluent "Fast Out, Slow In": cubic-bezier(0, 0, 0, 1)
static double Win11CubicBezierFastOutSlowIn(double t) {
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    double u = cbrt(t);
    return 3.0 * u * u - 2.0 * u * u * u;
}

// Exact closed-form Windows 11 Fluent "Slow Out, Fast In": cubic-bezier(1, 0, 1, 1)
static double Win11CubicBezierSlowOutFastIn(double t) {
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    double u = 1.0 - cbrt(1.0 - t);
    return 3.0 * u * u - 2.0 * u * u * u;
}

static bool AreWin11ClientAnimationsEnabled() {
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(0x1042 /* SPI_GETCLIENTAREAANIMATION */, 0, &enabled, 0)) {
        return enabled != FALSE;
    }
    return true;
}

static void ReadWin11PersonalizeTheme(bool& outLight, bool& outTransparency) {
    outLight = false;
    outTransparency = true;
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD val = 0, cb = sizeof(val);
        if (RegQueryValueExW(hKey, L"AppsUseLightTheme", NULL, NULL, (LPBYTE)&val, &cb) == ERROR_SUCCESS) {
            outLight = (val != 0);
        }
        val = 1; cb = sizeof(val);
        if (RegQueryValueExW(hKey, L"EnableTransparency", NULL, NULL, (LPBYTE)&val, &cb) == ERROR_SUCCESS) {
            outTransparency = (val != 0);
        }
        RegCloseKey(hKey);
    }
}

static void ApplyWin11AcrylicGlassTheme(HWND hwnd, bool forceRefresh) {
    if (!hwnd) return;
    bool light = false, transparency = true;
    ReadWin11PersonalizeTheme(light, transparency);
    int key = (light ? 1 : 0) | (transparency ? 2 : 0);
    if (!forceRefresh && key == g_previewThemeKey) return;
    g_previewThemeKey = key;

    BOOL dark = light ? FALSE : TRUE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));

    // Official Windows 11 top-level transient container corner radius: 8px (DWMWCP_ROUND = 2)
    DWORD roundPref = 2;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &roundPref, sizeof(roundPref));

    // Official WinUI 3 SurfaceStrokeColorFlyoutBrush (#757575 @ 40% blended over #FCFCFC Light / #2C2C2C Dark)
    COLORREF glassRim = light ? RGB(196, 196, 196) : RGB(83, 83, 83);
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &glassRim, sizeof(glassRim));

    MARGINS glassMargins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &glassMargins);

    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    PFN_SetWindowCompositionAttribute fnSetComp = hUser
        ? (PFN_SetWindowCompositionAttribute)GetProcAddress(hUser, "SetWindowCompositionAttribute")
        : NULL;
    if (fnSetComp) {
        // Official WinUI 3 AcrylicBackgroundFillColorDefaultBrush tokens:
        // Dark base #2C2C2C (fallback #2C2C2C), Light base #FCFCFC (fallback #F9F9F9)
        SSM_ACCENT_POLICY policy;
        ZeroMemory(&policy, sizeof(policy));
        if (transparency) {
            policy.AccentState   = 4; // ACCENT_ENABLE_ACRYLICBLURBEHIND
            policy.GradientColor = light ? 0x26FCFCFC : 0x262C2C2C; // 15% transient Snap Phantom tint in AABBGGRR
        } else {
            policy.AccentState   = 2; // ACCENT_ENABLE_TRANSPARENTGRADIENT (Accessibility Transparency OFF fallback)
            policy.GradientColor = light ? 0xCCF9F9F9 : 0xCC2C2C2C;
        }

        SSM_WINCOMPATTRDATA data;
        data.Attrib = 19; // WCA_ACCENT_POLICY
        data.pvData = &policy;
        data.cbData = sizeof(policy);
        if (!fnSetComp(hwnd, &data) && transparency) {
            policy.AccentState = 3; // ACCENT_ENABLE_BLURBEHIND fallback
            fnSetComp(hwnd, &data);
        }
    }
}

static HWND ResolveActiveDraggedWindow() {
    HWND fg = GetForegroundWindow();
    DWORD tid = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    GUITHREADINFO gti;
    ZeroMemory(&gti, sizeof(gti));
    gti.cbSize = sizeof(gti);
    if (GetGUIThreadInfo(tid, &gti)) {
        if (gti.hwndMoveSize && IsWindow(gti.hwndMoveSize)) {
            HWND root = GetAncestor(gti.hwndMoveSize, GA_ROOT);
            return root ? root : gti.hwndMoveSize;
        }
        if (gti.hwndCapture && IsWindow(gti.hwndCapture)) {
            HWND root = GetAncestor(gti.hwndCapture, GA_ROOT);
            if (root && root != g_hTrayWnd && root != g_hPreviewWnd) return root;
        }
    }
    if (fg && IsWindow(fg)) {
        HWND root = GetAncestor(fg, GA_ROOT);
        if (root && root != g_hTrayWnd && root != g_hPreviewWnd) return root;
    }
    return NULL;
}

static bool GetWindowVisibleRect(HWND hwnd, RECT& outRc) {
    if (!hwnd || !IsWindow(hwnd)) return false;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &outRc, sizeof(outRc))) &&
        outRc.right > outRc.left && outRc.bottom > outRc.top) {
        return true;
    }
    return GetWindowRect(hwnd, &outRc) == TRUE;
}

static void HidePreviewImmediately() {
    if (!g_hPreviewWnd) return;
    KillTimer(g_hPreviewWnd, TIMER_PREVIEW_DWELL);
    KillTimer(g_hPreviewWnd, TIMER_PREVIEW_SPRING);
    KillTimer(g_hPreviewWnd, TIMER_PREVIEW_WATCHDOG);
    g_previewDwellPending = false;
    if (g_previewVisible || IsWindowVisible(g_hPreviewWnd)) {
        ShowWindow(g_hPreviewWnd, SW_HIDE);
    }
    g_previewVisible = false;
    g_previewClosing = false;
    ZeroMemory(&g_previewTargetRc, sizeof(g_previewTargetRc));
    ZeroMemory(&g_previewAppliedRc, sizeof(g_previewAppliedRc));
}

static void ApplyPreviewWindowBounds(const RECT& rc, bool showNow) {
    if (!g_hPreviewWnd) return;
    int w = MaxL(24, rc.right - rc.left);
    int h = MaxL(24, rc.bottom - rc.top);
    RECT nextApplied = { rc.left, rc.top, rc.left + w, rc.top + h };

    HWND insertAfter = HWND_TOPMOST;
    if (g_previewDragHwnd && IsWindow(g_previewDragHwnd) && g_previewDragHwnd != g_hPreviewWnd) {
        bool dragIsTop = ((GetWindowLongW(g_previewDragHwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
        if (dragIsTop != g_previewTopBand) {
            SetWindowPos(g_hPreviewWnd, dragIsTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            g_previewTopBand = dragIsTop;
        }
        // Z-order immediately BEHIND the dragged window, identical to Windows 11's native TwinUI Phantom glass
        insertAfter = g_previewDragHwnd;
    }

    if (!showNow && EqualRect(&nextApplied, &g_previewAppliedRc)) return;
    g_previewAppliedRc = nextApplied;

    UINT flags = SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    if (showNow) flags |= SWP_SHOWWINDOW;
    SetWindowPos(g_hPreviewWnd, insertAfter, nextApplied.left, nextApplied.top, w, h, flags);
}

static LONG LerpLong(LONG a, LONG b, double e) {
    double v = (double)a + ((double)(b - a)) * e;
    return (LONG)(v >= 0.0 ? (v + 0.5) : (v - 0.5));
}

static void StepPreviewSpringAnimation() {
    if (!g_hPreviewWnd || !g_previewVisible) return;

    if (g_previewClosing && g_previewDragHwnd && IsWindow(g_previewDragHwnd)) {
        RECT dragVis;
        if (GetWindowVisibleRect(g_previewDragHwnd, dragVis)) {
            int shrink = 18;
            if ((dragVis.right - dragVis.left) > shrink * 3 && (dragVis.bottom - dragVis.top) > shrink * 3) {
                InflateRect(&dragVis, -shrink, -shrink);
            }
            g_previewTargetRc = dragVis;
        }
    }

    if (g_qpcFreq.QuadPart == 0) QueryPerformanceFrequency(&g_qpcFreq);
    LARGE_INTEGER nowQpc;
    QueryPerformanceCounter(&nowQpc);
    double durMs = g_previewClosing ? kWin11FasterDurationMs : kWin11FastDurationMs;
    double elapsedMs = (g_qpcFreq.QuadPart > 0 && AreWin11ClientAnimationsEnabled())
        ? ((double)(nowQpc.QuadPart - g_previewStartQpc.QuadPart) * 1000.0 / (double)g_qpcFreq.QuadPart)
        : durMs;

    double t = (durMs > 0.0) ? (elapsedMs / durMs) : 1.0;
    if (t >= 1.0) {
        g_previewCurRc = g_previewTargetRc;
        if (g_previewClosing) {
            HidePreviewImmediately();
            return;
        }
        ApplyPreviewWindowBounds(g_previewTargetRc, false);
        KillTimer(g_hPreviewWnd, TIMER_PREVIEW_SPRING);
        return;
    }

    double e = g_previewClosing ? Win11CubicBezierSlowOutFastIn(t) : Win11CubicBezierFastOutSlowIn(t);
    RECT curRc = {
        LerpLong(g_previewStartRc.left,   g_previewTargetRc.left,   e),
        LerpLong(g_previewStartRc.top,    g_previewTargetRc.top,    e),
        LerpLong(g_previewStartRc.right,  g_previewTargetRc.right,  e),
        LerpLong(g_previewStartRc.bottom, g_previewTargetRc.bottom, e)
    };
    g_previewCurRc = curRc;
    ApplyPreviewWindowBounds(curRc, false);
}

static void ShowOrRetargetSnapPreviewNow(WPARAM wParam, LPARAM lParam);

static LRESULT CALLBACK PreviewWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_NCHITTEST) {
        return HTTRANSPARENT;
    }
    if (uMsg == WM_MOUSEACTIVATE) {
        return MA_NOACTIVATEANDEAT;
    }
    if (uMsg == WM_ERASEBKGND) {
        HDC hdc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);
        // Pure 0x00000000 alpha-zero surface so DWM composites Desktop Acrylic blur across the entire client rect
        FillRect(hdc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        return 1;
    }
    if (uMsg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        FillRect(hdc, &ps.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (uMsg == WM_TIMER) {
        if (wParam == TIMER_PREVIEW_SPRING) {
            if (g_glideHwnd == NULL && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) {
                HidePreviewImmediately();
                return 0;
            }
            StepPreviewSpringAnimation();
            return 0;
        }
        if (wParam == TIMER_PREVIEW_WATCHDOG) {
            if (g_glideHwnd == NULL && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) {
                HidePreviewImmediately();
            }
            return 0;
        }
        if (wParam == TIMER_PREVIEW_DWELL) {
            KillTimer(hwnd, TIMER_PREVIEW_DWELL);
            if (!g_previewDwellPending) return 0;
            g_previewDwellPending = false;
            if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) return 0;
            ShowOrRetargetSnapPreviewNow(g_dwellWParam, g_dwellLParam);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static void EnsurePreviewWindow(HINSTANCE hInst) {
    if (g_hPreviewWnd) return;
    if (g_qpcFreq.QuadPart == 0) QueryPerformanceFrequency(&g_qpcFreq);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = PreviewWndProc;
    wc.hInstance     = hInst;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"SurroundSplitSnapPreview";
    RegisterClassExW(&wc);

    g_hPreviewWnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"SurroundSplitSnapPreview", L"",
        WS_POPUP,
        0, 0, 0, 0, NULL, NULL, hInst, NULL);
    if (g_hPreviewWnd) {
        g_previewTopBand = false;
        ApplyWin11AcrylicGlassTheme(g_hPreviewWnd, true);
    }
}

static void UpdateSnapPreviewOverlay(WPARAM wParam, LPARAM lParam) {
    if (!g_hPreviewWnd) return;
    if (!g_hcfg.enabled || g_hcfg.seamDragSnap != 2) {
        HidePreviewImmediately();
        return;
    }
    int w = (int)(short)LOWORD(lParam);
    int h = (int)(short)HIWORD(lParam);
    if (w <= 0 || h <= 0) {
        KillTimer(g_hPreviewWnd, TIMER_PREVIEW_DWELL);
        g_previewDwellPending = false;
        if (!g_previewVisible) return;
        if (!AreWin11ClientAnimationsEnabled() || (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) {
            HidePreviewImmediately();
            return;
        }
        if (!g_previewClosing) {
            g_previewClosing = true;
            g_previewStartRc = g_previewCurRc;
            QueryPerformanceCounter(&g_previewStartQpc);
            SetTimer(g_hPreviewWnd, TIMER_PREVIEW_SPRING, 8, NULL);
        }
        return;
    }

    if (!g_previewVisible) {
        g_dwellWParam = wParam;
        g_dwellLParam = lParam;
        if (!g_previewDwellPending) {
            g_previewDwellPending = true;
            SetTimer(g_hPreviewWnd, TIMER_PREVIEW_DWELL, 150, NULL);
        }
        return;
    }
    ShowOrRetargetSnapPreviewNow(wParam, lParam);
}

static void ShowOrRetargetSnapPreviewNow(WPARAM wParam, LPARAM lParam) {
    if (!g_hPreviewWnd || !g_hcfg.enabled || g_hcfg.seamDragSnap != 2) return;
    int w = (int)(short)LOWORD(lParam);
    int h = (int)(short)HIWORD(lParam);
    if (w <= 0 || h <= 0) return;

    int x = (int)(short)LOWORD(wParam);
    int y = (int)(short)HIWORD(wParam);
    HWND dragHwnd = ResolveActiveDraggedWindow();
    if (dragHwnd) g_previewDragHwnd = dragHwnd;

    UINT dpi = GetUiDpiForHwnd(g_previewDragHwnd ? g_previewDragHwnd : g_hPreviewWnd);
    int inset = ScalePx(8, dpi); // Official Windows 11 8-dip floating snap preview margin
    RECT target = {
        x + inset,
        y + inset,
        x + inset + MaxL(32, w - inset * 2),
        y + inset + MaxL(32, h - inset * 2)
    };

    if (!g_previewVisible) {
        ApplyWin11AcrylicGlassTheme(g_hPreviewWnd, false);
        RECT seedRc = target;
        if (AreWin11ClientAnimationsEnabled()) {
            if (g_previewDragHwnd && GetWindowVisibleRect(g_previewDragHwnd, seedRc)) {
                int seedInset = ScalePx(10, dpi);
                if ((seedRc.right - seedRc.left) > seedInset * 3 && (seedRc.bottom - seedRc.top) > seedInset * 3) {
                    InflateRect(&seedRc, -seedInset, -seedInset);
                }
            } else {
                int cx = (target.left + target.right) / 2;
                int cy = (target.top + target.bottom) / 2;
                int sw = (target.right - target.left) * 3 / 5;
                int sh = (target.bottom - target.top) * 3 / 5;
                seedRc.left = cx - sw / 2; seedRc.right  = cx + sw / 2;
                seedRc.top  = cy - sh / 2; seedRc.bottom = cy + sh / 2;
            }
        }
        g_previewStartRc  = seedRc;
        g_previewCurRc    = seedRc;
        g_previewTargetRc = target;
        g_previewClosing  = false;
        g_previewVisible  = true;
        ApplyPreviewWindowBounds(seedRc, true);
        if (AreWin11ClientAnimationsEnabled()) {
            QueryPerformanceCounter(&g_previewStartQpc);
            SetTimer(g_hPreviewWnd, TIMER_PREVIEW_SPRING, 8, NULL);
        }
        SetTimer(g_hPreviewWnd, TIMER_PREVIEW_WATCHDOG, 120, NULL);
    } else {
        if (g_previewClosing || !EqualRect(&target, &g_previewTargetRc)) {
            g_previewClosing  = false;
            g_previewStartRc  = g_previewCurRc;
            g_previewTargetRc = target;
            if (AreWin11ClientAnimationsEnabled()) {
                QueryPerformanceCounter(&g_previewStartQpc);
                SetTimer(g_hPreviewWnd, TIMER_PREVIEW_SPRING, 8, NULL);
            } else {
                g_previewCurRc = target;
                ApplyPreviewWindowBounds(target, false);
            }
        }
        SetTimer(g_hPreviewWnd, TIMER_PREVIEW_WATCHDOG, 120, NULL);
    }
}

static void StartWindowSnapGlide(HWND targetHwnd, const RECT& finalOuterRc, bool dismissPreviewOnEnd) {
    if (!targetHwnd || !IsWindow(targetHwnd)) {
        if (dismissPreviewOnEnd) HidePreviewImmediately();
        return;
    }
    RECT startRc;
    if (!g_hTrayWnd || !AreWin11ClientAnimationsEnabled() || !GetWindowRect(targetHwnd, &startRc) || EqualRect(&startRc, &finalOuterRc)) {
        SetWindowPos(targetHwnd, NULL, finalOuterRc.left, finalOuterRc.top,
                     finalOuterRc.right - finalOuterRc.left, finalOuterRc.bottom - finalOuterRc.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        if (dismissPreviewOnEnd) HidePreviewImmediately();
        return;
    }
    if (g_qpcFreq.QuadPart == 0) QueryPerformanceFrequency(&g_qpcFreq);
    g_glideHwnd        = targetHwnd;
    g_glideStartRc     = startRc;
    g_glideEndRc       = finalOuterRc;
    g_glideHidePreview = dismissPreviewOnEnd;
    QueryPerformanceCounter(&g_glideStartQpc);
    SetTimer(g_hTrayWnd, TIMER_COMMIT_GLIDE, 8, NULL);
}

static void StepWindowSnapGlide() {
    if (!g_glideHwnd || !IsWindow(g_glideHwnd)) {
        if (g_hTrayWnd) KillTimer(g_hTrayWnd, TIMER_COMMIT_GLIDE);
        g_glideHwnd = NULL;
        if (g_glideHidePreview) HidePreviewImmediately();
        return;
    }
    LARGE_INTEGER nowQpc;
    QueryPerformanceCounter(&nowQpc);
    double elapsedMs = (g_qpcFreq.QuadPart > 0 && AreWin11ClientAnimationsEnabled())
        ? ((double)(nowQpc.QuadPart - g_glideStartQpc.QuadPart) * 1000.0 / (double)g_qpcFreq.QuadPart)
        : kWin11FastDurationMs;
    double t = elapsedMs / kWin11FastDurationMs; // Exact 167ms WinUI 3 ControlFastAnimationDuration
    if (t >= 1.0) {
        if (g_hTrayWnd) KillTimer(g_hTrayWnd, TIMER_COMMIT_GLIDE);
        HWND doneHwnd = g_glideHwnd;
        bool hidePrev = g_glideHidePreview;
        g_glideHwnd = NULL;
        SetWindowPos(doneHwnd, NULL, g_glideEndRc.left, g_glideEndRc.top,
                     g_glideEndRc.right - g_glideEndRc.left, g_glideEndRc.bottom - g_glideEndRc.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        if (hidePrev) HidePreviewImmediately();
        return;
    }
    double e = Win11CubicBezierFastOutSlowIn(t); // Exact Windows 11 cubic-bezier(0, 0, 0, 1)
    int curL = (int)LerpLong(g_glideStartRc.left,   g_glideEndRc.left,   e);
    int curT = (int)LerpLong(g_glideStartRc.top,    g_glideEndRc.top,    e);
    int curR = (int)LerpLong(g_glideStartRc.right,  g_glideEndRc.right,  e);
    int curB = (int)LerpLong(g_glideStartRc.bottom, g_glideEndRc.bottom, e);
    SetWindowPos(g_glideHwnd, NULL, curL, curT, MaxL(64, curR - curL), MaxL(64, curB - curT),
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
}

static void HandleSnapCommitMessage(WPARAM wParam, LPARAM lParam) {
    if (!g_hcfg.enabled || g_hcfg.seamDragSnap != 2) {
        HidePreviewImmediately();
        return;
    }
    int outX = (int)(short)LOWORD(wParam);
    int outY = (int)(short)HIWORD(wParam);
    int outW = (int)(short)LOWORD(lParam);
    int outH = (int)(short)HIWORD(lParam);
    HWND target = (g_previewDragHwnd && IsWindow(g_previewDragHwnd)) ? g_previewDragHwnd : NULL;
    if (!target) {
        HWND fg = GetForegroundWindow();
        if (fg) target = GetAncestor(fg, GA_ROOT);
    }
    if (!target || outW <= 0 || outH <= 0) {
        HidePreviewImmediately();
        return;
    }
    RECT finalOuter = { outX, outY, outX + outW, outY + outH };
    StartWindowSnapGlide(target, finalOuter, true);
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
    DrawTextW(hdc, L"SurroundSplit v2.2.0 \u2014 Live Display Topology", -1, &titleRc, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);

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
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_BEZELSPAWN, BM_SETCHECK, g_hcfg.autoFixBezelSpawns  ? BST_CHECKED : BST_UNCHECKED, 0);
    int snapIdx = (g_hcfg.seamDragSnap == 2) ? 1 : 0;
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_DRAGSNAP,   CB_SETCURSEL, snapIdx, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_MOVEKEYS,   BM_SETCHECK, g_hcfg.moveMonitorHotkeys  ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SNAPKEYS,   BM_SETCHECK, g_hcfg.snapHotkeys         ? BST_CHECKED : BST_UNCHECKED, 0);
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

    SetDlgItemInt(g_hSettingsWnd, IDC_EDT_BEZELGAP, (UINT)g_hcfg.bezelGapPx, FALSE);
    SetDlgItemTextW(g_hSettingsWnd, IDC_EDT_EXCLUDED, g_hcfg.excludedProcesses);
}

static void SaveSettingsFromControls() {
    if (!g_hSettingsWnd) return;
    WriteIniInt(L"Enabled",             SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ENABLED,    BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"SplitMaximize",       SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SPLITMAX,   BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"SplitFullscreen",     SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SPLITFS,    BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"ZeroSpillBorders",    SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_ZEROSPILL,  BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"AutoFixBezelSpawns",  SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_BEZELSPAWN, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    int snapIdx = (int)SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_DRAGSNAP, CB_GETCURSEL, 0, 0);
    int snapVal = (snapIdx == 1) ? 2 : 0;
    WriteIniInt(L"SeamDragSnap", snapVal);
    WriteIniInt(L"MoveMonitorHotkeys",  SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_MOVEKEYS,   BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"SnapHotkeys",         SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_SNAPKEYS,   BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"TrayIcon",            SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_TRAYICON,   BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);
    WriteIniInt(L"AutoPatchNvSmartMax", SendDlgItemMessageW(g_hSettingsWnd, IDC_CHK_AUTONV,     BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0);

    int gridIdx = (int)SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_GRID, CB_GETCURSEL, 0, 0);
    int gridVal = (gridIdx >= 1 && gridIdx <= 3) ? (gridIdx + 1) : 0;
    WriteIniInt(L"GridColumns", gridVal);

    int modIdx = (int)SendDlgItemMessageW(g_hSettingsWnd, IDC_CMB_SPANMOD, CB_GETCURSEL, 0, 0);
    int modVal = (modIdx == 0) ? 1 : (modIdx == 1 ? 2 : (modIdx == 2 ? 3 : 0));
    WriteIniInt(L"SpanModifier", modVal);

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
    IDC_LBL_DRAGSNAP = 2106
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
        { IDC_CHK_ENABLED,    xL, y + stepY * 0, fullW, rowH },
        { IDC_CHK_SPLITMAX,   xL, y + stepY * 1, fullW, rowH },
        { IDC_CHK_SPLITFS,    xL, y + stepY * 2, fullW, rowH },
        { IDC_CHK_ZEROSPILL,  xL, y + stepY * 3, fullW, rowH },
        { IDC_CHK_BEZELSPAWN, xL, y + stepY * 4, fullW, rowH },
        { IDC_LBL_DRAGSNAP,   xL,                y + stepY * 5 + ScalePx(3, dpi), ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_CMB_DRAGSNAP,   ScalePx(194, dpi), y + stepY * 5 - ScalePx(1, dpi), ScalePx(504, dpi), ScalePx(160, dpi) },
        { IDC_CHK_MOVEKEYS,   xL, y + stepY * 6 + ScalePx(3, dpi), fullW, rowH },
        { IDC_CHK_SNAPKEYS,   xL, y + stepY * 7 + ScalePx(3, dpi), fullW, rowH },
        { IDC_CHK_TRAYICON,   xL,                y + stepY * 8 + ScalePx(3, dpi), ScalePx(325, dpi), rowH },
        { IDC_CHK_AUTONV,     ScalePx(360, dpi), y + stepY * 8 + ScalePx(3, dpi), ScalePx(338, dpi), rowH }
    };
    for (size_t i = 0; i < sizeof(boxes) / sizeof(boxes[0]); ++i) {
        HWND c = GetDlgItem(hwnd, boxes[i].id);
        if (c) {
            SendMessageW(c, WM_SETFONT, (WPARAM)g_hFontUi, FALSE);
            SetWindowPos(c, NULL, boxes[i].x, boxes[i].y, boxes[i].w, boxes[i].h, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    y += stepY * 8 + ScalePx(36, dpi);

    CtrlBox tail[] = {
        { IDC_LBL_GRID,     xL,                y + ScalePx(4, dpi), ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_CMB_GRID,     ScalePx(194, dpi), y,                   ScalePx(266, dpi), ScalePx(180, dpi) },
        { IDC_LBL_BEZELGAP, ScalePx(480, dpi), y + ScalePx(4, dpi), ScalePx(118, dpi), ScalePx(22, dpi) },
        { IDC_EDT_BEZELGAP, ScalePx(602, dpi), y,                   ScalePx(96, dpi),  ScalePx(25, dpi) },
        { IDC_LBL_SPANMOD,  xL,                y + ScalePx(40, dpi),ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_CMB_SPANMOD,  ScalePx(194, dpi), y + ScalePx(36, dpi),ScalePx(266, dpi), ScalePx(180, dpi) },
        { IDC_LBL_TOGGLE,   ScalePx(480, dpi), y + ScalePx(40, dpi),ScalePx(218, dpi), ScalePx(22, dpi) },
        { IDC_LBL_EXCLUDED, xL,                y + ScalePx(76, dpi),ScalePx(168, dpi), ScalePx(22, dpi) },
        { IDC_EDT_EXCLUDED, ScalePx(194, dpi), y + ScalePx(72, dpi),ScalePx(504, dpi), ScalePx(25, dpi) },
        { IDC_BTN_SAVE,     xL,                y + ScalePx(114, dpi),ScalePx(174, dpi),ScalePx(34, dpi) },
        { IDC_BTN_GATHER,   ScalePx(208, dpi), y + ScalePx(114, dpi),ScalePx(154, dpi),ScalePx(34, dpi) },
        { IDC_BTN_FIXNV,    ScalePx(374, dpi), y + ScalePx(114, dpi),ScalePx(174, dpi),ScalePx(34, dpi) },
        { IDC_BTN_CLOSE,    ScalePx(560, dpi), y + ScalePx(114, dpi),ScalePx(138, dpi),ScalePx(34, dpi) }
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
        AddChildCtrl(hwnd, L"STATIC", L"Window Drag-Snap Mode:", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_DRAGSNAP);
        HWND hSnapCmb = AddChildCtrl(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 0, 0, 10, 100, IDC_CMB_DRAGSNAP);
        SendMessageW(hSnapCmb, CB_ADDSTRING, 0, (LPARAM)L"100% Native Windows 11 Snap Only (Zero Overlap - Recommended)");
        SendMessageW(hSnapCmb, CB_ADDSTRING, 0, (LPARAM)L"Native Win11 Snap + Inner Bezel Pause Only (150ms Hold at Center Seam)");
        AddChildCtrl(hwnd, L"BUTTON", L"Monitor Hop && Power Hotkeys (Ctrl+Alt+L/R, Win+Alt+S/C/T/Home)",        BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 10, 10, IDC_CHK_MOVEKEYS);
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
        AddChildCtrl(hwnd, L"STATIC", L"Excluded Apps (.exe):", SS_NOPREFIX, 0, 0, 10, 10, IDC_LBL_EXCLUDED);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP, 0, 0, 10, 10, hwnd, (HMENU)IDC_EDT_EXCLUDED, GetModuleHandleW(NULL), NULL);

        AddChildCtrl(hwnd, L"BUTTON", L"Save && Apply Live",  BS_DEFPUSHBUTTON | WS_TABSTOP, 0, 0, 10, 10, IDC_BTN_SAVE);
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
            case IDC_BTN_SAVE:   SaveSettingsFromControls(); break;
            case IDC_BTN_GATHER: HandleGatherWindowsHotkey(); break;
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
        RECT wr = { 0, 0, ScalePx(720, dpi), ScalePx(582, dpi) };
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
            L"SurroundSplit v2.2.0 \u2014 Settings & Multi-Monitor Dashboard",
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
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.autoFixBezelSpawns ? MF_CHECKED : 0), IDM_TOGGLE_BEZELSPAWN, L"Auto-Center Bezel-Split Popups");
    HMENU hSnapMenu = CreatePopupMenu();
    AppendMenuW(hSnapMenu, MF_STRING | (g_hcfg.seamDragSnap == 0 ? MF_CHECKED : 0), IDM_SNAPMODE_NATIVE, L"100% Native Windows 11 Snap Only (Default - Zero Overlap)");
    AppendMenuW(hSnapMenu, MF_STRING | (g_hcfg.seamDragSnap == 2 ? MF_CHECKED : 0), IDM_SNAPMODE_BEZEL,  L"Native Win11 Snap + Inner Bezel Pause Only (150ms Hold)");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hSnapMenu, L"Window Drag-Snap Mode");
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
    AppendMenuW(hMenu, MF_STRING, IDM_GATHER_WINDOWS, L"Gather Stranded Windows Here (Win+Alt+Home)");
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
    if (g_msgSnapPreview != 0 && uMsg == g_msgSnapPreview) {
        UpdateSnapPreviewOverlay(wParam, lParam);
        return 0;
    }
    if (g_msgSnapCommit != 0 && uMsg == g_msgSnapCommit) {
        HandleSnapCommitMessage(wParam, lParam);
        return 0;
    }
    if (uMsg == WM_TIMER && wParam == TIMER_COMMIT_GLIDE) {
        StepWindowSnapGlide();
        return 0;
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
            case IDM_OPEN_SETTINGS:     OpenSettingsWindow(); break;
            case IDM_TOGGLE_ENABLE:     WriteIniInt(L"Enabled",            g_hcfg.enabled ? 0 : 1);            ReloadAndBroadcast(); break;
            case IDM_TOGGLE_MAX:        WriteIniInt(L"SplitMaximize",      g_hcfg.splitMaximize ? 0 : 1);      ReloadAndBroadcast(); break;
            case IDM_TOGGLE_FS:         WriteIniInt(L"SplitFullscreen",    g_hcfg.splitFullscreen ? 0 : 1);    ReloadAndBroadcast(); break;
            case IDM_TOGGLE_ZEROSPILL:  WriteIniInt(L"ZeroSpillBorders",   g_hcfg.zeroSpillBorders ? 0 : 1);   ReloadAndBroadcast(); break;
            case IDM_TOGGLE_BEZELSPAWN: WriteIniInt(L"AutoFixBezelSpawns", g_hcfg.autoFixBezelSpawns ? 0 : 1); ReloadAndBroadcast(); break;
            case IDM_SNAPMODE_FULL:     WriteIniInt(L"SeamDragSnap", 0); ReloadAndBroadcast(); break;
            case IDM_SNAPMODE_BEZEL:    WriteIniInt(L"SeamDragSnap", 2); ReloadAndBroadcast(); break;
            case IDM_SNAPMODE_NATIVE:   WriteIniInt(L"SeamDragSnap", 0); ReloadAndBroadcast(); break;
            case IDM_TOGGLE_MOVEKEYS:   WriteIniInt(L"MoveMonitorHotkeys", g_hcfg.moveMonitorHotkeys ? 0 : 1); ReloadAndBroadcast(); break;
            case IDM_TOGGLE_SNAPKEYS:   WriteIniInt(L"SnapHotkeys",        g_hcfg.snapHotkeys ? 0 : 1);        ReloadAndBroadcast(); break;
            case IDM_GRID_AUTO:         WriteIniInt(L"GridColumns", 0); ReloadAndBroadcast(); break;
            case IDM_GRID_2:            WriteIniInt(L"GridColumns", 2); ReloadAndBroadcast(); break;
            case IDM_GRID_3:            WriteIniInt(L"GridColumns", 3); ReloadAndBroadcast(); break;
            case IDM_GRID_4:            WriteIniInt(L"GridColumns", 4); ReloadAndBroadcast(); break;
            case IDM_MOD_NONE:          WriteIniInt(L"SpanModifier", 0); ReloadAndBroadcast(); break;
            case IDM_MOD_SHIFT:         WriteIniInt(L"SpanModifier", 1); ReloadAndBroadcast(); break;
            case IDM_MOD_CTRL:          WriteIniInt(L"SpanModifier", 2); ReloadAndBroadcast(); break;
            case IDM_MOD_ALT:           WriteIniInt(L"SpanModifier", 3); ReloadAndBroadcast(); break;
            case IDM_GATHER_WINDOWS:    HandleGatherWindowsHotkey(); break;
            case IDM_RELOAD_CONFIG:     ReloadAndBroadcast(); break;
            case IDM_HIDE_TRAY:         WriteIniInt(L"TrayIcon", 0); ReloadAndBroadcast(); break;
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

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int) {
    SetProcessShutdownParameters(0x100, SHUTDOWN_NORETRY);
    EnablePerMonitorDpiV2();

#ifdef _WIN64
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
    g_msgReload         = RegisterWindowMessageW(L"SurroundSplit_ReloadMsg");
    g_msgSnapPreview    = RegisterWindowMessageW(L"SurroundSplit_SnapPreviewMsg");
    g_msgSnapCommit     = RegisterWindowMessageW(L"SurroundSplit_SnapCommitMsg");
    g_msgOpenGui        = msgOpenGui;
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    LoadHostConfig();
    ApplyHotkeys();

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = TrayWndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = L"SurroundSplitTrayWnd";
    RegisterClassExW(&wc);

    g_hTrayWnd = CreateWindowExW(0, L"SurroundSplitTrayWnd", L"SurroundSplit", 0, 0, 0, 0, 0, NULL, NULL, hInst, NULL);
    AllowUipiMessage(g_hTrayWnd, g_msgSnapPreview);
    AllowUipiMessage(g_hTrayWnd, g_msgSnapCommit);
    AllowUipiMessage(g_hTrayWnd, g_msgOpenGui);
    EnsurePreviewWindow(hInst);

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

    EnumWindows(BroadcastMsgEnumProc, (LPARAM)msgAttach);

    HANDLE waitHandles[2] = { hQuitEvent, NULL };
    DWORD  waitCount = 1;
#ifndef _WIN64
    if (hParentProc) {
        waitHandles[1] = hParentProc;
        waitCount = 2;
    }
#endif
    bool running = true;
    while (running) {
        DWORD wait = MsgWaitForMultipleObjects(waitCount, waitHandles, FALSE, INFINITE, QS_ALLINPUT);
        if (wait < WAIT_OBJECT_0 + waitCount) {
            running = false;
        } else if (wait == WAIT_OBJECT_0 + waitCount) {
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
    for (int id = HK_SPAN_FS; id <= HK_GATHER_WINS; ++id) {
        UnregisterHotKey(NULL, id);
    }
    if (g_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_trayAdded = false;
    }
    if (g_hSettingsWnd) DestroyWindow(g_hSettingsWnd);
    if (g_hPreviewWnd)  DestroyWindow(g_hPreviewWnd);
    if (g_hTrayWnd)     DestroyWindow(g_hTrayWnd);
    if (g_hFontUi)      DeleteObject(g_hFontUi);
    if (g_hFontBold)    DeleteObject(g_hFontBold);
    if (g_hFontSmall)   DeleteObject(g_hFontSmall);
    if (ownTrayIcon && hTrayIcon) DestroyIcon(hTrayIcon);
#endif
    EnumWindows(BroadcastMsgEnumProc, (LPARAM)msgDetach);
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
