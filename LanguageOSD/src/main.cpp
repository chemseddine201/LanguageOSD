// LanguageOSD - keyboard language OSD for Windows
// Foreground-window keyboard-language detection + semi-transparent OSD overlay.
// Settings panel (tray right-click): display time, location, opacity,
// font size, background/font colors, and more - with real-time preview.
#include "app/platform.hpp"
#include <windowsx.h>
#include <objidl.h>
#include <shellapi.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellscalingapi.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

#include "app/app_constants.hpp"
#include "app/settings_types.hpp"
#include "app/util.hpp"
#include "app/settings_store.hpp"
#include "app/language.hpp"
#include "app/app_state.hpp"
#include "osd/osd.hpp"
#include "ui/ui_metrics.hpp"
#include "ui/ui_theme.hpp"
#include "ui/ui_draw.hpp"
#include "ui/custom_controls.hpp"
#include "ui/settings_window.hpp"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shcore.lib")
#pragma comment(lib, "comctl32.lib")

#ifdef _MSC_VER
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

using namespace languageosd;
using namespace Gdiplus;

// ---- Globals ----

static ULONG_PTR g_gdiplusToken = 0;

// ---- Tray ----
static HICON LoadAppIcon(int cx, int cy) {
    HICON h = nullptr;
    if (SUCCEEDED(LoadIconWithScaleDown(App().hInst, MAKEINTRESOURCEW(IDI_APP_ICON), cx, cy, &h)) && h) return h;
    return (HICON)LoadImageW(App().hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
}

static bool IsDurationPreset(int ms) {
    for (int i = 0; i < DURATION_PRESET_COUNT; ++i) {
        if (DURATION_PRESETS_MS[i] == ms) return true;
    }
    return false;
}

static void CreateTrayMenu(HWND hwnd) {
    HMENU hMenu = CreatePopupMenu();
    HMENU hDur = CreatePopupMenu();
    if (!hMenu || !hDur) {
        if (hDur) DestroyMenu(hDur);
        if (hMenu) DestroyMenu(hMenu);
        return;
    }

    AppendMenuW(hMenu, MF_STRING, IDM_SHOW_NOW, L"Show current language");
    for (int i = 0; i < DURATION_PRESET_COUNT; ++i) {
        int ms = DURATION_PRESETS_MS[i];
        wchar_t label[32];
        swprintf_s(label, L"%d seconds", ms / 1000);
        UINT flags = MF_STRING;
        if (App().settings.autoDisplayMs == ms) flags |= MF_CHECKED;
        AppendMenuW(hDur, flags, IDM_DURATION_BASE + i, label);
    }
    if (!IsDurationPreset(App().settings.autoDisplayMs)) {
        wchar_t custom[64];
        swprintf_s(custom, L"Custom: %d ms", App().settings.autoDisplayMs);
        AppendMenuW(hDur, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(hDur, MF_STRING | MF_GRAYED, 0, custom);
    }
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hDur, L"Show duration");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_PAUSE, App().paused ? L"Resume detection" : L"Pause detection");
    AppendMenuW(hMenu, MF_STRING, IDM_SETTINGS, L"Settings\u2026");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"Exit");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(hMenu);
    PostMessageW(hwnd, WM_NULL, 0, 0);
}

static bool AddTrayIcon() {
    if (!App().hTray || !App().hTrayIcon) return false;
    App().nid.cbSize = sizeof(App().nid);
    App().nid.hWnd = App().hTray;
    App().nid.uID = 1;
    App().nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    App().nid.uCallbackMessage = WM_TRAYICON;
    App().nid.hIcon = App().hTrayIcon;
    lstrcpynW(App().nid.szTip, L"LanguageOSD - keyboard language overlay",
        (int)(sizeof(App().nid.szTip) / sizeof(App().nid.szTip[0])));
    return Shell_NotifyIconW(NIM_ADD, &App().nid) != FALSE;
}

static LRESULT CALLBACK TrayProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (App().msgTaskbarCreated != 0 && msg == App().msgTaskbarCreated) {
        Shell_NotifyIconW(NIM_DELETE, &App().nid);
        AddTrayIcon();
        return 0;
    }
    switch (msg) {
    case WM_TIMER:
        if (wParam == TIMER_POLL) {
            if (!App().paused && !App().settingsOpen) PollForChanges();
        } else if (wParam == TIMER_HIDE) {
            KillTimer(hwnd, TIMER_HIDE);
            StartFade();
        } else if (wParam == TIMER_FADE) {
            TickFade();
        }
        return 0;
    case WM_HOTKEY:
        if (wParam == HOTKEY_ID) ShowCurrentLanguageOSD();
        return 0;
    case WM_TRAYICON:
        if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) CreateTrayMenu(hwnd);
        else if (lParam == WM_LBUTTONDBLCLK) OpenSettings();
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDM_PAUSE) {
            App().paused = !App().paused;
        } else if (id == IDM_SETTINGS) {
            OpenSettings();
        } else if (id == IDM_EXIT) {
            PostQuitMessage(0);
        } else if (id == IDM_SHOW_NOW) {
            ShowCurrentLanguageOSD();
        } else if (id >= IDM_DURATION_BASE && id < IDM_DURATION_BASE + DURATION_PRESET_COUNT) {
            App().settings.autoDisplayMs = DURATION_PRESETS_MS[id - IDM_DURATION_BASE];
            SaveSettings(App().settings);
            if (App().hSettings) {
                App().settingsPending.autoDisplayMs = App().settings.autoDisplayMs;
                App().settingsBackup.autoDisplayMs = App().settings.autoDisplayMs;
                if (!App().updatingUi) {
                    App().updatingUi = true;
                    SetDlgItemInt(App().hSettings, IDC_SHOWTIME_EDIT, App().settings.autoDisplayMs, FALSE);
                    SendDlgItemMessageW(App().hSettings, IDC_SHOWTIME_SPIN, UDM_SETPOS32, 0, App().settings.autoDisplayMs);
                    App().updatingUi = false;
                }
            }
        }
        return 0;
    }
    case WM_DESTROY:
        if (App().hotkeyRegistered) { UnregisterHotKey(hwnd, HOTKEY_ID); App().hotkeyRegistered = false; }
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

// ---- Entry point ----
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    App().hInst = hInst;
    App().msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    GdiplusStartupInput gsi;
    GdiplusStartup(&g_gdiplusToken, &gsi, nullptr);

    LoadSettings(App().settings);
    App().paused = App().settings.pauseOnStartup;

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"LanguageOSD_SingleInstance_Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        GdiplusShutdown(g_gdiplusToken);
        return 0;
    }

    Theme().cardBrush = CreateSolidBrush(CLR_CARD_BG);
    App().hIconLarge = LoadAppIcon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    App().hIconSmall = LoadAppIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));

    WNDCLASSW wc = {};
    wc.lpfnWndProc = OsdWindowProc;
    wc.hInstance = hInst;
    wc.lpszClassName = OSD_CLASS;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    WNDCLASSW twc = {};
    twc.lpfnWndProc = TrayProc;
    twc.hInstance = hInst;
    twc.lpszClassName = TRAY_CLASS;
    twc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    twc.hIcon = App().hIconLarge;
    RegisterClassW(&twc);

    WNDCLASSEXW swc = {};
    swc.cbSize = sizeof(swc);
    swc.style = CS_HREDRAW | CS_VREDRAW;
    swc.lpfnWndProc = SettingsWindowProc;
    swc.hInstance = hInst;
    swc.lpszClassName = SETTINGS_CLASS;
    swc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    swc.hIcon = App().hIconLarge;
    swc.hIconSm = App().hIconSmall;
    RegisterClassExW(&swc);

    RegisterUiClasses();

    App().hOSD = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
        OSD_CLASS, L"", WS_POPUP,
        0, 0, OSD_WIDTH, OSD_HEIGHT, nullptr, nullptr, hInst, nullptr);
    if (!App().hOSD) { CloseHandle(mutex); GdiplusShutdown(g_gdiplusToken); return 1; }
    ApplyOSDRegion();
    RecreateOSDFont();

    App().hTray = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        TRAY_CLASS, L"", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!App().hTray) { DestroyWindow(App().hOSD); CloseHandle(mutex); GdiplusShutdown(g_gdiplusToken); return 1; }

    App().hTrayIcon = LoadAppIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    AddTrayIcon();

    App().hotkeyRegistered = RegisterHotKey(App().hTray, HOTKEY_ID,
        MOD_CONTROL | MOD_ALT, 0x4F) != FALSE;

    SetTimer(App().hTray, TIMER_POLL, (UINT)ClampInt(App().settings.pollIntervalMs, POLL_MIN, POLL_MAX), nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (App().hSettings && IsDialogMessageW(App().hSettings, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (App().hotkeyRegistered) UnregisterHotKey(App().hTray, HOTKEY_ID);
    if (App().hTray) {
        KillTimer(App().hTray, TIMER_POLL);
        KillTimer(App().hTray, TIMER_HIDE);
        KillTimer(App().hTray, TIMER_FADE);
    }
    if (App().hSettings) {
        HWND hs = App().hSettings;
        App().hSettings = nullptr;
        App().settingsOpen = false;
        DestroyWindow(hs);
    }
    if (App().hTrayIcon) { Shell_NotifyIconW(NIM_DELETE, &App().nid); DestroyIcon(App().hTrayIcon); App().hTrayIcon = nullptr; }
    if (App().hOSD) { DestroyWindow(App().hOSD); App().hOSD = nullptr; }
    if (App().hTray) { DestroyWindow(App().hTray); App().hTray = nullptr; }
    ReleaseOSDFont();
    ReleaseUiTheme();
    if (App().hIconLarge) { DestroyIcon(App().hIconLarge); App().hIconLarge = nullptr; }
    if (App().hIconSmall) { DestroyIcon(App().hIconSmall); App().hIconSmall = nullptr; }
    CloseHandle(mutex);
    GdiplusShutdown(g_gdiplusToken);
    return 0;
}
