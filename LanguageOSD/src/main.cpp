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
#include "tray/tray.hpp"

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
    twc.lpfnWndProc = TrayWindowProc;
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
