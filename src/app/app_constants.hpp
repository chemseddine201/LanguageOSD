#pragma once

#include "app/platform.hpp"

namespace languageosd {

inline constexpr const wchar_t* APP_NAME = L"LanguageOSD";
inline constexpr const wchar_t* OSD_CLASS = L"LanguageOSD_OSD";
inline constexpr const wchar_t* TRAY_CLASS = L"LanguageOSD_Tray";
inline constexpr const wchar_t* SETTINGS_CLASS = L"LanguageOSD_Settings";
inline constexpr const wchar_t* SWATCH_CLASS = L"LanguageOSD_Swatch";
inline constexpr const wchar_t* SLIDER_CLASS = L"LanguageOSD_Slider";
inline constexpr const wchar_t* PICKER_CLASS = L"LanguageOSD_Picker";

inline constexpr int IDI_APP_ICON = 101;

inline constexpr int TIMER_POLL = 1;
inline constexpr int TIMER_HIDE = 2;
inline constexpr int TIMER_FADE = 3;
inline constexpr int TIMER_DEBOUNCE = 4;
inline constexpr int LANGUAGE_DEBOUNCE_MS = 250;
inline constexpr int HOTKEY_ID = 1;
inline constexpr UINT WM_TRAYICON = WM_APP + 1;
inline constexpr UINT WM_APP_PICKER_CHANGED = WM_APP + 10;
inline constexpr UINT WM_APP_REFRESH_CONTROLS = WM_APP + 11;

inline constexpr int OSD_WIDTH = 360;
inline constexpr int OSD_HEIGHT = 120;
inline constexpr int FADE_STEP_MS = 16;
inline constexpr int FADE_DURATION_MS = 300;

inline constexpr const wchar_t* REG_KEY = L"Software\\LanguageOSD";

// Tray menu ids
inline constexpr int IDM_PAUSE = 1001;
inline constexpr int IDM_EXIT = 1002;
inline constexpr int IDM_SETTINGS = 1003;
inline constexpr int IDM_SHOW_NOW = 1004;
inline constexpr int IDM_DURATION_BASE = 1100;
inline constexpr int DURATION_PRESETS_MS[] = { 1000, 2000, 3000, 5000, 8000, 10000 };
inline constexpr int DURATION_PRESET_COUNT = 6;

// Control IDs (settings window)
enum : int {
    IDC_SHOWTIME_EDIT = 2001,
    IDC_SHOWTIME_SPIN,
    IDC_HOTKEY_EDIT,
    IDC_HOTKEY_SPIN,
    IDC_POLL_EDIT,
    IDC_POLL_SPIN,
    IDC_OPACITY_SLIDER,
    IDC_OPACITY_EDIT,
    IDC_FONTSIZE_EDIT,
    IDC_FONTSIZE_SPIN,
    IDC_BGCOLOR_SWATCH,
    IDC_BGCOLOR_TEXT,
    IDC_BGCOLOR_BTN,
    IDC_FGCOLOR_SWATCH,
    IDC_FGCOLOR_TEXT,
    IDC_FGCOLOR_BTN,
    IDC_PAUSE_CHK,
    IDC_POSITION_PICKER,
    IDC_APPLY_BTN,
    IDC_OK_BTN,
    IDC_CANCEL_BTN,
    IDC_RESET_BTN,
    IDC_APP_SWITCH_CHK
};

// Settings ranges
inline constexpr int SHOWTIME_MIN = 100, SHOWTIME_MAX = 60000;
inline constexpr int HOTKEYTIME_MIN = 100, HOTKEYTIME_MAX = 60000;
inline constexpr int POLL_MIN = 50, POLL_MAX = 5000;
inline constexpr int FONTSIZE_MIN = 8, FONTSIZE_MAX = 200;
inline constexpr int OPACITY_MIN = 10, OPACITY_MAX = 100;

// Location names (3x3 grid)
inline constexpr const wchar_t* LOCATION_NAMES[] = {
    L"Top-left",       L"Top-center",      L"Top-right",
    L"Middle-left",    L"Center",          L"Middle-right",
    L"Bottom-left",    L"Bottom-center",   L"Bottom-right"
};
inline constexpr int LOCATION_COUNT = 9;

// Palette
inline constexpr COLORREF CLR_WINDOW_BG = RGB(0xF3, 0xF3, 0xF3);
inline constexpr COLORREF CLR_CARD_BG = RGB(0xFF, 0xFF, 0xFF);
inline constexpr COLORREF CLR_CARD_BORDER = RGB(0xE2, 0xE2, 0xE2);
inline constexpr COLORREF CLR_TEXT = RGB(0x1F, 0x1F, 0x1F);
inline constexpr COLORREF CLR_TEXT_SECONDARY = RGB(0x6B, 0x6B, 0x6B);
inline constexpr COLORREF CLR_ACCENT = RGB(0x00, 0x67, 0xC0);

} // namespace languageosd
