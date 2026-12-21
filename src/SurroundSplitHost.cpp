#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

#ifndef SHUTDOWN_NORETRY
#define SHUTDOWN_NORETRY 0x00000001
#endif

static BOOL CALLBACK BroadcastMsgEnumProc(HWND hwnd, LPARAM lParam) {
    DWORD_PTR res = 0;
    SendMessageTimeoutW(hwnd, (UINT)lParam, 0, 0, SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 60, &res);
    return TRUE;
}

#ifdef _WIN64
#define WM_TRAYICON (WM_APP + 1)

enum TrayMenuId {
    IDM_TOGGLE_ENABLE    = 1001,
    IDM_TOGGLE_MAX       = 1002,
    IDM_TOGGLE_FS        = 1003,
    IDM_TOGGLE_ZEROSPILL = 1004,
    IDM_TOGGLE_MOVEKEYS  = 1005,
    IDM_GRID_AUTO        = 1010,
    IDM_GRID_2           = 1011,
    IDM_GRID_3           = 1012,
    IDM_MOD_NONE         = 1020,
    IDM_MOD_SHIFT        = 1021,
    IDM_MOD_CTRL         = 1022,
    IDM_MOD_ALT          = 1023,
    IDM_FIX_NVSMARTMAX   = 1030,
    IDM_EDIT_CONFIG      = 1031,
    IDM_RELOAD_CONFIG    = 1032,
    IDM_HIDE_TRAY        = 1033,
    IDM_EXIT             = 1099
};

enum HotkeyId {
    HK_SPAN_FS    = 1,
    HK_MOVE_LEFT  = 2,
    HK_MOVE_RIGHT = 3
};

struct HostConfig {
    bool enabled;
    int  gridColumns;
    int  minSurroundWidth;
    bool splitMaximize;
    bool splitFullscreen;
    bool zeroSpillBorders;
    int  spanModifier;
    int  spanHotkeyModifiers;
    int  spanHotkeyVk;
    bool moveMonitorHotkeys;
    bool trayIcon;
};

static HostConfig       g_hcfg          = { true, 0, 3000, true, true, true, 1, MOD_SHIFT, VK_F11, true, true };
static wchar_t          g_dirPath[MAX_PATH] = { 0 };
static wchar_t          g_iniPath[MAX_PATH] = { 0 };
static HANDLE           g_hQuitEvent    = NULL;
static HWND             g_hTrayWnd      = NULL;
static NOTIFYICONDATAW  g_nid;
static bool             g_trayAdded     = false;
static UINT             g_msgTaskbarCreated = 0;
static UINT             g_msgReload     = 0;

static void LoadHostConfig() {
    g_hcfg.enabled             = GetPrivateProfileIntW(L"General", L"Enabled", 1, g_iniPath) != 0;
    g_hcfg.gridColumns         = GetPrivateProfileIntW(L"General", L"GridColumns", 0, g_iniPath);
    g_hcfg.minSurroundWidth    = GetPrivateProfileIntW(L"General", L"MinSurroundWidth", 3000, g_iniPath);
    if (g_hcfg.minSurroundWidth < 1600) g_hcfg.minSurroundWidth = 1600;
    g_hcfg.splitMaximize       = GetPrivateProfileIntW(L"General", L"SplitMaximize", 1, g_iniPath) != 0;
    g_hcfg.splitFullscreen     = GetPrivateProfileIntW(L"General", L"SplitFullscreen", 1, g_iniPath) != 0;
    g_hcfg.zeroSpillBorders    = GetPrivateProfileIntW(L"General", L"ZeroSpillBorders", 1, g_iniPath) != 0;
    g_hcfg.spanModifier        = GetPrivateProfileIntW(L"General", L"SpanModifier", 1, g_iniPath);
    g_hcfg.spanHotkeyModifiers = GetPrivateProfileIntW(L"General", L"SpanHotkeyModifiers", MOD_SHIFT, g_iniPath);
    g_hcfg.spanHotkeyVk        = GetPrivateProfileIntW(L"General", L"SpanHotkeyVk", VK_F11, g_iniPath);
    g_hcfg.moveMonitorHotkeys  = GetPrivateProfileIntW(L"General", L"MoveMonitorHotkeys", 1, g_iniPath) != 0;
    g_hcfg.trayIcon            = GetPrivateProfileIntW(L"General", L"TrayIcon", 1, g_iniPath) != 0;
}

static void WriteIniInt(const wchar_t* key, int val) {
    wchar_t buf[16];
    _itow_s(val, buf, 10);
    WritePrivateProfileStringW(L"General", key, buf, g_iniPath);
}

static void ApplyHotkeys() {
    UnregisterHotKey(NULL, HK_SPAN_FS);
    UnregisterHotKey(NULL, HK_MOVE_LEFT);
    UnregisterHotKey(NULL, HK_MOVE_RIGHT);

    if (g_hcfg.enabled && g_hcfg.spanHotkeyModifiers > 0 && g_hcfg.spanHotkeyVk > 0) {
        RegisterHotKey(NULL, HK_SPAN_FS, (UINT)g_hcfg.spanHotkeyModifiers | MOD_NOREPEAT, (UINT)g_hcfg.spanHotkeyVk);
    }
    if (g_hcfg.enabled && g_hcfg.moveMonitorHotkeys) {
        RegisterHotKey(NULL, HK_MOVE_LEFT,  MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_LEFT);
        RegisterHotKey(NULL, HK_MOVE_RIGHT, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_RIGHT);
    }
}

static void UpdateTrayIcon() {
    if (!g_hTrayWnd) return;
    if (g_hcfg.trayIcon) {
        wcscpy_s(g_nid.szTip, g_hcfg.enabled ? L"SurroundSplit (Active)" : L"SurroundSplit (Paused)");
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

static void ReloadAndBroadcast() {
    LoadHostConfig();
    ApplyHotkeys();
    UpdateTrayIcon();
    if (g_msgReload != 0) {
        EnumWindows(BroadcastMsgEnumProc, (LPARAM)g_msgReload);
    }
}

static int GetHostSurroundCols(const MONITORINFOEXW& full) {
    int w = full.rcMonitor.right - full.rcMonitor.left;
    int h = full.rcMonitor.bottom - full.rcMonitor.top;
    if (w < g_hcfg.minSurroundWidth || h <= 0 || w < h * 2) return 1;
    if (g_hcfg.gridColumns == 2 || g_hcfg.gridColumns == 3) return g_hcfg.gridColumns;
    return (w * 2 >= h * 9) ? 3 : 2;
}

static bool GetForegroundSurroundContext(HWND& outFg, MONITORINFOEXW& outFull, int& outCols) {
    HWND fg = GetForegroundWindow();
    if (!fg || !IsWindow(fg)) return false;
    fg = GetAncestor(fg, GA_ROOT);
    if (!fg || fg == g_hTrayWnd) return false;

    wchar_t cls[64];
    cls[0] = L'\0';
    GetClassNameW(fg, cls, 64);
    if (_wcsicmp(cls, L"Shell_TrayWnd") == 0 ||
        _wcsicmp(cls, L"SecondaryTrayWnd") == 0 ||
        _wcsicmp(cls, L"Progman") == 0 ||
        _wcsicmp(cls, L"WorkerW") == 0) {
        return false;
    }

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
            int colL = full.rcMonitor.left + col * colW;
            int colR = (col == cols - 1) ? full.rcMonitor.right : (colL + colW);
            RemovePropW(fg, L"SSM_SpanFS");
            RemovePropW(fg, L"SSM_SpanTick");
            SetWindowPos(fg, NULL, colL, full.rcMonitor.top, colR - colL, monH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return;
        } else if (w >= (colW - 16) && w <= (colW + 16)) {
            int col = (rc.left + w / 2 - full.rcMonitor.left) / colW;
            if (col < 0) col = 0;
            if (col >= cols) col = cols - 1;
            SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(col + 1));
            SetPropW(fg, L"SSM_SpanFS", (HANDLE)2);
            SetWindowPos(fg, NULL, full.rcMonitor.left, full.rcMonitor.top, monW, monH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return;
        }
    }

    if (w > 0 && w <= (colW + 32)) {
        int col = (rc.left + w / 2 - full.rcMonitor.left) / colW;
        if (col < 0) col = 0;
        if (col >= cols) col = cols - 1;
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
    int h = rc.bottom - rc.top;

    int curCol = (rc.left + w / 2 - full.rcMonitor.left) / colW;
    if (curCol < 0) curCol = 0;
    if (curCol >= cols) curCol = cols - 1;

    int nextCol = (curCol + delta + cols) % cols;
    SetPropW(fg, L"SSM_Col", (HANDLE)(ULONG_PTR)(nextCol + 1));

    int nextL = full.rcMonitor.left + nextCol * colW;
    int nextR = (nextCol == cols - 1) ? full.rcMonitor.right : (nextL + colW);
    LONG style = GetWindowLongW(fg, GWL_STYLE);

    if (style & WS_MAXIMIZE) {
        RemovePropW(fg, L"SSM_SpanMax");
        SetWindowPos(fg, NULL, nextL, rc.top, nextR - nextL, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    } else if (h >= (monH - 8) && w >= (colW - 16) && w <= (colW + 16)) {
        RemovePropW(fg, L"SSM_SpanFS");
        SetWindowPos(fg, NULL, nextL, full.rcMonitor.top, nextR - nextL, monH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    } else {
        int curL = full.rcMonitor.left + curCol * colW;
        int offsetInCol = rc.left - curL;
        int newX = nextL + offsetInCol;
        if (newX + w > nextR) newX = nextR - w;
        if (newX < nextL) newX = nextL;
        SetWindowPos(fg, NULL, newX, rc.top, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
    }
}

static void ShowTrayMenu(HWND hwnd) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    AppendMenuW(hMenu, MF_STRING | (g_hcfg.enabled ? MF_CHECKED : 0), IDM_TOGGLE_ENABLE, L"Enabled");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(hMenu, MF_STRING | (g_hcfg.splitMaximize ? MF_CHECKED : 0),    IDM_TOGGLE_MAX,       L"Single-Monitor Maximize");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.splitFullscreen ? MF_CHECKED : 0),  IDM_TOGGLE_FS,        L"Single-Monitor Fullscreen && F11");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.zeroSpillBorders ? MF_CHECKED : 0), IDM_TOGGLE_ZEROSPILL, L"Zero-Spill Seamless Borders");
    AppendMenuW(hMenu, MF_STRING | (g_hcfg.moveMonitorHotkeys ? MF_CHECKED : 0), IDM_TOGGLE_MOVEKEYS, L"Move Column Hotkeys (Ctrl+Alt+Left/Right)");

    HMENU hGrid = CreatePopupMenu();
    AppendMenuW(hGrid, MF_STRING | (g_hcfg.gridColumns == 0 ? MF_CHECKED : 0), IDM_GRID_AUTO, L"Auto-Detect (1x2 / 1x3)");
    AppendMenuW(hGrid, MF_STRING | (g_hcfg.gridColumns == 2 ? MF_CHECKED : 0), IDM_GRID_2,    L"Force 1x2 (2 Monitors)");
    AppendMenuW(hGrid, MF_STRING | (g_hcfg.gridColumns == 3 ? MF_CHECKED : 0), IDM_GRID_3,    L"Force 1x3 (3 Monitors)");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hGrid, L"Surround Grid Layout");

    HMENU hMod = CreatePopupMenu();
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 1 ? MF_CHECKED : 0), IDM_MOD_SHIFT, L"Hold Shift (Maximize / Fullscreen)");
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 2 ? MF_CHECKED : 0), IDM_MOD_CTRL,  L"Hold Ctrl (Maximize / Fullscreen)");
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 3 ? MF_CHECKED : 0), IDM_MOD_ALT,   L"Hold Alt (Maximize / Fullscreen)");
    AppendMenuW(hMod, MF_STRING | (g_hcfg.spanModifier == 0 ? MF_CHECKED : 0), IDM_MOD_NONE,  L"Disabled");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hMod, L"2-Monitor Span Modifier");

    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING | MF_GRAYED, 0, L"Span Fullscreen Toggle: Shift+F11");
    AppendMenuW(hMenu, MF_STRING, IDM_FIX_NVSMARTMAX, L"Re-Disable NVIDIA nvsmartmax (Fix Taskbar)");
    AppendMenuW(hMenu, MF_STRING, IDM_EDIT_CONFIG,    L"Edit config.ini...");
    AppendMenuW(hMenu, MF_STRING, IDM_RELOAD_CONFIG,  L"Reload config.ini");
    AppendMenuW(hMenu, MF_STRING, IDM_HIDE_TRAY,      L"Hide Tray Icon");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT,           L"Exit SurroundSplit");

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
    if (uMsg == WM_TRAYICON) {
        if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) {
            ShowTrayMenu(hwnd);
        } else if (LOWORD(lParam) == WM_LBUTTONDBLCLK) {
            WriteIniInt(L"Enabled", g_hcfg.enabled ? 0 : 1);
            ReloadAndBroadcast();
        }
        return 0;
    }
    if (uMsg == WM_COMMAND) {
        switch (LOWORD(wParam)) {
            case IDM_TOGGLE_ENABLE:    WriteIniInt(L"Enabled",            g_hcfg.enabled ? 0 : 1);            ReloadAndBroadcast(); break;
            case IDM_TOGGLE_MAX:       WriteIniInt(L"SplitMaximize",      g_hcfg.splitMaximize ? 0 : 1);      ReloadAndBroadcast(); break;
            case IDM_TOGGLE_FS:        WriteIniInt(L"SplitFullscreen",    g_hcfg.splitFullscreen ? 0 : 1);    ReloadAndBroadcast(); break;
            case IDM_TOGGLE_ZEROSPILL: WriteIniInt(L"ZeroSpillBorders",   g_hcfg.zeroSpillBorders ? 0 : 1);   ReloadAndBroadcast(); break;
            case IDM_TOGGLE_MOVEKEYS:  WriteIniInt(L"MoveMonitorHotkeys", g_hcfg.moveMonitorHotkeys ? 0 : 1); ReloadAndBroadcast(); break;
            case IDM_GRID_AUTO:        WriteIniInt(L"GridColumns", 0); ReloadAndBroadcast(); break;
            case IDM_GRID_2:           WriteIniInt(L"GridColumns", 2); ReloadAndBroadcast(); break;
            case IDM_GRID_3:           WriteIniInt(L"GridColumns", 3); ReloadAndBroadcast(); break;
            case IDM_MOD_NONE:         WriteIniInt(L"SpanModifier", 0); ReloadAndBroadcast(); break;
            case IDM_MOD_SHIFT:        WriteIniInt(L"SpanModifier", 1); ReloadAndBroadcast(); break;
            case IDM_MOD_CTRL:         WriteIniInt(L"SpanModifier", 2); ReloadAndBroadcast(); break;
            case IDM_MOD_ALT:          WriteIniInt(L"SpanModifier", 3); ReloadAndBroadcast(); break;
            case IDM_RELOAD_CONFIG:    ReloadAndBroadcast(); break;
            case IDM_HIDE_TRAY:        WriteIniInt(L"TrayIcon", 0); ReloadAndBroadcast(); break;
            case IDM_EDIT_CONFIG:
                ShellExecuteW(NULL, L"open", L"notepad.exe", g_iniPath, g_dirPath, SW_SHOWNORMAL);
                break;
            case IDM_FIX_NVSMARTMAX: {
                wchar_t ps1[MAX_PATH];
                wcscpy_s(ps1, g_dirPath);
                wcscat_s(ps1, L"SurroundSplit.ps1");
                if (GetFileAttributesW(ps1) != INVALID_FILE_ATTRIBUTES) {
                    wchar_t args[MAX_PATH + 96];
                    wcscpy_s(args, L"-NoProfile -ExecutionPolicy Bypass -File \"");
                    wcscat_s(args, ps1);
                    wcscat_s(args, L"\" -Action DisableNvSmartMax");
                    ShellExecuteW(NULL, L"runas", L"powershell.exe", args, g_dirPath, SW_SHOWNORMAL);
                }
                break;
            }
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

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    SetProcessShutdownParameters(0x100, SHUTDOWN_NORETRY);
#ifdef _WIN64
    const wchar_t* kMutexName = L"Local\\SurroundSplitHost64_Mutex";
    const wchar_t* kDllName   = L"SurroundSplit64.dll";
#else
    const wchar_t* kMutexName = L"Local\\SurroundSplitHost32_Mutex";
    const wchar_t* kDllName   = L"SurroundSplit32.dll";
#endif

    HANDLE hMutex = CreateMutexW(NULL, TRUE, kMutexName);
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    HANDLE hQuitEvent = CreateEventW(NULL, TRUE, FALSE, L"Local\\SurroundSplit_QuitEvent");
    if (!hQuitEvent) {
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

    wchar_t dllPath[MAX_PATH];
    wcscpy_s(dllPath, dirPath);
    wcscat_s(dllPath, kDllName);

    HMODULE hDll = LoadLibraryW(dllPath);
    if (!hDll) {
        CloseHandle(hQuitEvent);
        CloseHandle(hMutex);
        return 2;
    }

    HOOKPROC pCallWnd = (HOOKPROC)GetProcAddress(hDll, "CallWndProcHook");
    if (!pCallWnd) pCallWnd = (HOOKPROC)GetProcAddress(hDll, "_CallWndProcHook@12");

    if (!pCallWnd) {
        FreeLibrary(hDll);
        CloseHandle(hQuitEvent);
        CloseHandle(hMutex);
        return 3;
    }

    HHOOK hHook1 = SetWindowsHookExW(WH_CALLWNDPROC, pCallWnd, hDll, 0);

#ifdef _WIN64
    g_hQuitEvent = hQuitEvent;
    wcscpy_s(g_dirPath, dirPath);
    wcscpy_s(g_iniPath, dirPath);
    wcscat_s(g_iniPath, L"config.ini");
    g_msgReload = RegisterWindowMessageW(L"SurroundSplit_ReloadMsg");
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
    HICON hTrayIcon = ExtractIconW(hInst, L"imageres.dll", 109);
    if (!hTrayIcon || hTrayIcon == (HICON)1) hTrayIcon = LoadIconW(NULL, IDI_APPLICATION);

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
        if (CreateProcessW(host32Path, NULL, NULL, NULL, FALSE, 0, NULL, dirPath, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
#endif

    EnumWindows(BroadcastMsgEnumProc, (LPARAM)msgAttach);

    bool running = true;
    while (running) {
        DWORD wait = MsgWaitForMultipleObjects(1, &hQuitEvent, FALSE, INFINITE, QS_ALLINPUT);
        if (wait == WAIT_OBJECT_0) {
            running = false;
        } else if (wait == WAIT_OBJECT_0 + 1) {
            MSG msg;
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                    running = false;
                }
#ifdef _WIN64
                else if (msg.message == WM_HOTKEY) {
                    if (msg.wParam == HK_SPAN_FS)    HandleSpanFullscreenHotkey();
                    if (msg.wParam == HK_MOVE_LEFT)  HandleMoveColumnHotkey(-1);
                    if (msg.wParam == HK_MOVE_RIGHT) HandleMoveColumnHotkey(1);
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
    UnregisterHotKey(NULL, HK_SPAN_FS);
    UnregisterHotKey(NULL, HK_MOVE_LEFT);
    UnregisterHotKey(NULL, HK_MOVE_RIGHT);
    if (g_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_trayAdded = false;
    }
    if (g_hTrayWnd) DestroyWindow(g_hTrayWnd);
    if (hTrayIcon && hTrayIcon != LoadIconW(NULL, IDI_APPLICATION)) DestroyIcon(hTrayIcon);
#endif
    EnumWindows(BroadcastMsgEnumProc, (LPARAM)msgDetach);
    if (hHook1) UnhookWindowsHookEx(hHook1);
    DWORD_PTR res = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 50, &res);
    FreeLibrary(hDll);
    CloseHandle(hQuitEvent);
    CloseHandle(hMutex);
    return 0;
}
