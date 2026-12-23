#include "tray/tray.hpp"

#include <shellapi.h>
#include <commctrl.h>
#include <cstdio>

#include "app/app_constants.hpp"
#include "app/app_state.hpp"
#include "app/settings_store.hpp"
#include "app/util.hpp"
#include "osd/osd.hpp"
#include "ui/settings_window.hpp"

namespace languageosd {

HICON LoadAppIcon(int cx, int cy) {
    HICON h = nullptr;
    if (SUCCEEDED(LoadIconWithScaleDown(App().hInst, MAKEINTRESOURCEW(IDI_APP_ICON), cx, cy, &h)) && h) return h;
    return (HICON)LoadImageW(App().hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
}

bool AddTrayIcon() {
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

// ---- Tray ----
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

LRESULT CALLBACK TrayWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (App().msgTaskbarCreated != 0 && msg == App().msgTaskbarCreated) {
        Shell_NotifyIconW(NIM_DELETE, &App().nid);
        AddTrayIcon();
        return 0;
    }
    switch (msg) {
    case WM_TIMER:
        if (wParam == TIMER_POLL) {
            if (!App().paused && !App().settingsOpen) PollForChanges();
        } else if (wParam == TIMER_DEBOUNCE) {
            CommitPendingLanguageChange();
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
            CancelPendingLanguageChange();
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


} // namespace languageosd
