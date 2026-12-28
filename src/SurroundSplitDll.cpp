#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>
#include <guiddef.h>
#include <dwmapi.h>
#ifdef _WIN64
#include <windows.ui.composition.h>
#endif
#include <tlhelp32.h>
#include <wchar.h>
#include <string.h>
#include <stdlib.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "gdi32.lib")

#ifndef DWMWA_EXTENDED_FRAME_BOUNDS
#define DWMWA_EXTENDED_FRAME_BOUNDS 9
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef SM_CXPADDEDBORDER
#define SM_CXPADDEDBORDER 92
#endif
#ifndef LOAD_LIBRARY_AS_IMAGE_RESOURCE
#define LOAD_LIBRARY_AS_IMAGE_RESOURCE 0x00000020
#endif
#ifndef LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE
#define LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE 0x00000040
#endif
#ifndef GET_MODULE_HANDLE_EX_FLAG_PIN
#define GET_MODULE_HANDLE_EX_FLAG_PIN 0x00000001
#endif
#ifndef GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 0x00000002
#endif
#ifndef GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 0x00000004
#endif
#ifndef TME_HOVER
#define TME_HOVER 0x00000001
#endif
#ifndef HOVER_DEFAULT
#define HOVER_DEFAULT 0xFFFFFFFF
#endif
#ifndef TIMER_ALL_ACCESS
#define TIMER_ALL_ACCESS 0x001F0003
#endif

static const HMONITOR HMON_VIRTUAL_FULL = (HMONITOR)(ULONG_PTR)0x7FFE5350;
static const HMONITOR HMON_VIRTUAL_COL1 = (HMONITOR)(ULONG_PTR)0x7FFE5353;
static const HMONITOR HMON_VIRTUAL_COL2 = (HMONITOR)(ULONG_PTR)0x7FFE5354;
static const HMONITOR HMON_VIRTUAL_COL3 = (HMONITOR)(ULONG_PTR)0x7FFE5355;
static const UINT_PTR kSubclassId       = 0x53534D2B;
static const COLORREF kPinnedBorderRgb  = RGB(0, 188, 242);

static LONG MinL(LONG a, LONG b) { return (a < b) ? a : b; }
static LONG MaxL(LONG a, LONG b) { return (a > b) ? a : b; }

struct SplitConfig {
    bool enabled;
    int  gridColumns;        // 0 = Auto (1x2 / 1x3 / 1x4), 2 = 1x2, 3 = 1x3, 4 = 1x4
    int  minSurroundWidth;   // default 3000
    int  bezelGapPx;         // default 0 (for NVIDIA Bezel-Corrected resolutions)
    bool splitMaximize;
    bool splitFullscreen;
    bool zeroSpillBorders;
    bool autoFixBezelSpawns;
    bool fastTaskbar;
    int  taskbarAnimMs;      // 0..1 = Instant (no slide), 2..500 = VSync show/hide slide duration in ms (default 95)
    int  spanModifier;       // 0 = None, 1 = Shift, 2 = Ctrl, 3 = Alt
};

static SplitConfig g_cfg = { true, 0, 3000, 0, true, true, true, true, true, 95, 1 };
static wchar_t       g_iniPath[MAX_PATH]       = { 0 };
static wchar_t       g_exeBaseName[MAX_PATH]   = { 0 };
static bool          g_userExcluded            = false;
static volatile LONG g_noIatVirtualMonitors    = 0;

typedef BOOL     (WINAPI *PFN_EnumDisplayMonitors)(HDC, LPCRECT, MONITORENUMPROC, LPARAM);
typedef BOOL     (WINAPI *PFN_GetMonitorInfoW)(HMONITOR, LPMONITORINFO);
typedef BOOL     (WINAPI *PFN_GetMonitorInfoA)(HMONITOR, LPMONITORINFO);
typedef HMONITOR (WINAPI *PFN_MonitorFromWindow)(HWND, DWORD);
typedef HMONITOR (WINAPI *PFN_MonitorFromRect)(LPCRECT, DWORD);
typedef HMONITOR (WINAPI *PFN_MonitorFromPoint)(POINT, DWORD);
typedef int      (WINAPI *PFN_GetSystemMetrics)(int);
typedef HRESULT  (WINAPI *PFN_GetDpiForMonitor)(HMONITOR, int, UINT*, UINT*);
typedef HRESULT  (WINAPI *PFN_GetScaleFactorForMonitor)(HMONITOR, int*);
typedef FARPROC  (WINAPI *PFN_GetProcAddress)(HMODULE, LPCSTR);
typedef HMODULE  (WINAPI *PFN_LoadLibraryW)(LPCWSTR);
typedef HMODULE  (WINAPI *PFN_LoadLibraryA)(LPCSTR);
typedef HMODULE  (WINAPI *PFN_LoadLibraryExW)(LPCWSTR, HANDLE, DWORD);
typedef HMODULE  (WINAPI *PFN_LoadLibraryExA)(LPCSTR, HANDLE, DWORD);
typedef UINT     (WINAPI *PFN_GetDpiForWindow)(HWND);
typedef int      (WINAPI *PFN_GetSystemMetricsForDpi)(int, UINT);
typedef BOOL     (WINAPI *PFN_IsWindowArranged)(HWND);
typedef UINT_PTR (WINAPI *PFN_SetTimer)(HWND, UINT_PTR, UINT, TIMERPROC);
typedef BOOL     (WINAPI *PFN_TrackMouseEvent)(LPTRACKMOUSEEVENT);
typedef VOID     (WINAPI *PFN_SetThreadpoolTimer)(PVOID, PFILETIME, DWORD, DWORD);
typedef BOOL     (WINAPI *PFN_SetThreadpoolTimerEx)(PVOID, PFILETIME, DWORD, DWORD);
typedef BOOL      (WINAPI *PFN_SystemParametersInfoW)(UINT, UINT, PVOID, UINT);
typedef DWORD     (WINAPI *PFN_GetTickCount)(VOID);
typedef ULONGLONG (WINAPI *PFN_GetTickCount64)(VOID);
typedef VOID      (WINAPI *PFN_Sleep)(DWORD);

typedef LRESULT  (CALLBACK *SUBCLASSPROC_T)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
typedef BOOL     (WINAPI *PFN_SetWindowSubclass)(HWND, SUBCLASSPROC_T, UINT_PTR, DWORD_PTR);
typedef BOOL     (WINAPI *PFN_RemoveWindowSubclass)(HWND, SUBCLASSPROC_T, UINT_PTR);
typedef LRESULT  (WINAPI *PFN_DefSubclassProc)(HWND, UINT, WPARAM, LPARAM);

static PFN_EnumDisplayMonitors    Real_EnumDisplayMonitors    = NULL;
static PFN_GetMonitorInfoW        Real_GetMonitorInfoW        = NULL;
static PFN_GetMonitorInfoA        Real_GetMonitorInfoA        = NULL;
static PFN_MonitorFromWindow      Real_MonitorFromWindow      = NULL;
static PFN_MonitorFromRect        Real_MonitorFromRect        = NULL;
static PFN_MonitorFromPoint       Real_MonitorFromPoint       = NULL;
static PFN_GetSystemMetrics          Real_GetSystemMetrics          = NULL;
static PFN_GetDpiForMonitor          Real_GetDpiForMonitor          = NULL;
static PFN_GetScaleFactorForMonitor  Real_GetScaleFactorForMonitor  = NULL;
static PFN_GetProcAddress            Real_GetProcAddress            = NULL;
static PFN_LoadLibraryW           Real_LoadLibraryW           = NULL;
static PFN_LoadLibraryA           Real_LoadLibraryA           = NULL;
static PFN_LoadLibraryExW         Real_LoadLibraryExW         = NULL;
static PFN_LoadLibraryExA         Real_LoadLibraryExA         = NULL;
static PFN_GetDpiForWindow        fnGetDpiForWindow           = NULL;
static PFN_GetSystemMetricsForDpi fnGetSystemMetricsForDpi    = NULL;
static PFN_IsWindowArranged       fnIsWindowArranged          = NULL;
static PFN_SetTimer               Real_SetTimer               = NULL;
static PFN_TrackMouseEvent        Real_TrackMouseEvent        = NULL;
static PFN_SetThreadpoolTimer     Real_SetThreadpoolTimer     = NULL;
static PFN_SetThreadpoolTimer     Real_SetThreadpoolTimerKB   = NULL;
static PFN_SetThreadpoolTimer     Real_SetThreadpoolTimerNt   = NULL;
static PFN_SetThreadpoolTimerEx   Real_SetThreadpoolTimerEx   = NULL;
static PFN_SetThreadpoolTimerEx   Real_SetThreadpoolTimerExKB = NULL;
static PFN_SetThreadpoolTimerEx   Real_SetThreadpoolTimerExNt = NULL;
static PFN_SystemParametersInfoW  Real_SystemParametersInfoW  = NULL;
static PFN_GetTickCount           Real_GetTickCountK32        = NULL;
static PFN_GetTickCount           Real_GetTickCountKB         = NULL;
static PFN_GetTickCount64         Real_GetTickCount64K32      = NULL;
static PFN_GetTickCount64         Real_GetTickCount64KB       = NULL;
static PFN_Sleep                  Real_SleepK32               = NULL;
static PFN_Sleep                  Real_SleepKB                = NULL;
static LONGLONG                   g_qpcFreq                   = 0;
static HANDLE                     g_hSlideTimer               = NULL;

static PFN_SetWindowSubclass      fnSetWindowSubclass         = NULL;
static PFN_RemoveWindowSubclass   fnRemoveWindowSubclass      = NULL;
static PFN_DefSubclassProc        fnDefSubclassProc           = NULL;

static HMODULE          g_hSelf            = NULL;
static bool             g_skipProcess      = false;
static bool             g_isExplorer       = false;
static INIT_ONCE        g_initOnce         = INIT_ONCE_STATIC_INIT;
static HMONITOR         g_realSurroundMon  = NULL;
static volatile LONG    g_shuttingDown       = 0;
static volatile LONG    g_lastReloadTick     = 0;
static volatile LONG    g_lastExpPatchTick   = 0;
static volatile LONG    g_expTaskbarViewDone = 0;
static UINT             g_msgAttach        = 0;
static UINT             g_msgDetach        = 0;
static UINT             g_msgReload        = 0;

static CRITICAL_SECTION g_lock;
static bool             g_lockReady        = false;
static HMODULE          g_patchedMods[256];
static int              g_patchedModCount  = 0;
static HWND             g_subHwnds[512];
static int              g_subHwndCount     = 0;

static bool MatchExcludedList(const wchar_t* list, const wchar_t* exeName) {
    if (!list || !list[0] || !exeName || !exeName[0]) return false;
    const wchar_t* p = list;
    while (*p) {
        while (*p == L' ' || *p == L'\t' || *p == L',' || *p == L';') ++p;
        if (!*p) break;
        const wchar_t* start = p;
        while (*p && *p != L',' && *p != L';') ++p;
        const wchar_t* end = p;
        while (end > start && (end[-1] == L' ' || end[-1] == L'\t')) --end;
        size_t len = (size_t)(end - start);
        if (len > 0 && len < MAX_PATH) {
            wchar_t tok[MAX_PATH];
            memcpy(tok, start, len * sizeof(wchar_t));
            tok[len] = L'\0';
            if (_wcsicmp(tok, exeName) == 0) return true;
        }
    }
    return false;
}

static void LoadConfig() {
    if (!g_iniPath[0] && g_hSelf) {
        wchar_t path[MAX_PATH];
        if (GetModuleFileNameW(g_hSelf, path, MAX_PATH) > 0) {
            wchar_t* slash = wcsrchr(path, L'\\');
            if (slash) {
                *(slash + 1) = L'\0';
                wcscpy_s(g_iniPath, path);
                wcscat_s(g_iniPath, L"config.ini");
            }
        }
    }
    if (!g_iniPath[0]) return;

    g_cfg.enabled            = GetPrivateProfileIntW(L"General", L"Enabled", 1, g_iniPath) != 0;
    g_cfg.gridColumns        = GetPrivateProfileIntW(L"General", L"GridColumns", 0, g_iniPath);
    g_cfg.minSurroundWidth   = GetPrivateProfileIntW(L"General", L"MinSurroundWidth", 3000, g_iniPath);
    if (g_cfg.minSurroundWidth < 1600) g_cfg.minSurroundWidth = 1600;
    g_cfg.bezelGapPx         = GetPrivateProfileIntW(L"General", L"BezelGapPx", 0, g_iniPath);
    if (g_cfg.bezelGapPx < 0 || g_cfg.bezelGapPx > 600) g_cfg.bezelGapPx = 0;
    g_cfg.splitMaximize      = GetPrivateProfileIntW(L"General", L"SplitMaximize", 1, g_iniPath) != 0;
    g_cfg.splitFullscreen    = GetPrivateProfileIntW(L"General", L"SplitFullscreen", 1, g_iniPath) != 0;
    g_cfg.zeroSpillBorders   = GetPrivateProfileIntW(L"General", L"ZeroSpillBorders", 1, g_iniPath) != 0;
    g_cfg.autoFixBezelSpawns = GetPrivateProfileIntW(L"General", L"AutoFixBezelSpawns", 1, g_iniPath) != 0;
    g_cfg.fastTaskbar        = GetPrivateProfileIntW(L"General", L"FastTaskbar", 1, g_iniPath) != 0;
    g_cfg.taskbarAnimMs      = GetPrivateProfileIntW(L"General", L"TaskbarAnimMs", 95, g_iniPath);
    if (g_cfg.taskbarAnimMs < 0) g_cfg.taskbarAnimMs = 0;
    if (g_cfg.taskbarAnimMs > 500) g_cfg.taskbarAnimMs = 500;
    g_cfg.spanModifier       = GetPrivateProfileIntW(L"General", L"SpanModifier", 1, g_iniPath);

    wchar_t excl[1024];
    excl[0] = L'\0';
    GetPrivateProfileStringW(L"General", L"ExcludedProcesses", L"", excl, 1024, g_iniPath);
    g_userExcluded = MatchExcludedList(excl, g_exeBaseName);
}

static bool IsSpanModifierPressed() {
    switch (g_cfg.spanModifier) {
        case 1: return (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        case 2: return (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        case 3: return (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        default: return false;
    }
}

static int GetSurroundColumns(const MONITORINFOEXW& mi) {
    int w = mi.rcMonitor.right - mi.rcMonitor.left;
    int h = mi.rcMonitor.bottom - mi.rcMonitor.top;
    if (w < g_cfg.minSurroundWidth || h <= 0 || w < h * 2) return 1;
    if (g_cfg.gridColumns >= 2 && g_cfg.gridColumns <= 4) return g_cfg.gridColumns;
    if (w * 10 >= h * 62) return 4;
    if (w * 10 >= h * 45) return 3;
    return 2;
}

static bool IsSurroundMonitorInfo(const MONITORINFOEXW& mi) {
    return GetSurroundColumns(mi) > 1;
}

static void GetColBounds(const MONITORINFOEXW& full, int cols, int col, LONG& outL, LONG& outR) {
    if (cols <= 1) {
        outL = full.rcMonitor.left;
        outR = full.rcMonitor.right;
        return;
    }
    if (col < 0) col = 0;
    if (col >= cols) col = cols - 1;

    int gap = g_cfg.bezelGapPx;
    int totalW = full.rcMonitor.right - full.rcMonitor.left;
    int usableW = totalW - gap * (cols - 1);
    if (usableW < cols * 320) {
        gap = 0;
        usableW = totalW;
    }
    int colW = usableW / cols;
    outL = full.rcMonitor.left + col * (colW + gap);
    outR = (col == cols - 1) ? full.rcMonitor.right : (outL + colW);
}

static HMONITOR VirtualHandleForCol(HMONITOR realMon, int col) {
    if (col == 1) return HMON_VIRTUAL_COL1;
    if (col == 2) return HMON_VIRTUAL_COL2;
    if (col == 3) return HMON_VIRTUAL_COL3;
    return realMon;
}

static bool IsVirtualColHandle(HMONITOR hMon, int& outCol) {
    if (hMon == HMON_VIRTUAL_COL1) { outCol = 1; return true; }
    if (hMon == HMON_VIRTUAL_COL2) { outCol = 2; return true; }
    if (hMon == HMON_VIRTUAL_COL3) { outCol = 3; return true; }
    return false;
}

static bool IsFramelessFullscreenStyle(LONG style) {
    return (style & (WS_CAPTION | WS_THICKFRAME)) == 0;
}

static bool IsDesktopMaximizedStyle(LONG style) {
    return ((style & WS_MAXIMIZE) != 0) && !IsFramelessFullscreenStyle(style);
}

static bool HasRecentSpanMaximizeIntent(HWND hwnd) {
    if (IsSpanModifierPressed()) return true;
    if (!hwnd) return false;
    HWND root = GetAncestor(hwnd, GA_ROOT);
    if (!root) root = hwnd;
    DWORD tick = (DWORD)(ULONG_PTR)GetPropW(root, L"SSM_SpanMaxTick");
    if (tick != 0) {
        DWORD now = GetTickCount() | 1;
        if ((now - tick) < 900) return true;
        RemovePropW(root, L"SSM_SpanMaxTick");
    }
    return false;
}

static bool IsWindowSpannedMode(HWND hwnd) {
    if (!hwnd) return false;
    HWND root = GetAncestor(hwnd, GA_ROOT);
    if (!root) root = hwnd;
    if (GetPropW(root, L"SSM_InSpanMMI") != NULL) return true;
    if (GetPropW(root, L"SSM_SpanMax") != NULL || GetPropW(root, L"SSM_PreMinSpanMax") != NULL) return true;
    if (IsDesktopMaximizedStyle(GetWindowLongW(root, GWL_STYLE)) && HasRecentSpanMaximizeIntent(root)) return true;
    ULONG_PTR fsMode = (ULONG_PTR)GetPropW(root, L"SSM_SpanFS");
    if (fsMode == 2) return true;
    if (fsMode == 1) {
        DWORD tick = (DWORD)(ULONG_PTR)GetPropW(root, L"SSM_SpanTick");
        if (tick != 0 && ((GetTickCount() | 1) - tick) < 2500) return true;
    }
    return false;
}

static BOOL CALLBACK FindSurroundEnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM lParam) {
    if (!Real_GetMonitorInfoW) return TRUE;
    MONITORINFOEXW mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (Real_GetMonitorInfoW(hMon, &mi) && IsSurroundMonitorInfo(mi)) {
        *(HMONITOR*)lParam = hMon;
        return FALSE;
    }
    return TRUE;
}

static HMONITOR ResolveRealSurroundMonitor() {
    if (!Real_GetMonitorInfoW) return NULL;
    HMONITOR cached = g_realSurroundMon;
    if (cached) {
        MONITORINFOEXW mi;
        ZeroMemory(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        if (Real_GetMonitorInfoW(cached, &mi) && IsSurroundMonitorInfo(mi)) {
            return cached;
        }
    }
    HMONITOR found = NULL;
    if (Real_EnumDisplayMonitors) {
        Real_EnumDisplayMonitors(NULL, NULL, FindSurroundEnumProc, (LPARAM)&found);
    }
    if (found) g_realSurroundMon = found;
    return found;
}

static void SplitSurroundInfo(const MONITORINFOEXW& full, int cols, int col, MONITORINFOEXW& out) {
    out = full;
    if (cols <= 1) return;
    if (col < 0) col = 0;
    if (col >= cols) col = cols - 1;

    LONG colL = 0, colR = 0;
    GetColBounds(full, cols, col, colL, colR);

    out.rcMonitor.left  = colL;
    out.rcMonitor.right = colR;
    if (out.rcWork.left < colL)  out.rcWork.left  = colL;
    if (out.rcWork.right > colR) out.rcWork.right = colR;

    if (col > 0) {
        out.dwFlags &= ~MONITORINFOF_PRIMARY;
        size_t len = wcslen(out.szDevice);
        if (len + 2 < CCHDEVICENAME) {
            out.szDevice[len]     = L'_';
            out.szDevice[len + 1] = (wchar_t)(L'1' + col);
            out.szDevice[len + 2] = L'\0';
        }
    }
}

static int XToColumn(int x, const MONITORINFOEXW& full, int cols) {
    if (cols <= 1) return 0;
    for (int c = 0; c < cols; ++c) {
        LONG colL = 0, colR = 0;
        GetColBounds(full, cols, c, colL, colR);
        int nextMid = (c < cols - 1) ? (int)(colR + g_cfg.bezelGapPx / 2) : (int)colR;
        if (x < nextMid) return c;
    }
    return cols - 1;
}

static bool IsParkedMinimizedPos(int x, int y) {
    return (x <= -24000 || y <= -24000);
}

static bool IsParkedMinimizedRect(const RECT& rc) {
    return IsParkedMinimizedPos((int)rc.left, (int)rc.top);
}

static void SnapshotPreMinimizeState(HWND hwnd, const MONITORINFOEXW& full, int cols) {
    if (!hwnd || cols <= 1) return;
    HWND root = GetAncestor(hwnd, GA_ROOT);
    if (!root) root = hwnd;

    ULONG_PTR existing = (ULONG_PTR)GetPropW(root, L"SSM_PreMinCol");
    if (existing >= 1 && (int)existing <= cols) return;

    if (GetPropW(root, L"SSM_SpanMax") != NULL) {
        SetPropW(root, L"SSM_PreMinSpanMax", (HANDLE)1);
    }

    int monW = full.rcMonitor.right - full.rcMonitor.left;
    int colW = monW / cols;
    int preCol = -1;

    RECT curRc;
    if (GetWindowRect(root, &curRc) && !IsParkedMinimizedRect(curRc)) {
        int curW = curRc.right - curRc.left;
        if (curW > 0 && curW <= (colW + 48)) {
            preCol = XToColumn(curRc.left + curW / 2, full, cols);
        }
    }

    if (preCol < 0) {
        ULONG_PTR saved = (ULONG_PTR)GetPropW(root, L"SSM_Col");
        if (saved >= 1 && (int)saved <= cols) {
            preCol = (int)(saved - 1);
        }
    }

    if (preCol < 0) {
        WINDOWPLACEMENT wpl;
        ZeroMemory(&wpl, sizeof(wpl));
        wpl.length = sizeof(wpl);
        if (GetWindowPlacement(root, &wpl) && !IsParkedMinimizedRect(wpl.rcNormalPosition)) {
            int nw = wpl.rcNormalPosition.right - wpl.rcNormalPosition.left;
            if (nw > 0 && nw < (monW - 64)) {
                preCol = XToColumn(wpl.rcNormalPosition.left + nw / 2, full, cols);
            }
        }
    }

    if (preCol >= 0 && preCol < cols) {
        SetPropW(root, L"SSM_PreMinCol", (HANDLE)(ULONG_PTR)(preCol + 1));
        SetPropW(root, L"SSM_Col",       (HANDLE)(ULONG_PTR)(preCol + 1));
    }
}

static int GetColForHwnd(HWND hwnd, const MONITORINFOEXW& full, int cols) {
    HWND root = GetAncestor(hwnd, GA_ROOT);
    if (!root) root = hwnd;

    int monW = full.rcMonitor.right - full.rcMonitor.left;
    int colW = monW / cols;

    DWORD moveTick = (DWORD)(ULONG_PTR)GetPropW(root, L"SSM_MoveTick");
    if (moveTick != 0) {
        DWORD now = GetTickCount() | 1;
        if ((now - moveTick) < 750) {
            ULONG_PTR moveCol = (ULONG_PTR)GetPropW(root, L"SSM_MoveCol");
            if (moveCol >= 1 && (int)moveCol <= cols) {
                SetPropW(root, L"SSM_Col", (HANDLE)moveCol);
                return (int)(moveCol - 1);
            }
        } else {
            RemovePropW(root, L"SSM_MoveTick");
            RemovePropW(root, L"SSM_MoveCol");
        }
    }

    ULONG_PTR preMinCol = (ULONG_PTR)GetPropW(root, L"SSM_PreMinCol");
    if (preMinCol >= 1 && (int)preMinCol <= cols) {
        SetPropW(root, L"SSM_Col", (HANDLE)preMinCol);
        return (int)(preMinCol - 1);
    }

    if (!IsIconic(root)) {
        RECT rc;
        if (GetWindowRect(root, &rc) && !IsParkedMinimizedRect(rc)) {
            int w = rc.right - rc.left;
            if (w > 0 && w <= (colW + 48)) {
                int col = XToColumn(rc.left + w / 2, full, cols);
                SetPropW(root, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
                return col;
            } else if (w > (colW + 48) && w < (monW - 64) && !IsDesktopMaximizedStyle(GetWindowLongW(root, GWL_STYLE))) {
                POINT pt;
                if (GetCursorPos(&pt) && pt.x >= full.rcMonitor.left && pt.x < full.rcMonitor.right) {
                    int col = XToColumn(pt.x, full, cols);
                    SetPropW(root, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
                    return col;
                }
                int col = XToColumn(rc.left + w / 2, full, cols);
                SetPropW(root, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
                return col;
            }
        }
    }

    ULONG_PTR saved = (ULONG_PTR)GetPropW(root, L"SSM_Col");
    if (saved >= 1 && (int)saved <= cols) {
        return (int)(saved - 1);
    }

    WINDOWPLACEMENT wp;
    ZeroMemory(&wp, sizeof(wp));
    wp.length = sizeof(wp);
    if (GetWindowPlacement(root, &wp) && !IsParkedMinimizedRect(wp.rcNormalPosition)) {
        int nw = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
        if (nw > 0 && nw < (monW - 64)) {
            int col = XToColumn(wp.rcNormalPosition.left + nw / 2, full, cols);
            SetPropW(root, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
            return col;
        }
    }

    POINT pt;
    if (GetCursorPos(&pt)) {
        int col = XToColumn(pt.x, full, cols);
        SetPropW(root, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
        return col;
    }
    return 0;
}

static bool IsVirtualSplitActive() {
    return !g_shuttingDown && g_cfg.enabled && g_cfg.splitFullscreen && !g_userExcluded && !g_isExplorer && (g_noIatVirtualMonitors == 0);
}

struct EnumMonCtx {
    MONITORENUMPROC userProc;
    LPARAM          userData;
    bool            hasClip;
    RECT            clipRect;
};

static BOOL CALLBACK InternalMonEnumProc(HMONITOR hMon, HDC hdcMon, LPRECT lprcMon, LPARAM lParam) {
    EnumMonCtx* ctx = (EnumMonCtx*)lParam;
    MONITORINFOEXW mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);

    if (IsVirtualSplitActive() && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMon, &mi)) {
        int cols = GetSurroundColumns(mi);
        if (cols > 1) {
            g_realSurroundMon = hMon;
            RECT base = lprcMon ? *lprcMon : mi.rcMonitor;

            for (int c = 0; c < cols; ++c) {
                LONG colL = 0, colR = 0;
                GetColBounds(mi, cols, c, colL, colR);
                RECT rCol = { colL, base.top, colR, base.bottom };
                RECT tmp;
                if (!ctx->hasClip || IntersectRect(&tmp, &rCol, &ctx->clipRect)) {
                    RECT pass = ctx->hasClip ? tmp : rCol;
                    if (!ctx->userProc(VirtualHandleForCol(hMon, c), hdcMon, &pass, ctx->userData)) {
                        return FALSE;
                    }
                }
            }
            return TRUE;
        }
    }
    return ctx->userProc(hMon, hdcMon, lprcMon, ctx->userData);
}

static BOOL WINAPI Hook_EnumDisplayMonitors(HDC hdc, LPCRECT lprcClip, MONITORENUMPROC lpfnEnum, LPARAM dwData) {
    if (!lpfnEnum || !Real_EnumDisplayMonitors) return FALSE;
    if (!IsVirtualSplitActive()) return Real_EnumDisplayMonitors(hdc, lprcClip, lpfnEnum, dwData);
    EnumMonCtx ctx;
    ctx.userProc = lpfnEnum;
    ctx.userData = dwData;
    ctx.hasClip  = (lprcClip != NULL && hdc == NULL);
    if (lprcClip) ctx.clipRect = *lprcClip;
    return Real_EnumDisplayMonitors(hdc, lprcClip, InternalMonEnumProc, (LPARAM)&ctx);
}

static BOOL WINAPI Hook_GetMonitorInfoW(HMONITOR hMon, LPMONITORINFO lpmi) {
    if (!lpmi || !Real_GetMonitorInfoW) return FALSE;
    DWORD cb = lpmi->cbSize;
    if (cb != sizeof(MONITORINFO) && cb != sizeof(MONITORINFOEXW)) {
        return Real_GetMonitorInfoW(hMon, lpmi);
    }

    if (hMon == HMON_VIRTUAL_FULL) {
        HMONITOR realMon = ResolveRealSurroundMonitor();
        if (!realMon) return FALSE;
        MONITORINFOEXW full;
        ZeroMemory(&full, sizeof(full));
        full.cbSize = sizeof(full);
        if (!Real_GetMonitorInfoW(realMon, &full)) return FALSE;
        full.cbSize = cb;
        memcpy(lpmi, &full, cb);
        return TRUE;
    }

    int virtCol = 0;
    if (IsVirtualColHandle(hMon, virtCol)) {
        HMONITOR realMon = ResolveRealSurroundMonitor();
        if (!realMon) return FALSE;
        MONITORINFOEXW full, split;
        ZeroMemory(&full, sizeof(full));
        full.cbSize = sizeof(full);
        if (!Real_GetMonitorInfoW(realMon, &full)) return FALSE;
        int cols = IsVirtualSplitActive() ? GetSurroundColumns(full) : 1;
        if (cols > 1) {
            SplitSurroundInfo(full, cols, virtCol, split);
        } else {
            split = full;
        }
        split.cbSize = cb;
        memcpy(lpmi, &split, cb);
        return TRUE;
    }

    MONITORINFOEXW full, split;
    ZeroMemory(&full, sizeof(full));
    full.cbSize = sizeof(full);
    if (!Real_GetMonitorInfoW(hMon, &full)) return FALSE;

    if (IsVirtualSplitActive()) {
        int cols = GetSurroundColumns(full);
        if (cols > 1) {
            g_realSurroundMon = hMon;
            SplitSurroundInfo(full, cols, 0, split);
            split.cbSize = cb;
            memcpy(lpmi, &split, cb);
            return TRUE;
        }
    }

    full.cbSize = cb;
    memcpy(lpmi, &full, cb);
    return TRUE;
}

static BOOL WINAPI Hook_GetMonitorInfoA(HMONITOR hMon, LPMONITORINFO lpmi) {
    if (!lpmi || !Real_GetMonitorInfoA) return FALSE;
    DWORD cb = lpmi->cbSize;
    if (cb != sizeof(MONITORINFO) && cb != sizeof(MONITORINFOEXA)) {
        return Real_GetMonitorInfoA(hMon, lpmi);
    }

    MONITORINFOEXW wmi;
    ZeroMemory(&wmi, sizeof(wmi));
    wmi.cbSize = sizeof(wmi);
    if (!Hook_GetMonitorInfoW(hMon, (LPMONITORINFO)&wmi)) return FALSE;

    lpmi->rcMonitor = wmi.rcMonitor;
    lpmi->rcWork    = wmi.rcWork;
    lpmi->dwFlags   = wmi.dwFlags;
    if (cb == sizeof(MONITORINFOEXA)) {
        LPMONITORINFOEXA lpmia = (LPMONITORINFOEXA)lpmi;
        WideCharToMultiByte(CP_ACP, 0, wmi.szDevice, -1, lpmia->szDevice, CCHDEVICENAME, NULL, NULL);
    }
    return TRUE;
}

static HMONITOR WINAPI Hook_MonitorFromPoint(POINT pt, DWORD dwFlags) {
    if (!Real_MonitorFromPoint) return NULL;
    HMONITOR h = Real_MonitorFromPoint(pt, dwFlags);
    if (IsVirtualSplitActive() && h && Real_GetMonitorInfoW) {
        MONITORINFOEXW full;
        ZeroMemory(&full, sizeof(full));
        full.cbSize = sizeof(full);
        if (Real_GetMonitorInfoW(h, &full)) {
            int cols = GetSurroundColumns(full);
            if (cols > 1) {
                g_realSurroundMon = h;
                int col = XToColumn(pt.x, full, cols);
                return VirtualHandleForCol(h, col);
            }
        }
    }
    return h;
}

static HMONITOR WINAPI Hook_MonitorFromRect(LPCRECT lprc, DWORD dwFlags) {
    if (!Real_MonitorFromRect) return NULL;
    HMONITOR h = Real_MonitorFromRect(lprc, dwFlags);
    if (IsVirtualSplitActive() && h && lprc && Real_GetMonitorInfoW) {
        MONITORINFOEXW full;
        ZeroMemory(&full, sizeof(full));
        full.cbSize = sizeof(full);
        if (Real_GetMonitorInfoW(h, &full)) {
            int cols = GetSurroundColumns(full);
            if (cols > 1) {
                g_realSurroundMon = h;
                LONG monW = full.rcMonitor.right - full.rcMonitor.left;
                if ((lprc->right - lprc->left) >= (monW - 64)) {
                    return HMON_VIRTUAL_FULL;
                }
                int  bestCol = 0;
                LONG bestOv  = -1;
                for (int c = 0; c < cols; ++c) {
                    LONG colL = 0, colR = 0;
                    GetColBounds(full, cols, c, colL, colR);
                    LONG ov = MinL(lprc->right, colR) - MaxL(lprc->left, colL);
                    if (ov < 0) ov = 0;
                    if (ov > bestOv) {
                        bestOv  = ov;
                        bestCol = c;
                    }
                }
                if (bestOv == 0) {
                    LONG cx = lprc->left + (lprc->right - lprc->left) / 2;
                    bestCol = XToColumn((int)cx, full, cols);
                }
                return VirtualHandleForCol(h, bestCol);
            }
        }
    }
    return h;
}

static HMONITOR WINAPI Hook_MonitorFromWindow(HWND hwnd, DWORD dwFlags) {
    if (!Real_MonitorFromWindow) return NULL;
    HMONITOR h = Real_MonitorFromWindow(hwnd, dwFlags);
    if (IsVirtualSplitActive() && h && hwnd && Real_GetMonitorInfoW) {
        MONITORINFOEXW full;
        ZeroMemory(&full, sizeof(full));
        full.cbSize = sizeof(full);
        if (Real_GetMonitorInfoW(h, &full)) {
            int cols = GetSurroundColumns(full);
            if (cols > 1) {
                g_realSurroundMon = h;
                if (IsWindowSpannedMode(hwnd)) {
                    return HMON_VIRTUAL_FULL;
                }
                int col = GetColForHwnd(hwnd, full, cols);
                return VirtualHandleForCol(h, col);
            }
        }
    }
    return h;
}

static int WINAPI Hook_GetSystemMetrics(int nIndex) {
    if (!Real_GetSystemMetrics) return 0;
    int val = Real_GetSystemMetrics(nIndex);
    if (!IsVirtualSplitActive()) return val;

    if (nIndex == SM_CMONITORS) {
        HMONITOR realMon = ResolveRealSurroundMonitor();
        if (realMon && Real_GetMonitorInfoW) {
            MONITORINFOEXW full;
            ZeroMemory(&full, sizeof(full));
            full.cbSize = sizeof(full);
            if (Real_GetMonitorInfoW(realMon, &full)) {
                int cols = GetSurroundColumns(full);
                if (cols > 1) return val + (cols - 1);
            }
        }
    } else if (nIndex == SM_CXSCREEN || nIndex == SM_CXFULLSCREEN) {
        POINT ptZero = { 0, 0 };
        HMONITOR hPrim = Real_MonitorFromPoint ? Real_MonitorFromPoint(ptZero, MONITOR_DEFAULTTOPRIMARY) : NULL;
        if (hPrim && Real_GetMonitorInfoW) {
            MONITORINFOEXW full;
            ZeroMemory(&full, sizeof(full));
            full.cbSize = sizeof(full);
            if (Real_GetMonitorInfoW(hPrim, &full) && (full.dwFlags & MONITORINFOF_PRIMARY)) {
                int cols = GetSurroundColumns(full);
                if (cols > 1) {
                    LONG colL = 0, colR = 0;
                    GetColBounds(full, cols, 0, colL, colR);
                    return (int)(colR - colL);
                }
            }
        }
    }
    return val;
}

static HRESULT WINAPI Hook_GetDpiForMonitor(HMONITOR hMon, int dpiType, UINT* dpiX, UINT* dpiY) {
    if (!Real_GetDpiForMonitor) return E_FAIL;
    int virtCol = 0;
    if (hMon == HMON_VIRTUAL_FULL || IsVirtualColHandle(hMon, virtCol)) {
        HMONITOR realMon = ResolveRealSurroundMonitor();
        if (realMon) hMon = realMon;
    }
    return Real_GetDpiForMonitor(hMon, dpiType, dpiX, dpiY);
}

static HRESULT WINAPI Hook_GetScaleFactorForMonitor(HMONITOR hMon, int* pScale) {
    if (!Real_GetScaleFactorForMonitor) return E_FAIL;
    int virtCol = 0;
    if (hMon == HMON_VIRTUAL_FULL || IsVirtualColHandle(hMon, virtCol)) {
        HMONITOR realMon = ResolveRealSurroundMonitor();
        if (realMon) hMon = realMon;
    }
    return Real_GetScaleFactorForMonitor(hMon, pScale);
}

static void PatchOrRestoreModuleIAT(HMODULE hMod, bool restore);
static void UnpatchAllModules();

static bool PathContainsCaseInsensitive(const wchar_t* hay, const wchar_t* needle) {
    if (!hay || !needle || !needle[0]) return false;
    size_t nLen = wcslen(needle);
    for (const wchar_t* p = hay; *p; ++p) {
        if (_wcsnicmp(p, needle, nLen) == 0) return true;
    }
    return false;
}

// WinUI 3 / Windows App SDK (Microsoft.UI.Windowing.Core.dll DisplayArea / DisplayAreaWatcher) validates HMONITORs
// directly against kernel/DisplayId tables and raises a fail-fast stowed exception (0xC000027B -> "Unknown Hard Error")
// if handed synthetic virtual HMONITOR handles. Pure Win32 SubclassProc handles Maximize, Snap, Minimize/Restore,
// and F11 Fullscreen in WinUI 3 apps using real kernel HMONITORs with zero IAT virtual-monitor hooks.
static bool IsWinUiDesktopFrameworkModule(const wchar_t* baseName) {
    if (!baseName) return false;
    if (_wcsnicmp(baseName, L"Microsoft.UI.Windowing", 22) == 0) return true;
    if (_wcsnicmp(baseName, L"Microsoft.ui.xaml", 17) == 0) return true;
    if (_wcsnicmp(baseName, L"Microsoft.WindowsAppRuntime", 27) == 0) return true;
    if (_wcsnicmp(baseName, L"Microsoft.Internal.FrameworkUdk", 31) == 0) return true;
    return false;
}

static bool DetectWinUiFrameworkInProcess() {
    if (g_noIatVirtualMonitors != 0) return true;
    static const wchar_t* const kWinUiMods[] = {
        L"Microsoft.UI.Windowing.Core.dll",
        L"Microsoft.UI.Windowing.dll",
        L"Microsoft.ui.xaml.dll",
        L"Microsoft.WindowsAppRuntime.dll",
        L"Microsoft.WindowsAppRuntime.Bootstrap.dll"
    };
    for (size_t i = 0; i < sizeof(kWinUiMods) / sizeof(kWinUiMods[0]); ++i) {
        if (GetModuleHandleW(kWinUiMods[i]) != NULL) {
            InterlockedExchange(&g_noIatVirtualMonitors, 1);
            return true;
        }
    }
    return false;
}

static FARPROC WINAPI Hook_GetProcAddress(HMODULE hModule, LPCSTR lpProcName) {
    FARPROC orig = Real_GetProcAddress ? Real_GetProcAddress(hModule, lpProcName) : NULL;
    if (g_shuttingDown || g_noIatVirtualMonitors != 0 || !orig || !lpProcName || HIWORD(lpProcName) == 0) return orig;

    if (orig == (FARPROC)Real_EnumDisplayMonitors)      return (FARPROC)Hook_EnumDisplayMonitors;
    if (orig == (FARPROC)Real_GetMonitorInfoW)          return (FARPROC)Hook_GetMonitorInfoW;
    if (orig == (FARPROC)Real_GetMonitorInfoA)          return (FARPROC)Hook_GetMonitorInfoA;
    if (orig == (FARPROC)Real_MonitorFromWindow)        return (FARPROC)Hook_MonitorFromWindow;
    if (orig == (FARPROC)Real_MonitorFromRect)          return (FARPROC)Hook_MonitorFromRect;
    if (orig == (FARPROC)Real_MonitorFromPoint)         return (FARPROC)Hook_MonitorFromPoint;
    if (orig == (FARPROC)Real_GetSystemMetrics)         return (FARPROC)Hook_GetSystemMetrics;
    if (orig == (FARPROC)Real_GetDpiForMonitor)         return (FARPROC)Hook_GetDpiForMonitor;
    if (orig == (FARPROC)Real_GetScaleFactorForMonitor) return (FARPROC)Hook_GetScaleFactorForMonitor;
    return orig;
}

static bool IsSystemCoreModule(const wchar_t* baseName) {
    if (!baseName) return true;
    if (_wcsnicmp(baseName, L"Microsoft.UI.", 13) == 0 ||
        _wcsnicmp(baseName, L"Windows.UI.", 11) == 0 ||
        _wcsnicmp(baseName, L"Microsoft.WindowsAppRuntime", 27) == 0 ||
        _wcsnicmp(baseName, L"Microsoft.Internal.", 19) == 0 ||
        _wcsnicmp(baseName, L"api-ms-", 7) == 0 ||
        _wcsnicmp(baseName, L"ext-ms-", 7) == 0) {
        return true;
    }
    static const wchar_t* const kSkip[] = {
        L"ntdll.dll", L"kernel32.dll", L"kernelbase.dll", L"win32u.dll",
        L"user32.dll", L"gdi32.dll", L"gdi32full.dll", L"shcore.dll",
        L"dwmapi.dll", L"comctl32.dll", L"msvcrt.dll", L"ucrtbase.dll",
        L"rpcrt4.dll", L"combase.dll", L"sechost.dll", L"advapi32.dll",
        L"uxtheme.dll", L"dcomp.dll", L"dxgi.dll", L"d3d11.dll",
        L"d3d12.dll", L"d2d1.dll", L"CoreMessaging.dll", L"CoreMessagingXP.dll",
        L"CoreUIComponents.dll", L"twinapi.appcore.dll", L"twinapi.dll"
    };
    for (size_t i = 0; i < sizeof(kSkip) / sizeof(kSkip[0]); ++i) {
        if (_wcsicmp(baseName, kSkip[i]) == 0) return true;
    }
    return false;
}

static void HandleDynamicLoadedModule(HMODULE h) {
    if (g_shuttingDown || !h || h == g_hSelf || g_noIatVirtualMonitors != 0) return;
    wchar_t modPath[MAX_PATH];
    if (GetModuleFileNameW(h, modPath, MAX_PATH) > 0) {
        const wchar_t* base = wcsrchr(modPath, L'\\');
        base = base ? (base + 1) : modPath;
        if (IsWinUiDesktopFrameworkModule(base)) {
            if (InterlockedExchange(&g_noIatVirtualMonitors, 1) == 0) {
                UnpatchAllModules();
            }
            return;
        }
    }
    PatchOrRestoreModuleIAT(h, false);
}

static HMODULE WINAPI Hook_LoadLibraryW(LPCWSTR lpLibFileName) {
    HMODULE h = Real_LoadLibraryW(lpLibFileName);
    HandleDynamicLoadedModule(h);
    return h;
}
static HMODULE WINAPI Hook_LoadLibraryA(LPCSTR lpLibFileName) {
    HMODULE h = Real_LoadLibraryA(lpLibFileName);
    HandleDynamicLoadedModule(h);
    return h;
}
static HMODULE WINAPI Hook_LoadLibraryExW(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags) {
    HMODULE h = Real_LoadLibraryExW(lpLibFileName, hFile, dwFlags);
    if (!(dwFlags & (LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE))) {
        HandleDynamicLoadedModule(h);
    }
    return h;
}
static HMODULE WINAPI Hook_LoadLibraryExA(LPCSTR lpLibFileName, HANDLE hFile, DWORD dwFlags) {
    HMODULE h = Real_LoadLibraryExA(lpLibFileName, hFile, dwFlags);
    if (!(dwFlags & (LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE))) {
        HandleDynamicLoadedModule(h);
    }
    return h;
}

struct HookPair { FARPROC target; FARPROC detour; };

static void PatchOrRestoreModuleIAT(HMODULE hMod, bool restore) {
    if (!hMod || hMod == g_hSelf || g_isExplorer) return;
    if (!restore && g_noIatVirtualMonitors != 0) return;

    if (!restore) {
        wchar_t modPath[MAX_PATH];
        if (GetModuleFileNameW(hMod, modPath, MAX_PATH) == 0) return;
        const wchar_t* base = wcsrchr(modPath, L'\\');
        base = base ? (base + 1) : modPath;
        if (IsWinUiDesktopFrameworkModule(base)) {
            InterlockedExchange(&g_noIatVirtualMonitors, 1);
            return;
        }
        if (IsSystemCoreModule(base)) return;
    } else {
        HMODULE tmp = NULL;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)hMod, &tmp) || tmp != hMod) {
            return;
        }
    }

    BYTE* baseAddr = (BYTE*)hMod;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)baseAddr;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(baseAddr + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;

    IMAGE_DATA_DIRECTORY impDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (impDir.VirtualAddress == 0 || impDir.Size == 0) return;

    HookPair pairs[] = {
        { (FARPROC)Real_EnumDisplayMonitors,      (FARPROC)Hook_EnumDisplayMonitors      },
        { (FARPROC)Real_GetMonitorInfoW,          (FARPROC)Hook_GetMonitorInfoW          },
        { (FARPROC)Real_GetMonitorInfoA,          (FARPROC)Hook_GetMonitorInfoA          },
        { (FARPROC)Real_MonitorFromWindow,        (FARPROC)Hook_MonitorFromWindow        },
        { (FARPROC)Real_MonitorFromRect,          (FARPROC)Hook_MonitorFromRect          },
        { (FARPROC)Real_MonitorFromPoint,         (FARPROC)Hook_MonitorFromPoint         },
        { (FARPROC)Real_GetSystemMetrics,         (FARPROC)Hook_GetSystemMetrics         },
        { (FARPROC)Real_GetDpiForMonitor,         (FARPROC)Hook_GetDpiForMonitor         },
        { (FARPROC)Real_GetScaleFactorForMonitor, (FARPROC)Hook_GetScaleFactorForMonitor },
        { (FARPROC)Real_GetProcAddress,           (FARPROC)Hook_GetProcAddress           },
        { (FARPROC)Real_LoadLibraryW,             (FARPROC)Hook_LoadLibraryW             },
        { (FARPROC)Real_LoadLibraryA,             (FARPROC)Hook_LoadLibraryA             },
        { (FARPROC)Real_LoadLibraryExW,           (FARPROC)Hook_LoadLibraryExW           },
        { (FARPROC)Real_LoadLibraryExA,           (FARPROC)Hook_LoadLibraryExA           }
    };

    bool anyPatched = false;
    IMAGE_IMPORT_DESCRIPTOR* desc = (IMAGE_IMPORT_DESCRIPTOR*)(baseAddr + impDir.VirtualAddress);
    for (; desc->Name != 0; ++desc) {
        if (!desc->FirstThunk) continue;
        IMAGE_THUNK_DATA* thunk = (IMAGE_THUNK_DATA*)(baseAddr + desc->FirstThunk);
        for (; thunk->u1.Function != 0; ++thunk) {
            FARPROC cur = (FARPROC)thunk->u1.Function;
            for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); ++i) {
                FARPROC match = restore ? pairs[i].detour : pairs[i].target;
                FARPROC repl  = restore ? pairs[i].target : pairs[i].detour;
                if (match && repl && cur == match) {
                    DWORD oldProt = 0;
                    if (VirtualProtect(&thunk->u1.Function, sizeof(ULONG_PTR), PAGE_READWRITE, &oldProt)) {
                        thunk->u1.Function = (ULONG_PTR)repl;
                        VirtualProtect(&thunk->u1.Function, sizeof(ULONG_PTR), oldProt, &oldProt);
                        anyPatched = true;
                    }
                    break;
                }
            }
        }
    }

    if (!restore && anyPatched && g_lockReady) {
        EnterCriticalSection(&g_lock);
        bool exists = false;
        for (int i = 0; i < g_patchedModCount; ++i) {
            if (g_patchedMods[i] == hMod) { exists = true; break; }
        }
        if (!exists && g_patchedModCount < 256) {
            g_patchedMods[g_patchedModCount++] = hMod;
        }
        LeaveCriticalSection(&g_lock);
    }
}

static bool IsTaskbarOrChildHwnd(HWND hwnd) {
    if (!hwnd) return false;
    HWND root = GetAncestor(hwnd, GA_ROOT);
    if (!root) root = hwnd;
    wchar_t cls[32];
    cls[0] = L'\0';
    if (GetClassNameW(root, cls, 32) <= 0) return false;
    return (_wcsicmp(cls, L"Shell_TrayWnd") == 0 || _wcsicmp(cls, L"Shell_SecondaryTrayWnd") == 0);
}

static bool IsCursorOnTaskbarOrWakeEdge() {
    POINT pt;
    if (!GetCursorPos(&pt)) return false;
    HMONITOR hMon = Real_MonitorFromPoint ? Real_MonitorFromPoint(pt, MONITOR_DEFAULTTONULL) : MonitorFromPoint(pt, MONITOR_DEFAULTTONULL);
    if (hMon) {
        MONITORINFO mi;
        ZeroMemory(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        BOOL ok = Real_GetMonitorInfoW ? Real_GetMonitorInfoW(hMon, &mi) : GetMonitorInfoW(hMon, &mi);
        if (ok) {
            if (pt.y >= mi.rcMonitor.bottom - 8 || pt.y <= mi.rcMonitor.top + 8 ||
                pt.x <= mi.rcMonitor.left + 8   || pt.x >= mi.rcMonitor.right - 8) {
                return true;
            }
        }
    }
    HWND hTray = FindWindowW(L"Shell_TrayWnd", NULL);
    RECT tr;
    if (hTray && GetWindowRect(hTray, &tr) && PtInRect(&tr, pt)) return true;
    HWND hSec = NULL;
    while ((hSec = FindWindowExW(NULL, hSec, L"Shell_SecondaryTrayWnd", NULL)) != NULL) {
        if (GetWindowRect(hSec, &tr) && PtInRect(&tr, pt)) return true;
    }
    return false;
}

static UINT_PTR WINAPI Hook_ExplorerSetTimer(HWND hWnd, UINT_PTR nIDEvent, UINT uElapse, TIMERPROC lpTimerFunc) {
    if (!g_shuttingDown && g_cfg.enabled && g_cfg.fastTaskbar && hWnd != NULL && IsTaskbarOrChildHwnd(hWnd)) {
        if (nIDEvent == 3 && uElapse > 1) {
            // kTrayUITimerUnhide (stock 50 ms) -> 1 ms instant trigger
            uElapse = 1;
        } else if (nIDEvent == 2 && uElapse > 25) {
            // kTrayUITimerHide (stock 500 ms) -> 25 ms crisp hide on pointer leave
            uElapse = 25;
        } else if (nIDEvent == 0x1E && uElapse > 10) {
            // ExtendedUI hover preview timer (stock 400 ms) -> 10 ms
            uElapse = 10;
        }
    }
    return Real_SetTimer ? Real_SetTimer(hWnd, nIDEvent, uElapse, lpTimerFunc) : 0;
}

// --- TrayUI::SlideWindow (taskbar.dll) High-Refresh VSync Slide Speed Engine ---
// On Windows 10 & 11, taskbar.dll!TrayUI::SlideWindow queries SystemParametersInfoW(SPI_GETMENUANIMATION = 0x1002)
// and then runs a synchronous GetTickCount() + Sleep(20) SetWindowPos loop (200 ms show / 400 ms hide).
// Returning FALSE for 0x1002 skips the loop (0 ms instant snap); returning TRUE and scaling taskbar.dll's
// GetTickCount + replacing Sleep(20) with DwmFlush() delivers smooth monitor-refresh VSync slides at exact TaskbarAnimMs.
static volatile LONG g_tbSlideTid       = 0;
static volatile LONG g_tbSlidePhase     = 0; // 0 = idle, 1 = armed at SPI_GETMENUANIMATION, 2 = t0 latched, 3 = in Sleep(20) loop
static LONGLONG      g_tbSlideArmedQpc  = 0;
static LONGLONG      g_tbSlideStartQpc  = 0;
static DWORD         g_tbSlideBaseTick  = 0;
static ULONGLONG     g_tbSlideBaseTick64= 0;
static double        g_tbSlideStockMs   = 200.0;
static double        g_tbSlideTargetMs  = 95.0;
static bool          g_tbSlideIsShow    = true;

static DWORD RealGetTickCountRaw() {
    if (Real_GetTickCountKB)  return Real_GetTickCountKB();
    if (Real_GetTickCountK32) return Real_GetTickCountK32();
    return GetTickCount();
}

static ULONGLONG RealGetTickCount64Raw() {
    if (Real_GetTickCount64KB)  return Real_GetTickCount64KB();
    if (Real_GetTickCount64K32) return Real_GetTickCount64K32();
    return GetTickCount64();
}

static void RealSleepRaw(DWORD ms) {
    if (Real_SleepKB)  { Real_SleepKB(ms);  return; }
    if (Real_SleepK32) { Real_SleepK32(ms); return; }
    Sleep(ms);
}

static LONGLONG QueryQpcNow() {
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    return li.QuadPart;
}

static double QpcDeltaMs(LONGLONG startQpc, LONGLONG endQpc) {
    if (g_qpcFreq <= 0) {
        LARGE_INTEGER f;
        if (QueryPerformanceFrequency(&f) && f.QuadPart > 0) g_qpcFreq = f.QuadPart;
        else return 0.0;
    }
    return ((double)(endQpc - startQpc) * 1000.0) / (double)g_qpcFreq;
}

static void HighResWaitMs(double ms) {
    if (ms <= 0.2) return;
    if (g_hSlideTimer) {
        LARGE_INTEGER due;
        due.QuadPart = -(LONGLONG)(ms * 10000.0);
        if (SetWaitableTimer(g_hSlideTimer, &due, 0, NULL, NULL, FALSE)) {
            WaitForSingleObject(g_hSlideTimer, 25);
            return;
        }
    }
    RealSleepRaw((DWORD)(ms >= 1.0 ? ms : 1));
}

static bool IsSingleTaskbarCollapsedNow(HWND hTb) {
    if (!hTb || !IsWindow(hTb)) return false;
    RECT tr;
    if (!GetWindowRect(hTb, &tr)) return false;
    int tbW = tr.right - tr.left;
    int tbH = tr.bottom - tr.top;
    if (tbW <= 0 || tbH <= 0) return true;

    HMONITOR hMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hTb, MONITOR_DEFAULTTONEAREST) : MonitorFromWindow(hTb, MONITOR_DEFAULTTONEAREST);
    if (hMon) {
        MONITORINFO mi;
        ZeroMemory(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        BOOL ok = Real_GetMonitorInfoW ? Real_GetMonitorInfoW(hMon, &mi) : GetMonitorInfoW(hMon, &mi);
        if (ok) {
            RECT ov;
            if (!IntersectRect(&ov, &tr, &mi.rcMonitor)) return true;
            int visW = ov.right - ov.left;
            int visH = ov.bottom - ov.top;
            if (visH < tbH / 2 || visW < tbW / 2) return true;
        }
    }
    RECT rgnBox;
    ZeroMemory(&rgnBox, sizeof(rgnBox));
    int rgnType = GetWindowRgnBox(hTb, &rgnBox);
    if (rgnType == SIMPLEREGION || rgnType == COMPLEXREGION) {
        int rgnW = rgnBox.right - rgnBox.left;
        int rgnH = rgnBox.bottom - rgnBox.top;
        if ((tbW >= tbH && rgnH < tbH / 2) || (tbH > tbW && rgnW < tbW / 2)) return true;
    }
    return false;
}

static bool DetectTraySlideIsShowing() {
    POINT pt;
    if (GetCursorPos(&pt)) {
        HMONITOR hCursorMon = Real_MonitorFromPoint ? Real_MonitorFromPoint(pt, MONITOR_DEFAULTTONULL) : MonitorFromPoint(pt, MONITOR_DEFAULTTONULL);
        if (hCursorMon) {
            HWND hPrim = FindWindowW(L"Shell_TrayWnd", NULL);
            HMONITOR hPrimMon = hPrim ? (Real_MonitorFromWindow ? Real_MonitorFromWindow(hPrim, MONITOR_DEFAULTTONEAREST) : MonitorFromWindow(hPrim, MONITOR_DEFAULTTONEAREST)) : NULL;
            if (hPrim && hPrimMon == hCursorMon) {
                return IsSingleTaskbarCollapsedNow(hPrim);
            }
            HWND hSec = NULL;
            while ((hSec = FindWindowExW(NULL, hSec, L"Shell_SecondaryTrayWnd", NULL)) != NULL) {
                HMONITOR hSecMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hSec, MONITOR_DEFAULTTONEAREST) : MonitorFromWindow(hSec, MONITOR_DEFAULTTONEAREST);
                if (hSecMon == hCursorMon) {
                    return IsSingleTaskbarCollapsedNow(hSec);
                }
            }
        }
    }
    HWND hTray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (hTray && !IsSingleTaskbarCollapsedNow(hTray)) return false;
    HWND hSec = NULL;
    while ((hSec = FindWindowExW(NULL, hSec, L"Shell_SecondaryTrayWnd", NULL)) != NULL) {
        if (!IsSingleTaskbarCollapsedNow(hSec)) return false;
    }
    return true;
}

static double ApplySlideEase(double t, bool isShow) {
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    if (isShow) {
        // Smooth cubic ease-out: fast launch off screen edge, gentle settle
        double inv = 1.0 - t;
        return 1.0 - (inv * inv * inv);
    } else {
        // Smooth cubic ease-in-out for hide
        return (t < 0.5) ? (4.0 * t * t * t) : (1.0 - ((-2.0 * t + 2.0) * (-2.0 * t + 2.0) * (-2.0 * t + 2.0)) * 0.5);
    }
}

static bool ComputeScaledTraySlideTickOffset(DWORD& outOffset) {
    if (g_shuttingDown || !g_cfg.enabled || !g_cfg.fastTaskbar || g_cfg.taskbarAnimMs <= 1) {
        return false;
    }
    LONG tid = (LONG)GetCurrentThreadId();
    if (g_tbSlideTid != tid) return false;

    LONG phase = g_tbSlidePhase;
    LONGLONG nowQpc = QueryQpcNow();

    if (phase == 1) {
        if (QpcDeltaMs(g_tbSlideArmedQpc, nowQpc) > 60.0) {
            g_tbSlidePhase = 0;
            InterlockedExchange(&g_tbSlideTid, 0);
            return false;
        }
        g_tbSlideStartQpc   = nowQpc;
        g_tbSlideBaseTick   = RealGetTickCountRaw();
        g_tbSlideBaseTick64 = RealGetTickCount64Raw();
        g_tbSlidePhase      = 2;
        outOffset           = 0;
        return true;
    }

    if (phase == 2) {
        // Before the first Sleep(20), return 0 offset (exact real tick); disarm if Sleep(20) doesn't arrive promptly
        if (QpcDeltaMs(g_tbSlideStartQpc, nowQpc) > 40.0) {
            g_tbSlidePhase = 0;
            InterlockedExchange(&g_tbSlideTid, 0);
            return false;
        }
        outOffset = 0;
        return true;
    }

    if (phase == 3) {
        double realMs   = QpcDeltaMs(g_tbSlideStartQpc, nowQpc);
        double targetMs = g_tbSlideTargetMs;
        if (targetMs < 2.0) targetMs = 2.0;

        if (realMs >= targetMs || realMs > 1200.0) {
            g_tbSlidePhase = 0;
            InterlockedExchange(&g_tbSlideTid, 0);
            outOffset = 1000; // Exceeds both 200ms show & 400ms hide -> exits loop cleanly to final SetWindowPos
            return true;
        }

        double progress = ApplySlideEase(realMs / targetMs, g_tbSlideIsShow);
        DWORD scaled = (DWORD)(progress * g_tbSlideStockMs + 0.5);
        DWORD maxBeforeEnd = (DWORD)(g_tbSlideStockMs) - 1;
        if (scaled > maxBeforeEnd) scaled = maxBeforeEnd;
        outOffset = scaled;
        return true;
    }

    return false;
}

static DWORD WINAPI Hook_TaskbarGetTickCount(VOID) {
    DWORD offset = 0;
    if (ComputeScaledTraySlideTickOffset(offset)) {
        return g_tbSlideBaseTick + offset;
    }
    return RealGetTickCountRaw();
}

static ULONGLONG WINAPI Hook_TaskbarGetTickCount64(VOID) {
    DWORD offset = 0;
    if (ComputeScaledTraySlideTickOffset(offset)) {
        return g_tbSlideBaseTick64 + (ULONGLONG)offset;
    }
    return RealGetTickCount64Raw();
}

static VOID WINAPI Hook_TaskbarSleep(DWORD dwMilliseconds) {
    if (!g_shuttingDown && g_cfg.enabled && g_cfg.fastTaskbar && g_cfg.taskbarAnimMs > 1 &&
        g_tbSlideTid == (LONG)GetCurrentThreadId() &&
        (g_tbSlidePhase >= 1 && g_tbSlidePhase <= 3) &&
        dwMilliseconds >= 5 && dwMilliseconds <= 50) {
        if (g_tbSlidePhase == 1) {
            g_tbSlideStartQpc   = QueryQpcNow();
            g_tbSlideBaseTick   = RealGetTickCountRaw();
            g_tbSlideBaseTick64 = RealGetTickCount64Raw();
        }
        g_tbSlidePhase = 3;
        LONGLONG tBefore = QueryQpcNow();
        HRESULT hr = DwmFlush();
        LONGLONG tAfter  = QueryQpcNow();
        double waitedMs  = QpcDeltaMs(tBefore, tAfter);
        if (FAILED(hr) || waitedMs < 1.5) {
            HighResWaitMs(4.0);
        }
        return;
    }
    RealSleepRaw(dwMilliseconds);
}

static BOOL WINAPI Hook_TaskbarSystemParametersInfoW(UINT uiAction, UINT uiParam, PVOID pvParam, UINT fWinIni) {
    if (!g_shuttingDown && g_cfg.enabled && g_cfg.fastTaskbar && pvParam != NULL) {
        if (uiAction == 0x1002 /* SPI_GETMENUANIMATION */) {
            if (g_cfg.taskbarAnimMs <= 1) {
                g_tbSlidePhase = 0;
                InterlockedExchange(&g_tbSlideTid, 0);
                *(BOOL*)pvParam = FALSE;
                return TRUE;
            } else {
                bool isShow = DetectTraySlideIsShowing();
                g_tbSlideIsShow    = isShow;
                g_tbSlideStockMs   = isShow ? 200.0 : 400.0;
                g_tbSlideTargetMs  = (double)(g_cfg.taskbarAnimMs > 500 ? 500 : g_cfg.taskbarAnimMs);
                g_tbSlideArmedQpc  = QueryQpcNow();
                g_tbSlideStartQpc  = 0;
                g_tbSlidePhase     = 1;
                InterlockedExchange(&g_tbSlideTid, (LONG)GetCurrentThreadId());
                *(BOOL*)pvParam = TRUE;
                return TRUE;
            }
        }
        if (uiAction == 0x1042 /* SPI_GETCLIENTAREAANIMATION */) {
            *(BOOL*)pvParam = (g_cfg.taskbarAnimMs <= 1) ? FALSE : TRUE;
            return TRUE;
        }
    }
    return Real_SystemParametersInfoW ? Real_SystemParametersInfoW(uiAction, uiParam, pvParam, fWinIni) : FALSE;
}

static BOOL WINAPI Hook_ExplorerTrackMouseEvent(LPTRACKMOUSEEVENT lpEventTrack) {
    if (!g_shuttingDown && g_cfg.enabled && g_cfg.fastTaskbar &&
        lpEventTrack != NULL && lpEventTrack->cbSize == sizeof(TRACKMOUSEEVENT) &&
        (lpEventTrack->dwFlags & TME_HOVER) != 0 &&
        (lpEventTrack->dwHoverTime == HOVER_DEFAULT || lpEventTrack->dwHoverTime > 15) &&
        IsTaskbarOrChildHwnd(lpEventTrack->hwndTrack)) {
        TRACKMOUSEEVENT fastTme = *lpEventTrack;
        fastTme.dwHoverTime = 10;
        return Real_TrackMouseEvent ? Real_TrackMouseEvent(&fastTme) : FALSE;
    }
    return Real_TrackMouseEvent ? Real_TrackMouseEvent(lpEventTrack) : FALSE;
}

static bool ClampTaskbarHoverDueTime(const FILETIME* pftIn, DWORD msPeriod, FILETIME& ftOut) {
    if (g_shuttingDown || !g_cfg.enabled || !g_cfg.fastTaskbar || !pftIn || msPeriod != 0) return false;
    ULARGE_INTEGER uli;
    uli.LowPart  = pftIn->dwLowDateTime;
    uli.HighPart = pftIn->dwHighDateTime;
    LONGLONG due = (LONGLONG)uli.QuadPart;
    // Negative FILETIME is relative delay in 100-ns ticks. Clamp 20ms..600ms one-shot hover/posture timers to 1ms while cursor is at wake edge or taskbar.
    if (due <= -200000LL && due >= -6000000LL && IsCursorOnTaskbarOrWakeEdge()) {
        ULARGE_INTEGER outUli;
        outUli.QuadPart = (ULONGLONG)(-10000LL); // 1.0 ms
        ftOut.dwLowDateTime  = outUli.LowPart;
        ftOut.dwHighDateTime = outUli.HighPart;
        return true;
    }
    return false;
}

static VOID WINAPI Hook_ExplorerSetThreadpoolTimer(PVOID pti, PFILETIME pftDueTime, DWORD msPeriod, DWORD msWindowLength) {
    PFN_SetThreadpoolTimer fn = Real_SetThreadpoolTimerKB ? Real_SetThreadpoolTimerKB :
                                (Real_SetThreadpoolTimer ? Real_SetThreadpoolTimer : Real_SetThreadpoolTimerNt);
    if (!fn) return;
    FILETIME fastFt;
    if (ClampTaskbarHoverDueTime(pftDueTime, msPeriod, fastFt)) {
        fn(pti, &fastFt, msPeriod, msWindowLength);
        return;
    }
    fn(pti, pftDueTime, msPeriod, msWindowLength);
}

static BOOL WINAPI Hook_ExplorerSetThreadpoolTimerEx(PVOID pti, PFILETIME pftDueTime, DWORD msPeriod, DWORD msWindowLength) {
    PFN_SetThreadpoolTimerEx fn = Real_SetThreadpoolTimerExKB ? Real_SetThreadpoolTimerExKB :
                                  (Real_SetThreadpoolTimerEx ? Real_SetThreadpoolTimerEx : Real_SetThreadpoolTimerExNt);
    if (!fn) return FALSE;
    FILETIME fastFt;
    if (ClampTaskbarHoverDueTime(pftDueTime, msPeriod, fastFt)) {
        return fn(pti, &fastFt, msPeriod, msWindowLength);
    }
    return fn(pti, pftDueTime, msPeriod, msWindowLength);
}

#ifdef _WIN64
// --- Windows 11 22H2-26H2 Taskbar.View.dll Composition IKeyFrameAnimation Acceleration ---
//   Slot 0: TaskbarExpandAnimation        (GUID E23DD66B-D21C-447E-853A-369EA21D02E7, stock 366.67 ms)
//   Slot 1: TaskbarCollapseAnimation #1   (GUID B7A6330E-560A-4362-98F7-DE676F8C071D, stock 141.67 ms)
//   Slot 2: TaskbarCollapseAnimation #2   (GUID 4598F99E-7CC9-42FC-A063-58B0127B0EB1, Win11 26H2 ShyTaskbar collapse)
typedef void** (WINAPI *PFN_SharedAnimGetter)(void* pThis, void** retPair);

enum TbAnimSlot {
    TB_ANIM_EXPAND         = 0,
    TB_ANIM_COLLAPSE1      = 1,
    TB_ANIM_COLLAPSE2_26H2 = 2,
    TB_ANIM_SLOT_COUNT     = 3
};

struct CallSitePatch {
    BYTE* callInstr;
    LONG  origDisp;
    LONG  hookDisp;
};

static PFN_SharedAnimGetter                               g_origAnimGetter[TB_ANIM_SLOT_COUNT]     = { NULL, NULL, NULL };
static BYTE*                                              g_tbRelayPage                            = NULL;
static CallSitePatch                                      g_animCallPatches[TB_ANIM_SLOT_COUNT][8];
static int                                                g_animCallPatchCount[TB_ANIM_SLOT_COUNT] = { 0, 0, 0 };
static bool                                               g_tbAnimCallsPatched                     = false;

static ABI::Windows::UI::Composition::IKeyFrameAnimation* g_cachedKeyFrame[TB_ANIM_SLOT_COUNT]     = { NULL, NULL, NULL };
static DWORD                                              g_cachedKeyFrameTid[TB_ANIM_SLOT_COUNT]  = { 0, 0, 0 };
static LONGLONG                                           g_origAnimDuration[TB_ANIM_SLOT_COUNT]   = { 0, 0, 0 };

static LONGLONG GetConfiguredTaskbarAnimTicks() {
    // Minimum allowed Duration for Windows.UI.Composition.KeyFrameAnimation is 1.0 ms (10,000 * 100ns ticks).
    int ms = g_cfg.taskbarAnimMs;
    if (ms <= 1) return 10000LL;
    if (ms > 500) ms = 500;
    return (LONGLONG)ms * 10000LL;
}

static LONGLONG GetFallbackStockAnimTicks(int slot) {
    return (slot == TB_ANIM_EXPAND) ? 3666666LL : 1416666LL;
}

static void ApplyKeyFrameAnimSpeed(void* rawAbiObj, int slot, bool wantFast) {
    if (!rawAbiObj || slot < 0 || slot >= TB_ANIM_SLOT_COUNT) return;
    IUnknown* unk = (IUnknown*)rawAbiObj;

    ABI::Windows::UI::Composition::IKeyFrameAnimation* kf = NULL;
    if (FAILED(unk->QueryInterface(__uuidof(ABI::Windows::UI::Composition::IKeyFrameAnimation), (void**)&kf)) || !kf) {
        return;
    }

    LONGLONG fastTicks = GetConfiguredTaskbarAnimTicks();

    ABI::Windows::Foundation::TimeSpan curDur = { 0 };
    if (SUCCEEDED(kf->get_Duration(&curDur))) {
        if (g_origAnimDuration[slot] == 0 && curDur.Duration != fastTicks && curDur.Duration >= 1000000LL) {
            g_origAnimDuration[slot] = curDur.Duration;
        }
        LONGLONG targetDur = wantFast
            ? fastTicks
            : (g_origAnimDuration[slot] > 0 ? g_origAnimDuration[slot] : GetFallbackStockAnimTicks(slot));
        if (curDur.Duration != targetDur) {
            ABI::Windows::Foundation::TimeSpan newDur;
            newDur.Duration = targetDur;
            kf->put_Duration(newDur);
        }
    }

    if (g_cachedKeyFrame[slot] != kf) {
        if (g_cachedKeyFrame[slot]) {
            g_cachedKeyFrame[slot]->Release();
        }
        kf->AddRef();
        g_cachedKeyFrame[slot]    = kf;
        g_cachedKeyFrameTid[slot] = GetCurrentThreadId();
    }

    kf->Release();
}

static void SyncCachedTaskbarKeyFrameDurations(bool wantFast, bool releaseRefs, bool onlyCurrentThread) {
    LONGLONG fastTicks = GetConfiguredTaskbarAnimTicks();
    DWORD curTid = GetCurrentThreadId();
    for (int s = 0; s < TB_ANIM_SLOT_COUNT; ++s) {
        ABI::Windows::UI::Composition::IKeyFrameAnimation* kf = g_cachedKeyFrame[s];
        if (!kf) continue;
        if (onlyCurrentThread && g_cachedKeyFrameTid[s] != 0 && g_cachedKeyFrameTid[s] != curTid) {
            continue;
        }

        if (g_cachedKeyFrameTid[s] == 0 || g_cachedKeyFrameTid[s] == curTid || releaseRefs) {
            LONGLONG targetDur = wantFast
                ? fastTicks
                : (g_origAnimDuration[s] > 0 ? g_origAnimDuration[s] : GetFallbackStockAnimTicks(s));
            ABI::Windows::Foundation::TimeSpan durSpan;
            durSpan.Duration = targetDur;
            kf->put_Duration(durSpan);
        }

        if (releaseRefs) {
            kf->Release();
            g_cachedKeyFrame[s]    = NULL;
            g_cachedKeyFrameTid[s] = 0;
        }
    }
}

static void** WINAPI Hook_TaskbarAnimSlot0(void* pThis, void** retPair) {
    if (!g_origAnimGetter[0]) return retPair;
    void** ret = g_origAnimGetter[0](pThis, retPair);
    if (ret && ret[0]) {
        bool wantFast = (!g_shuttingDown && g_cfg.enabled && g_cfg.fastTaskbar);
        ApplyKeyFrameAnimSpeed(ret[0], 0, wantFast);
    }
    return ret;
}

static void** WINAPI Hook_TaskbarAnimSlot1(void* pThis, void** retPair) {
    if (!g_origAnimGetter[1]) return retPair;
    void** ret = g_origAnimGetter[1](pThis, retPair);
    if (ret && ret[0]) {
        bool wantFast = (!g_shuttingDown && g_cfg.enabled && g_cfg.fastTaskbar);
        ApplyKeyFrameAnimSpeed(ret[0], 1, wantFast);
    }
    return ret;
}

static void** WINAPI Hook_TaskbarAnimSlot2(void* pThis, void** retPair) {
    if (!g_origAnimGetter[2]) return retPair;
    void** ret = g_origAnimGetter[2](pThis, retPair);
    if (ret && ret[0]) {
        bool wantFast = (!g_shuttingDown && g_cfg.enabled && g_cfg.fastTaskbar);
        ApplyKeyFrameAnimSpeed(ret[0], 2, wantFast);
    }
    return ret;
}

static BYTE* AllocRelayPageNearModule(BYTE* modBase) {
    ULONG_PTR center = (ULONG_PTR)modBase;
    const ULONG_PTR kStep = 0x10000;
    const ULONG_PTR kMaxDist = 0x6F000000ULL;
    for (ULONG_PTR delta = kStep; delta < kMaxDist; delta += kStep) {
        ULONG_PTR candidates[2] = {
            (center > delta + 0x100000ULL) ? (center - delta) : 0,
            center + delta
        };
        for (int c = 0; c < 2; ++c) {
            ULONG_PTR addr = candidates[c] & ~(ULONG_PTR)0xFFFF;
            if (addr == 0) continue;
            MEMORY_BASIC_INFORMATION mbi;
            if (VirtualQuery((LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi) &&
                mbi.State == MEM_FREE && mbi.RegionSize >= 0x1000) {
                BYTE* page = (BYTE*)VirtualAlloc((LPVOID)addr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
                if (page) return page;
            }
        }
    }
    return NULL;
}

static bool WindowHasAll4GuidDwords(const BYTE* p, size_t windowLen, const DWORD words[4]) {
    for (int w = 0; w < 4; ++w) {
        bool foundWord = false;
        const BYTE* wb = (const BYTE*)&words[w];
        for (size_t i = 0; i + 4 <= windowLen; ++i) {
            if (p[i] == wb[0] && p[i + 1] == wb[1] && p[i + 2] == wb[2] && p[i + 3] == wb[3]) {
                foundWord = true;
                break;
            }
        }
        if (!foundWord) return false;
    }
    return true;
}

static BYTE* FindSharedAnimFnAndCallSites(BYTE* textStart, size_t textSize, const DWORD guidWords[4], CallSitePatch outPatches[8], int& outCount) {
    outCount = 0;
    if (textSize < 256) return NULL;

    BYTE* guidAnchor = NULL;
    for (size_t i = 0; i + 64 <= textSize; ++i) {
        if (WindowHasAll4GuidDwords(textStart + i, 64, guidWords)) {
            guidAnchor = textStart + i;
            break;
        }
    }
    if (!guidAnchor) return NULL;

    size_t anchorOff = (size_t)(guidAnchor - textStart);
    size_t minOff = (anchorOff > 192) ? (anchorOff - 192) : 0;

    for (size_t candOff = anchorOff; candOff > minOff; --candOff) {
        BYTE prev = textStart[candOff - 1];
        if (prev != 0xCC && prev != 0xC3) continue;
        BYTE* candFn = textStart + candOff;

        int hits = 0;
        for (size_t p = 0; p + 5 <= textSize; ++p) {
            if (textStart[p] == 0xE8) {
                LONG disp = *(const LONG*)(textStart + p + 1);
                BYTE* dest = (textStart + p) + 5 + (INT_PTR)disp;
                if (dest == candFn) {
                    if (hits < 8) {
                        outPatches[hits].callInstr = textStart + p;
                        outPatches[hits].origDisp  = disp;
                        outPatches[hits].hookDisp  = 0;
                    }
                    ++hits;
                }
            }
        }
        if (hits > 0 && hits <= 8) {
            outCount = hits;
            return candFn;
        }
    }
    return NULL;
}

static bool PatchOrRestoreTaskbarViewAnimations(HMODULE hView, bool restore) {
    if (!hView) return false;
    if (restore) {
        if (g_tbAnimCallsPatched) {
            for (int s = 0; s < TB_ANIM_SLOT_COUNT; ++s) {
                for (int i = 0; i < g_animCallPatchCount[s]; ++i) {
                    DWORD oldProt = 0;
                    if (VirtualProtect(g_animCallPatches[s][i].callInstr + 1, sizeof(LONG), PAGE_EXECUTE_READWRITE, &oldProt)) {
                        InterlockedExchange((volatile LONG*)(g_animCallPatches[s][i].callInstr + 1), g_animCallPatches[s][i].origDisp);
                        VirtualProtect(g_animCallPatches[s][i].callInstr + 1, sizeof(LONG), oldProt, &oldProt);
                        FlushInstructionCache(GetCurrentProcess(), g_animCallPatches[s][i].callInstr, 5);
                    }
                }
            }
            g_tbAnimCallsPatched = false;
        }
        SyncCachedTaskbarKeyFrameDurations(false, !g_cfg.enabled || g_shuttingDown != 0, false);
        return true;
    }

    if (g_tbAnimCallsPatched) {
        SyncCachedTaskbarKeyFrameDurations(true, false, true);
        return true;
    }

    BYTE* baseAddr = (BYTE*)hView;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)baseAddr;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(baseAddr + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    BYTE* textStart = NULL;
    size_t textSize = 0;
    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; ++s) {
        if ((sec[s].Characteristics & IMAGE_SCN_CNT_CODE) && sec[s].Misc.VirtualSize > textSize) {
            textStart = baseAddr + sec[s].VirtualAddress;
            textSize  = sec[s].Misc.VirtualSize;
        }
    }
    if (!textStart || textSize < 1024) return false;

    static const DWORD kSlotGuids[TB_ANIM_SLOT_COUNT][4] = {
        { 0xE23DD66Bu, 0x447ED21Cu, 0x9E363A85u, 0xE7021DA2u }, // Expand (22H2-26H2)
        { 0xB7A6330Eu, 0x4362560Au, 0x67DEF798u, 0x1D078C6Fu }, // Collapse #1 (22H2-26H2)
        { 0x4598F99Eu, 0x42FC7CC9u, 0xB05863A0u, 0xB10E7B12u }  // Collapse #2 (26H2 ShyTaskbar)
    };
    static const PFN_SharedAnimGetter kSlotDetours[TB_ANIM_SLOT_COUNT] = {
        &Hook_TaskbarAnimSlot0,
        &Hook_TaskbarAnimSlot1,
        &Hook_TaskbarAnimSlot2
    };

    if (!g_origAnimGetter[0] && !g_origAnimGetter[1] && !g_origAnimGetter[2]) {
        bool foundAny = false;
        BYTE* foundFns[TB_ANIM_SLOT_COUNT] = { NULL, NULL, NULL };
        for (int s = 0; s < TB_ANIM_SLOT_COUNT; ++s) {
            foundFns[s] = FindSharedAnimFnAndCallSites(textStart, textSize, kSlotGuids[s], g_animCallPatches[s], g_animCallPatchCount[s]);
            if (foundFns[s]) foundAny = true;
        }
        if (!foundAny) return false;

        if (!g_tbRelayPage) {
            g_tbRelayPage = AllocRelayPageNearModule(baseAddr);
            if (!g_tbRelayPage) return false;

            for (int s = 0; s < TB_ANIM_SLOT_COUNT; ++s) {
                BYTE* slotStub = g_tbRelayPage + (s * 16);
                slotStub[0] = 0xFF;
                slotStub[1] = 0x25;
                *(DWORD*)(slotStub + 2) = 0;
                *(ULONG_PTR*)(slotStub + 6) = (ULONG_PTR)kSlotDetours[s];
            }

            DWORD oldProt = 0;
            VirtualProtect(g_tbRelayPage, 0x1000, PAGE_EXECUTE_READ, &oldProt);
            FlushInstructionCache(GetCurrentProcess(), g_tbRelayPage, TB_ANIM_SLOT_COUNT * 16);
        }

        for (int s = 0; s < TB_ANIM_SLOT_COUNT; ++s) {
            g_origAnimGetter[s] = (PFN_SharedAnimGetter)foundFns[s];
        }
    }

    bool patchedAny = false;
    const INT_PTR kMinRel32 = -((INT_PTR)0x7FFFFFFFLL) - 1;
    const INT_PTR kMaxRel32 =  ((INT_PTR)0x7FFFFFFFLL);

    for (int s = 0; s < TB_ANIM_SLOT_COUNT; ++s) {
        if (!g_origAnimGetter[s] || !g_tbRelayPage) continue;
        BYTE* relayStub = g_tbRelayPage + (s * 16);
        for (int i = 0; i < g_animCallPatchCount[s]; ++i) {
            INT_PTR rel = (INT_PTR)relayStub - (INT_PTR)(g_animCallPatches[s][i].callInstr + 5);
            if (rel >= kMinRel32 && rel <= kMaxRel32) {
                g_animCallPatches[s][i].hookDisp = (LONG)rel;
                DWORD oldProt = 0;
                if (VirtualProtect(g_animCallPatches[s][i].callInstr + 1, sizeof(LONG), PAGE_EXECUTE_READWRITE, &oldProt)) {
                    InterlockedExchange((volatile LONG*)(g_animCallPatches[s][i].callInstr + 1), g_animCallPatches[s][i].hookDisp);
                    VirtualProtect(g_animCallPatches[s][i].callInstr + 1, sizeof(LONG), oldProt, &oldProt);
                    FlushInstructionCache(GetCurrentProcess(), g_animCallPatches[s][i].callInstr, 5);
                    patchedAny = true;
                }
            }
        }
    }

    if (patchedAny) {
        g_tbAnimCallsPatched = true;
        SyncCachedTaskbarKeyFrameDurations(true, false, true);
    }
    return patchedAny;
}
#endif

static void AddUniqueHookPair(HookPair* pairs, size_t& count, size_t maxCount, FARPROC target, FARPROC detour) {
    if (!target || !detour || count >= maxCount) return;
    for (size_t i = 0; i < count; ++i) {
        if (pairs[i].target == target) return;
    }
    pairs[count++] = { target, detour };
}

static bool PatchExplorerSingleModuleTimingIAT(HMODULE hMod, bool restore, bool includeSlideHooks) {
    if (!hMod || hMod == g_hSelf) return false;
    HMODULE tmp = NULL;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)hMod, &tmp) || tmp != hMod) {
        return false;
    }
    BYTE* baseAddr = (BYTE*)hMod;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)baseAddr;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(baseAddr + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    IMAGE_DATA_DIRECTORY impDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (impDir.VirtualAddress == 0 || impDir.Size == 0) return false;

    HookPair pairs[20];
    size_t pairCount = 0;
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SetTimer,               (FARPROC)Hook_ExplorerSetTimer);
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_TrackMouseEvent,        (FARPROC)Hook_ExplorerTrackMouseEvent);
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SetThreadpoolTimer,     (FARPROC)Hook_ExplorerSetThreadpoolTimer);
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SetThreadpoolTimerKB,   (FARPROC)Hook_ExplorerSetThreadpoolTimer);
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SetThreadpoolTimerNt,   (FARPROC)Hook_ExplorerSetThreadpoolTimer);
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SetThreadpoolTimerEx,   (FARPROC)Hook_ExplorerSetThreadpoolTimerEx);
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SetThreadpoolTimerExKB, (FARPROC)Hook_ExplorerSetThreadpoolTimerEx);
    AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SetThreadpoolTimerExNt, (FARPROC)Hook_ExplorerSetThreadpoolTimerEx);
    if (includeSlideHooks || restore) {
        AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SystemParametersInfoW, (FARPROC)Hook_TaskbarSystemParametersInfoW);
        AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_GetTickCountKB,        (FARPROC)Hook_TaskbarGetTickCount);
        AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_GetTickCountK32,       (FARPROC)Hook_TaskbarGetTickCount);
        AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_GetTickCount64KB,      (FARPROC)Hook_TaskbarGetTickCount64);
        AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_GetTickCount64K32,     (FARPROC)Hook_TaskbarGetTickCount64);
        AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SleepKB,               (FARPROC)Hook_TaskbarSleep);
        AddUniqueHookPair(pairs, pairCount, 20, (FARPROC)Real_SleepK32,              (FARPROC)Hook_TaskbarSleep);
    }

    bool anyHit = false;
    IMAGE_IMPORT_DESCRIPTOR* desc = (IMAGE_IMPORT_DESCRIPTOR*)(baseAddr + impDir.VirtualAddress);
    for (; desc->Name != 0; ++desc) {
        if (!desc->FirstThunk) continue;
        IMAGE_THUNK_DATA* thunk = (IMAGE_THUNK_DATA*)(baseAddr + desc->FirstThunk);
        for (; thunk->u1.Function != 0; ++thunk) {
            FARPROC cur = (FARPROC)thunk->u1.Function;
            for (size_t i = 0; i < pairCount; ++i) {
                FARPROC match = restore ? pairs[i].detour : pairs[i].target;
                FARPROC repl  = restore ? pairs[i].target : pairs[i].detour;
                if (match && repl && cur == match) {
                    DWORD oldProt = 0;
                    if (VirtualProtect(&thunk->u1.Function, sizeof(ULONG_PTR), PAGE_READWRITE, &oldProt)) {
                        thunk->u1.Function = (ULONG_PTR)repl;
                        VirtualProtect(&thunk->u1.Function, sizeof(ULONG_PTR), oldProt, &oldProt);
                        anyHit = true;
                    }
                    break;
                } else if (!restore && pairs[i].detour && cur == pairs[i].detour) {
                    anyHit = true;
                    break;
                }
            }
        }
    }
    return anyHit;
}

static void PatchOrRestoreExplorerTaskbarIAT(bool restore) {
    if (!g_isExplorer || !g_lockReady) return;
    EnterCriticalSection(&g_lock);
    if (restore) {
        g_tbSlidePhase = 0;
        InterlockedExchange(&g_tbSlideTid, 0);
    }
    HMODULE hTaskbar = GetModuleHandleW(L"taskbar.dll");
    HMODULE hExplorerExe = GetModuleHandleW(NULL);
    HMODULE hView = GetModuleHandleW(L"Taskbar.View.dll");
    if (!hView) hView = GetModuleHandleW(L"ExplorerExtensions.dll");
    HMODULE hCoreMsg = GetModuleHandleW(L"CoreMessaging.dll");
    HMODULE hWinUiXaml = GetModuleHandleW(L"Windows.UI.Xaml.dll");

    if (hTaskbar) PatchExplorerSingleModuleTimingIAT(hTaskbar, restore, true);
    else if (hExplorerExe) PatchExplorerSingleModuleTimingIAT(hExplorerExe, restore, true);

    if (hCoreMsg)   PatchExplorerSingleModuleTimingIAT(hCoreMsg, restore, false);
    if (hWinUiXaml) PatchExplorerSingleModuleTimingIAT(hWinUiXaml, restore, false);

    if (hView) {
        bool viewOk = PatchExplorerSingleModuleTimingIAT(hView, restore, false);
#ifdef _WIN64
        bool animOk = PatchOrRestoreTaskbarViewAnimations(hView, restore);
        viewOk = animOk || viewOk;
#endif
        if (viewOk && !restore) {
            InterlockedExchange(&g_expTaskbarViewDone, 1);
        }
    }
    if (restore) {
        InterlockedExchange(&g_expTaskbarViewDone, 0);
    }
    LeaveCriticalSection(&g_lock);
}

static void UnpatchAllModules() {
    if (!g_lockReady) return;
    if (g_isExplorer) {
        PatchOrRestoreExplorerTaskbarIAT(true);
        return;
    }
    EnterCriticalSection(&g_lock);
    for (int i = 0; i < g_patchedModCount; ++i) {
        PatchOrRestoreModuleIAT(g_patchedMods[i], true);
    }
    g_patchedModCount = 0;
    LeaveCriticalSection(&g_lock);
}

static BOOL CALLBACK NotifyDisplayChangeEnumProc(HWND hwnd, LPARAM lParam) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == (DWORD)lParam) {
        PostMessageW(hwnd, WM_DISPLAYCHANGE, 32, MAKELPARAM(1920, 1080));
    }
    return TRUE;
}

static BOOL CALLBACK InitProcessOnceCallback(PINIT_ONCE, PVOID, PVOID*) {
    LoadConfig();
    g_msgAttach      = RegisterWindowMessageW(L"SurroundSplit_AttachMsg");
    g_msgDetach      = RegisterWindowMessageW(L"SurroundSplit_DetachMsg");
    g_msgReload      = RegisterWindowMessageW(L"SurroundSplit_ReloadMsg");

    HMODULE hUser32   = GetModuleHandleW(L"user32.dll");
    HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
    HMODULE hShcore   = GetModuleHandleW(L"shcore.dll");
    if (!hShcore) hShcore = LoadLibraryW(L"shcore.dll");
    HMODULE hComCtl   = GetModuleHandleW(L"comctl32.dll");
    if (!hComCtl) hComCtl = LoadLibraryW(L"comctl32.dll");

    if (hKernel32) {
        Real_GetProcAddress = (PFN_GetProcAddress)GetProcAddress(hKernel32, "GetProcAddress");
        Real_LoadLibraryW   = (PFN_LoadLibraryW)GetProcAddress(hKernel32, "LoadLibraryW");
        Real_LoadLibraryA   = (PFN_LoadLibraryA)GetProcAddress(hKernel32, "LoadLibraryA");
        Real_LoadLibraryExW = (PFN_LoadLibraryExW)GetProcAddress(hKernel32, "LoadLibraryExW");
        Real_LoadLibraryExA      = (PFN_LoadLibraryExA)GetProcAddress(hKernel32, "LoadLibraryExA");
        Real_SetThreadpoolTimer  = (PFN_SetThreadpoolTimer)GetProcAddress(hKernel32, "SetThreadpoolTimer");
        Real_SetThreadpoolTimerEx= (PFN_SetThreadpoolTimerEx)GetProcAddress(hKernel32, "SetThreadpoolTimerEx");
        Real_GetTickCountK32     = (PFN_GetTickCount)GetProcAddress(hKernel32, "GetTickCount");
        Real_GetTickCount64K32   = (PFN_GetTickCount64)GetProcAddress(hKernel32, "GetTickCount64");
        Real_SleepK32            = (PFN_Sleep)GetProcAddress(hKernel32, "Sleep");
    }
    HMODULE hKernelBase = GetModuleHandleW(L"kernelbase.dll");
    if (hKernelBase) {
        Real_SetThreadpoolTimerKB   = (PFN_SetThreadpoolTimer)GetProcAddress(hKernelBase, "SetThreadpoolTimer");
        Real_SetThreadpoolTimerExKB = (PFN_SetThreadpoolTimerEx)GetProcAddress(hKernelBase, "SetThreadpoolTimerEx");
        Real_GetTickCountKB         = (PFN_GetTickCount)GetProcAddress(hKernelBase, "GetTickCount");
        Real_GetTickCount64KB       = (PFN_GetTickCount64)GetProcAddress(hKernelBase, "GetTickCount64");
        Real_SleepKB                = (PFN_Sleep)GetProcAddress(hKernelBase, "Sleep");
        if (!Real_SetThreadpoolTimer)   Real_SetThreadpoolTimer   = Real_SetThreadpoolTimerKB;
        if (!Real_SetThreadpoolTimerEx) Real_SetThreadpoolTimerEx = Real_SetThreadpoolTimerExKB;
    }
    LARGE_INTEGER qf;
    if (QueryPerformanceFrequency(&qf) && qf.QuadPart > 0) {
        g_qpcFreq = qf.QuadPart;
    }
    if (g_isExplorer && !g_hSlideTimer) {
        g_hSlideTimer = CreateWaitableTimerExW(NULL, NULL, 0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
        if (!g_hSlideTimer) g_hSlideTimer = CreateWaitableTimerW(NULL, FALSE, NULL);
    }
    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (hNtdll) {
        Real_SetThreadpoolTimerNt   = (PFN_SetThreadpoolTimer)GetProcAddress(hNtdll, "TpSetTimer");
        Real_SetThreadpoolTimerExNt = (PFN_SetThreadpoolTimerEx)GetProcAddress(hNtdll, "TpSetTimerEx");
    }
    if (hUser32) {
        Real_EnumDisplayMonitors = (PFN_EnumDisplayMonitors)GetProcAddress(hUser32, "EnumDisplayMonitors");
        Real_GetMonitorInfoW     = (PFN_GetMonitorInfoW)GetProcAddress(hUser32, "GetMonitorInfoW");
        Real_GetMonitorInfoA     = (PFN_GetMonitorInfoA)GetProcAddress(hUser32, "GetMonitorInfoA");
        Real_MonitorFromWindow   = (PFN_MonitorFromWindow)GetProcAddress(hUser32, "MonitorFromWindow");
        Real_MonitorFromRect     = (PFN_MonitorFromRect)GetProcAddress(hUser32, "MonitorFromRect");
        Real_MonitorFromPoint    = (PFN_MonitorFromPoint)GetProcAddress(hUser32, "MonitorFromPoint");
        Real_GetSystemMetrics    = (PFN_GetSystemMetrics)GetProcAddress(hUser32, "GetSystemMetrics");
        fnGetDpiForWindow        = (PFN_GetDpiForWindow)GetProcAddress(hUser32, "GetDpiForWindow");
        fnGetSystemMetricsForDpi = (PFN_GetSystemMetricsForDpi)GetProcAddress(hUser32, "GetSystemMetricsForDpi");
        fnIsWindowArranged       = (PFN_IsWindowArranged)GetProcAddress(hUser32, "IsWindowArranged");
        Real_SetTimer              = (PFN_SetTimer)GetProcAddress(hUser32, "SetTimer");
        Real_TrackMouseEvent       = (PFN_TrackMouseEvent)GetProcAddress(hUser32, "TrackMouseEvent");
        Real_SystemParametersInfoW = (PFN_SystemParametersInfoW)GetProcAddress(hUser32, "SystemParametersInfoW");
    }
    if (hShcore) {
        Real_GetDpiForMonitor         = (PFN_GetDpiForMonitor)GetProcAddress(hShcore, "GetDpiForMonitor");
        Real_GetScaleFactorForMonitor = (PFN_GetScaleFactorForMonitor)GetProcAddress(hShcore, "GetScaleFactorForMonitor");
    }
    if (hComCtl) {
        fnSetWindowSubclass = (PFN_SetWindowSubclass)GetProcAddress(hComCtl, "SetWindowSubclass");
        if (!fnSetWindowSubclass) fnSetWindowSubclass = (PFN_SetWindowSubclass)GetProcAddress(hComCtl, MAKEINTRESOURCEA(410));
        fnRemoveWindowSubclass = (PFN_RemoveWindowSubclass)GetProcAddress(hComCtl, "RemoveWindowSubclass");
        if (!fnRemoveWindowSubclass) fnRemoveWindowSubclass = (PFN_RemoveWindowSubclass)GetProcAddress(hComCtl, MAKEINTRESOURCEA(412));
        fnDefSubclassProc = (PFN_DefSubclassProc)GetProcAddress(hComCtl, "DefSubclassProc");
        if (!fnDefSubclassProc) fnDefSubclassProc = (PFN_DefSubclassProc)GetProcAddress(hComCtl, MAKEINTRESOURCEA(413));
    }

    HMODULE hPinned = NULL;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        (LPCWSTR)InitProcessOnceCallback,
        &hPinned);

    if (!g_isExplorer) {
        if (!DetectWinUiFrameworkInProcess()) {
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
            if (snap != INVALID_HANDLE_VALUE) {
                MODULEENTRY32W me;
                ZeroMemory(&me, sizeof(me));
                me.dwSize = sizeof(me);
                if (Module32FirstW(snap, &me)) {
                    do {
                        if (IsWinUiDesktopFrameworkModule(me.szModule)) {
                            InterlockedExchange(&g_noIatVirtualMonitors, 1);
                            break;
                        }
                    } while (Module32NextW(snap, &me));
                }
                if (g_noIatVirtualMonitors == 0 && Module32FirstW(snap, &me)) {
                    do {
                        PatchOrRestoreModuleIAT(me.hModule, false);
                    } while (Module32NextW(snap, &me));
                }
                CloseHandle(snap);
            } else {
                PatchOrRestoreModuleIAT(GetModuleHandleW(NULL), false);
            }

            if (g_noIatVirtualMonitors == 0 && ResolveRealSurroundMonitor() != NULL) {
                EnumWindows(NotifyDisplayChangeEnumProc, (LPARAM)GetCurrentProcessId());
            }
        }
    } else if (g_cfg.enabled && g_cfg.fastTaskbar) {
        PatchOrRestoreExplorerTaskbarIAT(false);
    }
    return TRUE;
}

static void RepatchLoadedModulesOnReattach() {
    if (g_isExplorer) {
        if (g_cfg.enabled && g_cfg.fastTaskbar) PatchOrRestoreExplorerTaskbarIAT(false);
        return;
    }
    if (DetectWinUiFrameworkInProcess()) return;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me;
        ZeroMemory(&me, sizeof(me));
        me.dwSize = sizeof(me);
        if (Module32FirstW(snap, &me)) {
            do {
                if (IsWinUiDesktopFrameworkModule(me.szModule)) {
                    InterlockedExchange(&g_noIatVirtualMonitors, 1);
                    break;
                }
            } while (Module32NextW(snap, &me));
        }
        if (g_noIatVirtualMonitors == 0 && Module32FirstW(snap, &me)) {
            do {
                PatchOrRestoreModuleIAT(me.hModule, false);
            } while (Module32NextW(snap, &me));
        }
        CloseHandle(snap);
    } else {
        PatchOrRestoreModuleIAT(GetModuleHandleW(NULL), false);
    }
    if (g_noIatVirtualMonitors == 0 && ResolveRealSurroundMonitor() != NULL) {
        EnumWindows(NotifyDisplayChangeEnumProc, (LPARAM)GetCurrentProcessId());
    }
}

static void EnsureInitialized() {
    InitOnceExecuteOnce(&g_initOnce, InitProcessOnceCallback, NULL, NULL);
}

static bool IsEligibleTopLevelWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return false;
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if (style & WS_CHILD) return false;
    if (GetAncestor(hwnd, GA_PARENT) != GetDesktopWindow()) return false;

    if (!IsWindowVisible(hwnd) && !(style & (WS_MAXIMIZEBOX | WS_THICKFRAME))) {
        return false;
    }

    wchar_t cls[64];
    cls[0] = L'\0';
    GetClassNameW(hwnd, cls, 64);

    if (_wcsicmp(cls, L"Shell_TrayWnd") == 0 ||
        _wcsicmp(cls, L"SecondaryTrayWnd") == 0 ||
        _wcsicmp(cls, L"Progman") == 0 ||
        _wcsicmp(cls, L"WorkerW") == 0 ||
        _wcsicmp(cls, L"#32768") == 0 ||
        _wcsicmp(cls, L"tooltips_class32") == 0 ||
        _wcsicmp(cls, L"SysShadow") == 0 ||
        _wcsicmp(cls, L"GDI+ Hook Window Class") == 0 ||
        _wcsicmp(cls, L"IME") == 0 ||
        _wcsicmp(cls, L"MSCTFIME UI") == 0 ||
        _wcsicmp(cls, L"CicMarshalWndClass") == 0 ||
        _wcsicmp(cls, L"CicLoaderWndClass") == 0 ||
        _wcsicmp(cls, L"SurroundSplitSettingsWnd") == 0) {
        return false;
    }
    if (_wcsicmp(cls, L"WinUIDesktopWin32WindowClass") == 0) {
        InterlockedExchange(&g_noIatVirtualMonitors, 1);
    }
    if (g_isExplorer) {
        return (_wcsicmp(cls, L"CabinetWClass") == 0 || _wcsicmp(cls, L"ExploreWClass") == 0);
    }
    return true;
}

static void GetWindowFramePadding(HWND hwnd, int& fx, int& fy) {
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if (!(style & WS_THICKFRAME)) {
        fx = 0;
        fy = 0;
        return;
    }
    if (fnGetDpiForWindow && fnGetSystemMetricsForDpi) {
        UINT dpi = fnGetDpiForWindow(hwnd);
        if (dpi > 0) {
            fx = fnGetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + fnGetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            fy = fnGetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + fnGetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            return;
        }
    }
    int cxSize = Real_GetSystemMetrics ? Real_GetSystemMetrics(SM_CXSIZEFRAME) : GetSystemMetrics(SM_CXSIZEFRAME);
    int cySize = Real_GetSystemMetrics ? Real_GetSystemMetrics(SM_CYSIZEFRAME) : GetSystemMetrics(SM_CYSIZEFRAME);
    int cxPad  = Real_GetSystemMetrics ? Real_GetSystemMetrics(SM_CXPADDEDBORDER) : GetSystemMetrics(SM_CXPADDEDBORDER);
    fx = cxSize + cxPad;
    fy = cySize + cxPad;
}

// WinUI 3 (WinUIDesktopWin32WindowClass) & UWP (ApplicationFrameWindow) clip their Mica SystemBackdrop and
// DesktopChildSiteBridge XAML content to DWMWA_EXTENDED_FRAME_BOUNDS (WinRect inset by fx on left & right),
// rather than stretching an opaque client bitmap via WM_NCCALCSIZE. Expanding WinRect by -fx/+2*fx aligns their
// visible DWM extended frame flush with the physical monitor edges (0px gap and 0px cross-monitor spill).
static bool UsesDwmNativeFrameInset(HWND hwnd) {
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

static void ComputeSplitMaxBounds(HWND hwnd, const MONITORINFOEXW& full, int cols, int col, int fx, int fy, int& outX, int& outY, int& outW, int& outH) {
    MONITORINFOEXW split;
    SplitSurroundInfo(full, cols, col, split);

    int workW = split.rcWork.right - split.rcWork.left;
    int workH = split.rcWork.bottom - split.rcWork.top;
    outY = split.rcWork.top - fy;
    outH = workH + fy * 2;
    if (g_cfg.zeroSpillBorders && !UsesDwmNativeFrameInset(hwnd)) {
        outX = split.rcWork.left;
        outW = workW;
    } else {
        outX = split.rcWork.left - fx;
        outW = workW + fx * 2;
    }
}

static void ComputeFullSpanMaxBounds(HWND hwnd, const MONITORINFOEXW& full, int fx, int fy, int& outX, int& outY, int& outW, int& outH) {
    RECT work = full.rcWork;
    int workW = work.right - work.left;
    int workH = work.bottom - work.top;
    outY = work.top - fy;
    outH = workH + fy * 2;
    if (g_cfg.zeroSpillBorders && !UsesDwmNativeFrameInset(hwnd)) {
        outX = work.left;
        outW = workW;
    } else {
        outX = work.left - fx;
        outW = workW + fx * 2;
    }
}

static bool IsSpanFullscreenWanted(HWND hwnd) {
    if (IsSpanModifierPressed()) return true;
    ULONG_PTR mode = (ULONG_PTR)GetPropW(hwnd, L"SSM_SpanFS");
    if (mode == 2) return true;
    if (mode == 1) {
        DWORD tick = (DWORD)(ULONG_PTR)GetPropW(hwnd, L"SSM_SpanTick");
        DWORD now = GetTickCount() | 1;
        if (tick != 0 && (now - tick) < 2500) return true;
        RemovePropW(hwnd, L"SSM_SpanFS");
        RemovePropW(hwnd, L"SSM_SpanTick");
    }
    return false;
}

static void ApplyDwmCleanEdges(HWND hwnd, bool borderlessSquare) {
    bool isPinned = (GetPropW(hwnd, L"SSM_PinnedTop") != NULL);
    if (borderlessSquare && g_cfg.zeroSpillBorders) {
        if (!GetPropW(hwnd, L"SSM_DwmMax")) {
            COLORREF borderCol = isPinned ? kPinnedBorderRgb : (COLORREF)0xFFFFFFFE;
            DWORD noRound = 1; // DWMWCP_DONOTROUND
            DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &borderCol, sizeof(borderCol));
            DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &noRound, sizeof(noRound));
            SetPropW(hwnd, L"SSM_DwmMax", (HANDLE)1);
        }
    } else {
        if (GetPropW(hwnd, L"SSM_DwmMax")) {
            COLORREF defBorder = isPinned ? kPinnedBorderRgb : (COLORREF)0xFFFFFFFF;
            DWORD defRound = 0; // DWMWCP_DEFAULT
            DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &defBorder, sizeof(defBorder));
            DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &defRound, sizeof(defRound));
            RemovePropW(hwnd, L"SSM_DwmMax");
        }
    }
}

static bool IsNativelyArranged(HWND hwnd) {
    return (fnIsWindowArranged != NULL && hwnd != NULL && fnIsWindowArranged(hwnd) != FALSE);
}

static void MaybeRescueBezelSplitSpawn(HWND hwnd) {
    if (!g_cfg.autoFixBezelSpawns || g_shuttingDown || !g_cfg.enabled || g_userExcluded) return;
    if (GetPropW(hwnd, L"SSM_InitPos")) return;
    SetPropW(hwnd, L"SSM_InitPos", (HANDLE)1);

    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) return;
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if (style & (WS_MAXIMIZE | WS_MINIMIZE | WS_CHILD)) return;
    if (!(style & (WS_CAPTION | WS_THICKFRAME | WS_POPUP))) return;

    HMONITOR hMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL) : NULL;
    if (!hMon || !Real_GetMonitorInfoW) return;
    MONITORINFOEXW full;
    ZeroMemory(&full, sizeof(full));
    full.cbSize = sizeof(full);
    if (!Real_GetMonitorInfoW(hMon, &full)) return;
    int cols = GetSurroundColumns(full);
    if (cols <= 1) return;

    RECT rc;
    if (!GetWindowRect(hwnd, &rc)) return;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int monW = full.rcMonitor.right - full.rcMonitor.left;
    int monH = full.rcMonitor.bottom - full.rcMonitor.top;
    int colW = monW / cols;
    if (w < 100 || h < 60 || w > (colW - 24) || h > (monH - 16)) return;

    bool straddlesSeam = false;
    for (int c = 0; c < cols - 1; ++c) {
        LONG cL = 0, cR = 0;
        GetColBounds(full, cols, c, cL, cR);
        if (rc.left + 24 < cR && rc.right - 24 > cR) {
            straddlesSeam = true;
            break;
        }
    }
    if (!straddlesSeam) return;

    int targetCol = XToColumn(rc.left + w / 2, full, cols);
    POINT pt;
    if (GetCursorPos(&pt) &&
        pt.x >= full.rcMonitor.left && pt.x < full.rcMonitor.right &&
        pt.y >= full.rcMonitor.top  && pt.y < full.rcMonitor.bottom) {
        targetCol = XToColumn(pt.x, full, cols);
    }

    MONITORINFOEXW split;
    SplitSurroundInfo(full, cols, targetCol, split);
    int workW = split.rcWork.right - split.rcWork.left;
    int workH = split.rcWork.bottom - split.rcWork.top;
    int newX = split.rcWork.left + (workW - w) / 2;
    int newY = rc.top;
    if (newY < split.rcWork.top) newY = split.rcWork.top + (workH - h) / 2;
    if (newY + h > split.rcWork.bottom) newY = MaxL(split.rcWork.top, split.rcWork.bottom - h);

    SetPropW(hwnd, L"SSM_Col", (HANDLE)(ULONG_PTR)(targetCol + 1));
    SetWindowPos(hwnd, NULL, newX, newY, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
}

static void RegisterSubclassedHwnd(HWND hwnd) {
    if (!g_lockReady || !hwnd) return;
    EnterCriticalSection(&g_lock);
    int freeIdx = -1;
    for (int i = 0; i < g_subHwndCount; ++i) {
        if (g_subHwnds[i] == hwnd) {
            LeaveCriticalSection(&g_lock);
            return;
        }
        if (freeIdx < 0 && (g_subHwnds[i] == NULL || !IsWindow(g_subHwnds[i]))) {
            freeIdx = i;
        }
    }
    if (freeIdx >= 0) {
        g_subHwnds[freeIdx] = hwnd;
    } else if (g_subHwndCount < 512) {
        g_subHwnds[g_subHwndCount++] = hwnd;
    }
    LeaveCriticalSection(&g_lock);
}

static void UnregisterSubclassedHwnd(HWND hwnd) {
    if (!g_lockReady || !hwnd) return;
    EnterCriticalSection(&g_lock);
    for (int i = 0; i < g_subHwndCount; ++i) {
        if (g_subHwnds[i] == hwnd) {
            g_subHwnds[i] = NULL;
        }
    }
    LeaveCriticalSection(&g_lock);
}

static LRESULT CALLBACK SubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR) {
    if (g_msgDetach != 0 && uMsg == g_msgDetach) {
        ApplyDwmCleanEdges(hwnd, false);
        RemovePropW(hwnd, L"SSM_SpanMax");
        RemovePropW(hwnd, L"SSM_SpanFS");
        RemovePropW(hwnd, L"SSM_SpanTick");
        RemovePropW(hwnd, L"SSM_SpanMaxTick");
        RemovePropW(hwnd, L"SSM_InSpanMMI");
        RemovePropW(hwnd, L"SSM_MoveTick");
        RemovePropW(hwnd, L"SSM_MoveCol");
        RemovePropW(hwnd, L"SSM_PreMinCol");
        RemovePropW(hwnd, L"SSM_PreMinSpanMax");
        if (fnRemoveWindowSubclass) fnRemoveWindowSubclass(hwnd, SubclassProc, uIdSubclass);
        RemovePropW(hwnd, L"SSM_Sub12");
        UnregisterSubclassedHwnd(hwnd);
        return 0;
    }

    if (uMsg == WM_QUERYENDSESSION || uMsg == WM_ENDSESSION) {
        if (uMsg == WM_ENDSESSION && wParam != FALSE) {
            InterlockedExchange(&g_shuttingDown, 1);
        }
        return fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
    }

    if (uMsg == WM_NCDESTROY) {
        LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
        if (fnRemoveWindowSubclass) fnRemoveWindowSubclass(hwnd, SubclassProc, uIdSubclass);
        RemovePropW(hwnd, L"SSM_Sub12");
        UnregisterSubclassedHwnd(hwnd);
        return lr;
    }

    if (uMsg == WM_SHOWWINDOW && wParam == TRUE && lParam == 0) {
        LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
        if (IsEligibleTopLevelWindow(hwnd)) {
            MaybeRescueBezelSplitSpawn(hwnd);
        }
        return lr;
    }

    if (uMsg == WM_ENTERSIZEMOVE) {
        RemovePropW(hwnd, L"SSM_WasMoved");
    } else if (uMsg == WM_MOVING) {
        SetPropW(hwnd, L"SSM_WasMoved", (HANDLE)1);
        POINT pt;
        // Track live cursor physical column so native Windows 11 Top-Edge Drag-to-Maximize lands on the monitor under the cursor
        if (!g_shuttingDown && g_cfg.enabled && !g_userExcluded && GetCursorPos(&pt)) {
            HMONITOR hMoveMon = Real_MonitorFromPoint ? Real_MonitorFromPoint(pt, MONITOR_DEFAULTTONULL) : NULL;
            MONITORINFOEXW moveFull;
            ZeroMemory(&moveFull, sizeof(moveFull));
            moveFull.cbSize = sizeof(moveFull);
            if (hMoveMon && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMoveMon, &moveFull)) {
                int moveCols = GetSurroundColumns(moveFull);
                if (moveCols > 1) {
                    int curMoveCol = XToColumn(pt.x, moveFull, moveCols);
                    SetPropW(hwnd, L"SSM_MoveCol",  (HANDLE)(ULONG_PTR)(curMoveCol + 1));
                    SetPropW(hwnd, L"SSM_MoveTick", (HANDLE)(ULONG_PTR)(GetTickCount() | 1));
                    SetPropW(hwnd, L"SSM_Col",      (HANDLE)(ULONG_PTR)(curMoveCol + 1));
                }
            }
        }
    } else if (uMsg == WM_EXITSIZEMOVE) {
        bool wasMoved = (GetPropW(hwnd, L"SSM_WasMoved") != NULL);
        RemovePropW(hwnd, L"SSM_WasMoved");
        LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
        if (!IsDesktopMaximizedStyle(GetWindowLongW(hwnd, GWL_STYLE))) {
            RemovePropW(hwnd, L"SSM_SpanMax");
            RemovePropW(hwnd, L"SSM_SpanMaxTick");
        }
        if (wasMoved && GetPropW(hwnd, L"SSM_Snapped")) {
            RemovePropW(hwnd, L"SSM_Snapped");
            ApplyDwmCleanEdges(hwnd, false);
        }
        return lr;
    }

    if (!g_shuttingDown && g_cfg.enabled && !g_userExcluded) {
        bool isParentClick = (uMsg == WM_PARENTNOTIFY && (LOWORD(wParam) == WM_LBUTTONDOWN || LOWORD(wParam) == WM_RBUTTONDOWN));
        if (uMsg == WM_NCLBUTTONDOWN || uMsg == WM_NCLBUTTONUP || uMsg == WM_NCLBUTTONDBLCLK ||
            uMsg == WM_LBUTTONDOWN   || uMsg == WM_LBUTTONUP   || uMsg == WM_LBUTTONDBLCLK   ||
            uMsg == WM_SYSCOMMAND    || isParentClick) {
            bool isMinCmd = (uMsg == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_MINIMIZE) ||
                            ((uMsg == WM_NCLBUTTONDOWN || uMsg == WM_NCLBUTTONUP) && wParam == HTMINBUTTON);
            if (isMinCmd && !IsIconic(hwnd) && IsEligibleTopLevelWindow(hwnd)) {
                HMONITOR hMinMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : NULL;
                MONITORINFOEXW minFull;
                ZeroMemory(&minFull, sizeof(minFull));
                minFull.cbSize = sizeof(minFull);
                if (hMinMon && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMinMon, &minFull)) {
                    int minCols = GetSurroundColumns(minFull);
                    if (minCols > 1) SnapshotPreMinimizeState(hwnd, minFull, minCols);
                }
            }
            if (!isMinCmd && IsSpanModifierPressed()) {
                SetPropW(hwnd, L"SSM_SpanMaxTick", (HANDLE)(ULONG_PTR)(GetTickCount() | 1));
            }
            LONG curStyle = GetWindowLongW(hwnd, GWL_STYLE);
            // Pre-arm SSM_SpanMax when Shift+Maximizing a floating window via titlebar button or SC_MAXIMIZE
            if (!IsDesktopMaximizedStyle(curStyle) && HasRecentSpanMaximizeIntent(hwnd) &&
                ((uMsg == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_MAXIMIZE) ||
                 ((uMsg == WM_NCLBUTTONDOWN || uMsg == WM_NCLBUTTONUP) && wParam == HTMAXBUTTON))) {
                SetPropW(hwnd, L"SSM_SpanMax", (HANDLE)1);
            }
            // Allow Shift + clicking Restore/Maximize button on an already single-monitor-maximized window to expand across all Surround monitors
            bool isMaxBtnClick = ((uMsg == WM_NCLBUTTONDOWN || uMsg == WM_NCLBUTTONUP) && wParam == HTMAXBUTTON);
            bool isSysRestore  = (uMsg == WM_SYSCOMMAND && ((wParam & 0xFFF0) == SC_RESTORE || (wParam & 0xFFF0) == SC_MAXIMIZE));
            if ((isMaxBtnClick || isSysRestore) && IsSpanModifierPressed() &&
                IsDesktopMaximizedStyle(curStyle) && !GetPropW(hwnd, L"SSM_SpanMax") &&
                IsEligibleTopLevelWindow(hwnd)) {
                HMONITOR hMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : NULL;
                MONITORINFOEXW full;
                ZeroMemory(&full, sizeof(full));
                full.cbSize = sizeof(full);
                if (hMon && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMon, &full) && GetSurroundColumns(full) > 1) {
                    int cols = GetSurroundColumns(full);
                    int col = GetColForHwnd(hwnd, full, cols);
                    SetPropW(hwnd, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
                    SetPropW(hwnd, L"SSM_SpanMax", (HANDLE)1);
                    RemovePropW(hwnd, L"SSM_SpanMaxTick");
                    int fx = 0, fy = 0, winX = 0, winY = 0, winW = 0, winH = 0;
                    GetWindowFramePadding(hwnd, fx, fy);
                    ComputeFullSpanMaxBounds(hwnd, full, fx, fy, winX, winY, winW, winH);
                    ApplyDwmCleanEdges(hwnd, true);
                    SetWindowPos(hwnd, NULL, winX, winY, winW, winH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                    return 0;
                }
            }
        }
    }

    if (uMsg == WM_NCCALCSIZE && wParam == TRUE && lParam != 0) {
        if (!g_shuttingDown && g_cfg.enabled && !g_userExcluded && IsEligibleTopLevelWindow(hwnd)) {
            LONG ncStyle = GetWindowLongW(hwnd, GWL_STYLE);
            HMONITOR hMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : NULL;
            MONITORINFOEXW full;
            ZeroMemory(&full, sizeof(full));
            full.cbSize = sizeof(full);
            if (hMon && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMon, &full)) {
                int cols = GetSurroundColumns(full);
                if (cols > 1) {
                    NCCALCSIZE_PARAMS* nccsp = (NCCALCSIZE_PARAMS*)lParam;
                    // Guard frameless fullscreen windows (including Chromium fullscreen entered from WS_MAXIMIZE)
                    // so no residual border or auto-hide taskbar inset exposes desktop background at the bottom.
                    if ((ncStyle & WS_CAPTION) == 0 && !IsDesktopMaximizedStyle(ncStyle)) {
                        RECT origRc = nccsp->rgrc[0];
                        LONG origW  = origRc.right - origRc.left;
                        LONG monW   = full.rcMonitor.right - full.rcMonitor.left;
                        LONG colW   = monW / cols;
                        bool coversFullH = (origRc.top <= full.rcMonitor.top && origRc.bottom >= full.rcMonitor.bottom);
                        bool matchesFsW  = ((origW >= colW - 4 && origW <= colW + 4) || (origW >= monW - 4 && origW <= monW + 4));
                        if (coversFullH && matchesFsW) {
                            LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
                            if (nccsp->rgrc[0].left   > origRc.left)   nccsp->rgrc[0].left   = origRc.left;
                            if (nccsp->rgrc[0].top    > origRc.top)    nccsp->rgrc[0].top    = origRc.top;
                            if (nccsp->rgrc[0].right  < origRc.right)  nccsp->rgrc[0].right  = origRc.right;
                            if (nccsp->rgrc[0].bottom < origRc.bottom) nccsp->rgrc[0].bottom = origRc.bottom;
                            return lr;
                        }
                    } else if (g_cfg.zeroSpillBorders && IsDesktopMaximizedStyle(ncStyle) && !UsesDwmNativeFrameInset(hwnd)) {
                        int fx = 0, fy = 0;
                        GetWindowFramePadding(hwnd, fx, fy);
                        if (fx > 0) {
                            LONG origL = nccsp->rgrc[0].left;
                            LONG origR = nccsp->rgrc[0].right;
                            LONG rectW = origR - origL;
                            int fullWorkW = full.rcWork.right - full.rcWork.left;
                            bool isSpan = (GetPropW(hwnd, L"SSM_SpanMax") != NULL) || (GetPropW(hwnd, L"SSM_PreMinSpanMax") != NULL) || !g_cfg.splitMaximize;
                            bool needsZeroSpillTrim = isSpan
                                ? (rectW >= fullWorkW - 8 && rectW <= fullWorkW + 4)
                                : (rectW <= (fullWorkW / cols + 4));

                            if (needsZeroSpillTrim) {
                                nccsp->rgrc[0].left  -= fx;
                                nccsp->rgrc[0].right += fx;
                                LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
                                if (nccsp->rgrc[0].left < origL || (isSpan && nccsp->rgrc[0].left > origL + fx * 2)) {
                                    nccsp->rgrc[0].left = origL;
                                }
                                if (nccsp->rgrc[0].right > origR || (isSpan && nccsp->rgrc[0].right < origR - fx * 2)) {
                                    nccsp->rgrc[0].right = origR;
                                }
                                return lr;
                            }
                        }
                    }
                }
            }
        }
        return fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
    }

    if (uMsg == WM_GETMINMAXINFO && lParam != 0) {
        bool eligible = (!g_shuttingDown && g_cfg.enabled && !g_userExcluded && IsEligibleTopLevelWindow(hwnd));
        LONG mmiStyle = eligible ? GetWindowLongW(hwnd, GWL_STYLE) : 0;
        bool isFramelessZoomedFs = eligible && ((mmiStyle & WS_MAXIMIZE) != 0) && IsFramelessFullscreenStyle(mmiStyle);
        bool hasSpanProp = (GetPropW(hwnd, L"SSM_SpanMax") != NULL) || (GetPropW(hwnd, L"SSM_PreMinSpanMax") != NULL);
        bool wantSpan = eligible && (!isFramelessZoomedFs) &&
                        (!g_cfg.splitMaximize || HasRecentSpanMaximizeIntent(hwnd) || hasSpanProp);
        if (wantSpan && IsDesktopMaximizedStyle(mmiStyle)) {
            SetPropW(hwnd, L"SSM_SpanMax", (HANDLE)1);
        }
        if (wantSpan) SetPropW(hwnd, L"SSM_InSpanMMI", (HANDLE)1);
        LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
        if (wantSpan) RemovePropW(hwnd, L"SSM_InSpanMMI");
        if (eligible) {
            HMONITOR hMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : NULL;
            MONITORINFOEXW full;
            ZeroMemory(&full, sizeof(full));
            full.cbSize = sizeof(full);

            if (hMon && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMon, &full)) {
                int cols = GetSurroundColumns(full);
                if (cols > 1) {
                    g_realSurroundMon = hMon;
                    MINMAXINFO* mmi = (MINMAXINFO*)lParam;
                    int winX = 0, winY = 0, winW = 0, winH = 0;

                    if (isFramelessZoomedFs) {
                        // Chromium/Electron leaves WS_MAXIMIZE set while clearing WS_CAPTION|WS_THICKFRAME in fullscreen
                        int monW = full.rcMonitor.right - full.rcMonitor.left;
                        int monH = full.rcMonitor.bottom - full.rcMonitor.top;
                        if (!g_cfg.splitFullscreen || IsSpanFullscreenWanted(hwnd)) {
                            winX = full.rcMonitor.left;
                            winY = full.rcMonitor.top;
                            winW = monW;
                            winH = monH;
                        } else {
                            int col = GetColForHwnd(hwnd, full, cols);
                            LONG colL = 0, colR = 0;
                            GetColBounds(full, cols, col, colL, colR);
                            winX = colL;
                            winY = full.rcMonitor.top;
                            winW = colR - colL;
                            winH = monH;
                        }
                    } else {
                        int fx = 0, fy = 0;
                        GetWindowFramePadding(hwnd, fx, fy);
                        if (wantSpan) {
                            if (IsDesktopMaximizedStyle(mmiStyle)) {
                                SetPropW(hwnd, L"SSM_SpanMax", (HANDLE)1);
                            }
                            ComputeFullSpanMaxBounds(hwnd, full, fx, fy, winX, winY, winW, winH);
                        } else {
                            int col = GetColForHwnd(hwnd, full, cols);
                            ComputeSplitMaxBounds(hwnd, full, cols, col, fx, fy, winX, winY, winW, winH);
                        }
                    }

                    mmi->ptMaxPosition.x = winX - full.rcMonitor.left;
                    mmi->ptMaxPosition.y = winY - full.rcMonitor.top;
                    mmi->ptMaxSize.x     = winW;
                    mmi->ptMaxSize.y     = winH;
                    if (mmi->ptMaxTrackSize.x < winW) mmi->ptMaxTrackSize.x = winW;
                    if (mmi->ptMaxTrackSize.y < winH) mmi->ptMaxTrackSize.y = winH;

                    ApplyDwmCleanEdges(hwnd, true);
                    return 0;
                }
            }
        }
        return lr;
    }

    if (uMsg == WM_WINDOWPOSCHANGING && lParam != 0) {
        bool eligible = (!g_shuttingDown && g_cfg.enabled && !g_userExcluded && IsEligibleTopLevelWindow(hwnd));
        LONG preStyle = eligible ? GetWindowLongW(hwnd, GWL_STYLE) : 0;
        if (eligible && IsDesktopMaximizedStyle(preStyle) &&
            (!g_cfg.splitMaximize || HasRecentSpanMaximizeIntent(hwnd) || GetPropW(hwnd, L"SSM_SpanMax") || GetPropW(hwnd, L"SSM_PreMinSpanMax"))) {
            SetPropW(hwnd, L"SSM_SpanMax", (HANDLE)1);
        }

        LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
        if (eligible) {
            WINDOWPOS* wp = (WINDOWPOS*)lParam;
            HMONITOR hMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : NULL;
            MONITORINFOEXW full;
            ZeroMemory(&full, sizeof(full));
            full.cbSize = sizeof(full);

            if (hMon && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMon, &full)) {
                int cols = GetSurroundColumns(full);
                if (cols > 1) {
                    int monW = full.rcMonitor.right - full.rcMonitor.left;
                    int monH = full.rcMonitor.bottom - full.rcMonitor.top;
                    int colW = monW / cols;
                    LONG style = GetWindowLongW(hwnd, GWL_STYLE);

                    bool isMinimizingOrIconic = ((style & WS_MINIMIZE) != 0) ||
                                                IsIconic(hwnd) ||
                                                (!(wp->flags & SWP_NOMOVE) && IsParkedMinimizedPos(wp->x, wp->y));
                    if (isMinimizingOrIconic) {
                        SnapshotPreMinimizeState(hwnd, full, cols);
                        return lr;
                    }

                    if (IsDesktopMaximizedStyle(style)) {
                        RemovePropW(hwnd, L"SSM_SpanFS");
                        RemovePropW(hwnd, L"SSM_SpanTick");
                        RemovePropW(hwnd, L"SSM_Snapped");

                        if (!g_cfg.splitMaximize || HasRecentSpanMaximizeIntent(hwnd) || GetPropW(hwnd, L"SSM_PreMinSpanMax") != NULL) {
                            SetPropW(hwnd, L"SSM_SpanMax", (HANDLE)1);
                        }

                        if (!(wp->flags & SWP_NOSIZE)) {
                            RemovePropW(hwnd, L"SSM_SpanMaxTick");
                            int fx = 0, fy = 0;
                            GetWindowFramePadding(hwnd, fx, fy);
                            int winX = 0, winY = 0, winW = 0, winH = 0;

                            if (GetPropW(hwnd, L"SSM_SpanMax") || !g_cfg.splitMaximize) {
                                ComputeFullSpanMaxBounds(hwnd, full, fx, fy, winX, winY, winW, winH);
                            } else {
                                ULONG_PTR preMinCol = (ULONG_PTR)GetPropW(hwnd, L"SSM_PreMinCol");
                                int col = 0;
                                if (preMinCol >= 1 && (int)preMinCol <= cols) {
                                    col = (int)(preMinCol - 1);
                                } else {
                                    bool hasRecentDragCol = (GetPropW(hwnd, L"SSM_MoveTick") != NULL);
                                    bool validWpPos = !(wp->flags & SWP_NOMOVE) && !IsParkedMinimizedPos(wp->x, wp->y);
                                    col = (!hasRecentDragCol && validWpPos && wp->cx > 0 && wp->cx <= (colW + 48))
                                          ? XToColumn(wp->x + wp->cx / 2, full, cols)
                                          : GetColForHwnd(hwnd, full, cols);
                                }
                                SetPropW(hwnd, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
                                ComputeSplitMaxBounds(hwnd, full, cols, col, fx, fy, winX, winY, winW, winH);
                            }

                            wp->x  = winX;
                            wp->y  = winY;
                            wp->cx = winW;
                            wp->cy = winH;
                            wp->flags &= ~SWP_NOMOVE;
                        }
                        ApplyDwmCleanEdges(hwnd, true);
                    } else {
                        if (!(wp->flags & SWP_NOSIZE) && !(style & WS_MAXIMIZE) && !HasRecentSpanMaximizeIntent(hwnd)) {
                            RemovePropW(hwnd, L"SSM_SpanMax");
                        }

                        if (g_cfg.splitFullscreen && !(wp->flags & SWP_NOSIZE)) {
                            bool nativelyArranged = IsNativelyArranged(hwnd);
                            bool hasThickCaption  = ((style & (WS_CAPTION | WS_THICKFRAME)) == (WS_CAPTION | WS_THICKFRAME));
                            bool exactMonitorRect = (!(wp->flags & SWP_NOMOVE) && wp->x == full.rcMonitor.left && wp->y == full.rcMonitor.top && wp->cx == monW && wp->cy == monH);
                            bool isFullSurroundFS = (!nativelyArranged) && (!GetPropW(hwnd, L"SSM_Snapped")) && (wp->cx >= (monW - 8) && wp->cy >= (monH - 8)) && (!hasThickCaption || exactMonitorRect);
                            bool isSingleBorderlessFS = (!nativelyArranged) && (wp->cx >= (colW - 64) && wp->cx <= (colW + 16) &&
                                                         wp->cy >= (monH - 2) && wp->cy <= (monH + 2) &&
                                                         (style & WS_CAPTION) != WS_CAPTION);

                            if (isFullSurroundFS || isSingleBorderlessFS) {
                                if (IsSpanFullscreenWanted(hwnd)) {
                                    SetPropW(hwnd, L"SSM_SpanFS", (HANDLE)2);
                                    wp->x = full.rcMonitor.left;
                                    if (isSingleBorderlessFS) {
                                        wp->y  = full.rcMonitor.top;
                                        wp->cy = monH;
                                    }
                                    wp->cx = monW;
                                    wp->flags &= ~SWP_NOMOVE;
                                } else if (isFullSurroundFS) {
                                    int col = GetColForHwnd(hwnd, full, cols);
                                    LONG colL = 0, colR = 0;
                                    GetColBounds(full, cols, col, colL, colR);
                                    wp->x  = colL;
                                    wp->y  = full.rcMonitor.top;
                                    wp->cx = colR - colL;
                                    wp->cy = monH;
                                    wp->flags &= ~SWP_NOMOVE;
                                }
                                ApplyDwmCleanEdges(hwnd, true);
                                return lr;
                            } else {
                                RemovePropW(hwnd, L"SSM_SpanFS");
                                RemovePropW(hwnd, L"SSM_SpanTick");
                                if (!GetPropW(hwnd, L"SSM_Snapped")) {
                                    ApplyDwmCleanEdges(hwnd, false);
                                }
                            }
                        } else if (!(wp->flags & SWP_NOSIZE) && !GetPropW(hwnd, L"SSM_Snapped")) {
                            ApplyDwmCleanEdges(hwnd, false);
                        }

                        if (!(wp->flags & SWP_NOMOVE) && !IsParkedMinimizedPos(wp->x, wp->y)) {
                            int w = !(wp->flags & SWP_NOSIZE) ? wp->cx : 0;
                            if (w <= 0) {
                                RECT rc;
                                if (GetWindowRect(hwnd, &rc) && !IsParkedMinimizedRect(rc)) w = rc.right - rc.left;
                            }
                            if (w > 0 && w <= (colW + 48)) {
                                int col = XToColumn(wp->x + w / 2, full, cols);
                                SetPropW(hwnd, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
                            }
                        }
                    }
                }
            }
        }
        return lr;
    }

    if (uMsg == WM_WINDOWPOSCHANGED && lParam != 0) {
        LRESULT lr = fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
        if (GetPropW(hwnd, L"SSM_PreMinCol") != NULL || GetPropW(hwnd, L"SSM_PreMinSpanMax") != NULL) {
            LONG curStyle = GetWindowLongW(hwnd, GWL_STYLE);
            if ((curStyle & WS_MINIMIZE) == 0 && !IsIconic(hwnd)) {
                RECT curRc;
                if (GetWindowRect(hwnd, &curRc) && !IsParkedMinimizedRect(curRc) &&
                    (curRc.right - curRc.left) > 200 && (curRc.bottom - curRc.top) > 60) {
                    RemovePropW(hwnd, L"SSM_PreMinCol");
                    RemovePropW(hwnd, L"SSM_PreMinSpanMax");
                }
            }
        }
        return lr;
    }

    return fnDefSubclassProc ? fnDefSubclassProc(hwnd, uMsg, wParam, lParam) : 0;
}

static void RefreshMaximizedBounds(HWND hwnd) {
    if (!hwnd || !IsEligibleTopLevelWindow(hwnd)) return;
    if (!IsDesktopMaximizedStyle(GetWindowLongW(hwnd, GWL_STYLE))) return;
    if (!g_cfg.enabled || g_userExcluded || !g_cfg.splitMaximize) {
        ApplyDwmCleanEdges(hwnd, false);
        return;
    }
    if (GetPropW(hwnd, L"SSM_SpanMax")) {
        HMONITOR hMonS = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : NULL;
        MONITORINFOEXW fullS;
        ZeroMemory(&fullS, sizeof(fullS));
        fullS.cbSize = sizeof(fullS);
        if (hMonS && Real_GetMonitorInfoW && Real_GetMonitorInfoW(hMonS, &fullS) && GetSurroundColumns(fullS) > 1) {
            int fxS = 0, fyS = 0, wx = 0, wy = 0, ww = 0, wh = 0;
            GetWindowFramePadding(hwnd, fxS, fyS);
            ComputeFullSpanMaxBounds(hwnd, fullS, fxS, fyS, wx, wy, ww, wh);
            ApplyDwmCleanEdges(hwnd, true);
            SetWindowPos(hwnd, NULL, wx, wy, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
        return;
    }

    HMONITOR hMon = Real_MonitorFromWindow ? Real_MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : NULL;
    if (!hMon || !Real_GetMonitorInfoW) return;
    MONITORINFOEXW full;
    ZeroMemory(&full, sizeof(full));
    full.cbSize = sizeof(full);
    if (!Real_GetMonitorInfoW(hMon, &full)) return;
    int cols = GetSurroundColumns(full);
    if (cols <= 1) return;

    int col = GetColForHwnd(hwnd, full, cols);
    int fx = 0, fy = 0;
    GetWindowFramePadding(hwnd, fx, fy);
    int winX = 0, winY = 0, winW = 0, winH = 0;
    ComputeSplitMaxBounds(hwnd, full, cols, col, fx, fy, winX, winY, winW, winH);
    ApplyDwmCleanEdges(hwnd, true);
    SetWindowPos(hwnd, NULL, winX, winY, winW, winH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static void EnsureWindowSubclassed(HWND hwnd, bool refreshNow) {
    if (g_shuttingDown || !fnSetWindowSubclass || !hwnd) return;
    if (GetPropW(hwnd, L"SSM_Sub12")) {
        if (refreshNow) RefreshMaximizedBounds(hwnd);
        return;
    }
    if (!IsEligibleTopLevelWindow(hwnd)) return;
    if (GetWindowThreadProcessId(hwnd, NULL) != GetCurrentThreadId()) return;

    if (fnSetWindowSubclass(hwnd, SubclassProc, kSubclassId, 0)) {
        SetPropW(hwnd, L"SSM_Sub12", (HANDLE)1);
        if (IsWindowVisible(hwnd)) {
            SetPropW(hwnd, L"SSM_InitPos", (HANDLE)1);
        }
        RegisterSubclassedHwnd(hwnd);
        if (refreshNow) RefreshMaximizedBounds(hwnd);
    }
}

static void DetachCurrentThreadSubclasses() {
    if (!g_lockReady || !fnRemoveWindowSubclass) return;
    DWORD tid = GetCurrentThreadId();
    EnterCriticalSection(&g_lock);
    for (int i = 0; i < g_subHwndCount; ++i) {
        HWND h = g_subHwnds[i];
        if (h && IsWindow(h) && GetWindowThreadProcessId(h, NULL) == tid) {
            ApplyDwmCleanEdges(h, false);
            RemovePropW(h, L"SSM_SpanMax");
            RemovePropW(h, L"SSM_SpanFS");
            RemovePropW(h, L"SSM_SpanTick");
            RemovePropW(h, L"SSM_SpanMaxTick");
            RemovePropW(h, L"SSM_InSpanMMI");
            RemovePropW(h, L"SSM_MoveTick");
            RemovePropW(h, L"SSM_MoveCol");
            RemovePropW(h, L"SSM_PreMinCol");
            RemovePropW(h, L"SSM_PreMinSpanMax");
            fnRemoveWindowSubclass(h, SubclassProc, kSubclassId);
            RemovePropW(h, L"SSM_Sub12");
            g_subHwnds[i] = NULL;
        }
    }
    LeaveCriticalSection(&g_lock);
}

extern "C" __declspec(dllexport) LRESULT CALLBACK CallWndProcHook(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && !g_skipProcess && lParam) {
        EnsureInitialized();
        CWPSTRUCT* cwp = (CWPSTRUCT*)lParam;

        if (g_msgDetach != 0 && cwp->message == g_msgDetach) {
            InterlockedExchange(&g_shuttingDown, 1);
            DetachCurrentThreadSubclasses();
            UnpatchAllModules();
            return CallNextHookEx(NULL, nCode, wParam, lParam);
        }

        if (g_msgReload != 0 && cwp->message == g_msgReload) {
            LONG now = (LONG)RealGetTickCountRaw();
            LONG prev = g_lastReloadTick;
            if ((DWORD)(now - prev) > 30) {
                InterlockedExchange(&g_lastReloadTick, now);
                LoadConfig();
                if (!g_isExplorer) {
                    if (g_noIatVirtualMonitors == 0) {
                        EnumWindows(NotifyDisplayChangeEnumProc, (LPARAM)GetCurrentProcessId());
                    }
                } else {
                    PatchOrRestoreExplorerTaskbarIAT(!(g_cfg.enabled && g_cfg.fastTaskbar));
                }
            }
#ifdef _WIN64
            if (g_isExplorer && g_lockReady) {
                EnterCriticalSection(&g_lock);
                SyncCachedTaskbarKeyFrameDurations(g_cfg.enabled && g_cfg.fastTaskbar, false, true);
                LeaveCriticalSection(&g_lock);
            }
#endif
            if (cwp->hwnd) RefreshMaximizedBounds(cwp->hwnd);
            return CallNextHookEx(NULL, nCode, wParam, lParam);
        }

        if (g_msgAttach != 0 && cwp->message == g_msgAttach) {
            if (InterlockedCompareExchange(&g_shuttingDown, 0, 1) == 1) {
                LoadConfig();
                RepatchLoadedModulesOnReattach();
            } else if (g_isExplorer && g_cfg.enabled && g_cfg.fastTaskbar) {
                LoadConfig();
                PatchOrRestoreExplorerTaskbarIAT(false);
            }
            if (cwp->hwnd && (g_noIatVirtualMonitors == 0 || IsWindowVisible(cwp->hwnd))) {
                EnsureWindowSubclassed(cwp->hwnd, true);
            }
            return CallNextHookEx(NULL, nCode, wParam, lParam);
        }

        if (!g_shuttingDown) {
            if (g_isExplorer && g_cfg.enabled && g_cfg.fastTaskbar && g_expTaskbarViewDone == 0) {
                LONG now = (LONG)GetTickCount();
                LONG prev = g_lastExpPatchTick;
                if ((DWORD)(now - prev) > 1500) {
                    InterlockedExchange(&g_lastExpPatchTick, now);
                    PatchOrRestoreExplorerTaskbarIAT(false);
                }
            }
            if (cwp->hwnd) {
                bool allowSub = true;
                if (g_noIatVirtualMonitors != 0 && !GetPropW(cwp->hwnd, L"SSM_Sub12") && !IsWindowVisible(cwp->hwnd)) {
                    bool showingNow = (cwp->message == WM_SHOWWINDOW && cwp->wParam != FALSE) ||
                                      (cwp->message == WM_GETMINMAXINFO) ||
                                      (cwp->message == WM_WINDOWPOSCHANGING && cwp->lParam != 0 &&
                                       ((((WINDOWPOS*)cwp->lParam)->flags & SWP_SHOWWINDOW) != 0));
                    if (!showingNow) allowSub = false;
                }
                if (allowSub) {
                    EnsureWindowSubclassed(cwp->hwnd, false);
                }
            }
        }
    }
    return CallNextHookEx(NULL, nCode, wParam, lParam);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hSelf = hModule;
        DisableThreadLibraryCalls(hModule);

        wchar_t exePath[MAX_PATH];
        if (GetModuleFileNameW(NULL, exePath, MAX_PATH) > 0) {
            const wchar_t* base = wcsrchr(exePath, L'\\');
            base = base ? (base + 1) : exePath;
            wcscpy_s(g_exeBaseName, base);

            if (PathContainsCaseInsensitive(exePath, L"\\WindowsApps\\") ||
                _wcsicmp(base, L"Photos.exe") == 0 ||
                _wcsicmp(base, L"Microsoft.Photos.exe") == 0 ||
                _wcsicmp(base, L"Microsoft.Media.Player.exe") == 0 ||
                _wcsicmp(base, L"WinStore.App.exe") == 0 ||
                _wcsicmp(base, L"ApplicationFrameHost.exe") == 0 ||
                _wcsicmp(base, L"SystemSettings.exe") == 0) {
                InterlockedExchange(&g_noIatVirtualMonitors, 1);
            }

            if (_wcsicmp(base, L"explorer.exe") == 0) {
                g_isExplorer = true;
                InitializeCriticalSection(&g_lock);
                g_lockReady = true;
                return TRUE;
            }

            static const wchar_t* const kIgnoreExes[] = {
                L"dwm.exe", L"csrss.exe", L"winlogon.exe", L"LogonUI.exe",
                L"svchost.exe", L"ctfmon.exe", L"TextInputHost.exe",
                L"RuntimeBroker.exe", L"dllhost.exe", L"backgroundTaskHost.exe",
                L"conhost.exe", L"fontdrvhost.exe", L"WUDFHost.exe",
                L"spoolsv.exe", L"SearchIndexer.exe", L"audiodg.exe",
                L"SecurityHealthSystray.exe", L"SecurityHealthService.exe",
                L"Widgets.exe", L"WidgetService.exe", L"PhoneExperienceHost.exe",
                L"CrossDeviceService.exe",
                L"ShellExperienceHost.exe", L"StartMenuExperienceHost.exe",
                L"SearchHost.exe", L"ShellHost.exe", L"sihost.exe",
                L"taskhostw.exe", L"LockApp.exe", L"ScreenClippingHost.exe",
                L"SnippingTool.exe", L"NVIDIA Overlay.exe", L"NVIDIA Share.exe",
                L"nvcontainer.exe", L"wallpaper32.exe", L"wallpaper64.exe",
                L"Lively.exe", L"aster.exe", L"mutenx.exe",
                L"SurroundSplitHost64.exe", L"SurroundSplitHost32.exe",
                L"EasyAntiCheat.exe", L"EasyAntiCheat_EOS.exe",
                L"BEService.exe", L"BEClient2.exe", L"vgc.exe", L"vgtray.exe"
            };
            for (size_t i = 0; i < sizeof(kIgnoreExes) / sizeof(kIgnoreExes[0]); ++i) {
                if (_wcsicmp(base, kIgnoreExes[i]) == 0) {
                    g_skipProcess = true;
                    break;
                }
            }
        }
        if (!g_skipProcess) {
            InitializeCriticalSection(&g_lock);
            g_lockReady = true;
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        InterlockedExchange(&g_shuttingDown, 1);
        if (lpReserved == NULL && !g_skipProcess) {
            UnpatchAllModules();
            if (g_hSlideTimer) {
                CloseHandle(g_hSlideTimer);
                g_hSlideTimer = NULL;
            }
            if (g_lockReady) {
                DeleteCriticalSection(&g_lock);
                g_lockReady = false;
            }
        }
    }
    return TRUE;
}
