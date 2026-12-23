// LanguageOSD - keyboard language OSD for Windows
// Foreground-window keyboard-language detection + semi-transparent OSD overlay.
// Settings panel (tray right-click): display time, location, opacity,
// font size, background/font colors, and more - with real-time preview.
#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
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

using namespace Gdiplus;

// ---- Constants ----
static const wchar_t* APP_NAME = L"LanguageOSD";
static const wchar_t* OSD_CLASS = L"LanguageOSD_OSD";
static const wchar_t* TRAY_CLASS = L"LanguageOSD_Tray";
static const wchar_t* SETTINGS_CLASS = L"LanguageOSD_Settings";
static const wchar_t* SWATCH_CLASS = L"LanguageOSD_Swatch";
static const wchar_t* SLIDER_CLASS = L"LanguageOSD_Slider";
static const wchar_t* PICKER_CLASS = L"LanguageOSD_Picker";

static const int IDI_APP_ICON = 101;

static const int TIMER_POLL = 1;
static const int TIMER_HIDE = 2;
static const int TIMER_FADE = 3;
static const int HOTKEY_ID = 1;
static const UINT WM_TRAYICON = WM_APP + 1;
static const UINT WM_APP_PICKER_CHANGED = WM_APP + 10;
static const UINT WM_APP_REFRESH_CONTROLS = WM_APP + 11;

static const int OSD_WIDTH = 360;
static const int OSD_HEIGHT = 120;
static const int FADE_STEP_MS = 16;
static const int FADE_DURATION_MS = 300;

static const wchar_t* REG_KEY = L"Software\\LanguageOSD";

// Tray menu ids
static const int IDM_PAUSE = 1001;
static const int IDM_EXIT = 1002;
static const int IDM_SETTINGS = 1003;
static const int IDM_SHOW_NOW = 1004;
static const int IDM_DURATION_BASE = 1100;
static const int DURATION_PRESETS_MS[] = { 1000, 2000, 3000, 5000, 8000, 10000 };
static const int DURATION_PRESET_COUNT = 6;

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
    IDC_RESET_BTN
};

// Settings ranges
static const int SHOWTIME_MIN = 100, SHOWTIME_MAX = 60000;
static const int HOTKEYTIME_MIN = 100, HOTKEYTIME_MAX = 60000;
static const int POLL_MIN = 50, POLL_MAX = 5000;
static const int FONTSIZE_MIN = 8, FONTSIZE_MAX = 200;
static const int OPACITY_MIN = 10, OPACITY_MAX = 100;

// Location names (3x3 grid)
static const wchar_t* LOCATION_NAMES[] = {
    L"Top-left",       L"Top-center",      L"Top-right",
    L"Middle-left",    L"Center",          L"Middle-right",
    L"Bottom-left",    L"Bottom-center",   L"Bottom-right"
};
static const int LOCATION_COUNT = 9;

// Palette
static const COLORREF CLR_WINDOW_BG = RGB(0xF3, 0xF3, 0xF3);
static const COLORREF CLR_CARD_BG = RGB(0xFF, 0xFF, 0xFF);
static const COLORREF CLR_CARD_BORDER = RGB(0xE2, 0xE2, 0xE2);
static const COLORREF CLR_TEXT = RGB(0x1F, 0x1F, 0x1F);
static const COLORREF CLR_TEXT_SECONDARY = RGB(0x6B, 0x6B, 0x6B);
static const COLORREF CLR_ACCENT = RGB(0x00, 0x67, 0xC0);

// ---- Settings ----
struct Settings {
    int autoDisplayMs = 2000;   // auto-hide time (ms)
    int hotkeyDisplayMs = 1000; // hotkey display time (ms)
    int pollIntervalMs = 120;   // detection poll interval (ms)
    int location = 4;           // 0..8 grid location
    int opacity = 90;           // 0..100 percent
    int fontSize = 40;          // font size in pixels (logical height)
    COLORREF bgColor = RGB(0x2D, 0x2D, 0x2D);
    COLORREF fontColor = RGB(255, 255, 255);
    bool pauseOnStartup = false;
};

static Settings g_settings;
static Settings g_settingsPending; // edited live in the settings panel
static Settings g_settingsBackup;  // snapshot for Cancel

// ---- Globals ----
static HINSTANCE g_hInst = nullptr;
static HWND g_hOSD = nullptr;
static HWND g_hTray = nullptr;
static HWND g_hSettings = nullptr;
static HICON g_hTrayIcon = nullptr;
static HICON g_hIconLarge = nullptr;
static HICON g_hIconSmall = nullptr;
static NOTIFYICONDATAW g_nid = {};
static UINT g_msgTaskbarCreated = 0;
static bool g_paused = false;
static bool g_hotkeyRegistered = false;
static bool g_settingsOpen = false;
static bool g_updatingUi = false;
static HKL g_lastHKL = nullptr;
static HWND g_lastForeground = nullptr;
static std::wstring g_text;
static int g_alpha = 0;
static int g_opacityAlpha = 0;
static bool g_fading = false;
static HFONT g_osdFont = nullptr;
static HFONT g_uiFontNormal = nullptr;
static HFONT g_uiFontSemibold = nullptr;
static HFONT g_uiFontTitle = nullptr;
static HFONT g_uiFontSubtitle = nullptr;
static HFONT g_uiFontSection = nullptr;
static HFONT g_uiFontName = nullptr;
static HBRUSH g_brushCard = nullptr;
static ULONG_PTR g_gdiplusToken = 0;

static int ClampInt(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// ---- Forward declarations ----
static void PollForChanges();
static void ShowOSD(int displayMs);
static void StartFade();
static void TickFade();
static void ShowCurrentLanguageOSD();
static void OpenSettings();
static void SaveSettings();
static void ApplySettingsToOSD();
static void ShowPreviewOSD();
static void HidePreviewOSD();

// ---- Registry persistence ----
static void SaveSettings() {
    HKEY hKey;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExW(hKey, L"AutoDisplayMs", 0, REG_DWORD, (const BYTE*)&g_settings.autoDisplayMs, sizeof(DWORD));
    RegSetValueExW(hKey, L"HotkeyDisplayMs", 0, REG_DWORD, (const BYTE*)&g_settings.hotkeyDisplayMs, sizeof(DWORD));
    RegSetValueExW(hKey, L"PollIntervalMs", 0, REG_DWORD, (const BYTE*)&g_settings.pollIntervalMs, sizeof(DWORD));
    RegSetValueExW(hKey, L"Location", 0, REG_DWORD, (const BYTE*)&g_settings.location, sizeof(DWORD));
    RegSetValueExW(hKey, L"Opacity", 0, REG_DWORD, (const BYTE*)&g_settings.opacity, sizeof(DWORD));
    RegSetValueExW(hKey, L"FontSize", 0, REG_DWORD, (const BYTE*)&g_settings.fontSize, sizeof(DWORD));
    RegSetValueExW(hKey, L"BgColor", 0, REG_DWORD, (const BYTE*)&g_settings.bgColor, sizeof(DWORD));
    RegSetValueExW(hKey, L"FontColor", 0, REG_DWORD, (const BYTE*)&g_settings.fontColor, sizeof(DWORD));
    DWORD pause = g_settings.pauseOnStartup ? 1 : 0;
    RegSetValueExW(hKey, L"PauseOnStartup", 0, REG_DWORD, (const BYTE*)&pause, sizeof(DWORD));
    RegCloseKey(hKey);
}

static void LoadSettings() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return;
    auto readDword = [&](const wchar_t* name, DWORD& out, bool& found) {
        DWORD type = 0, cb = sizeof(DWORD);
        LONG res = RegQueryValueExW(hKey, name, nullptr, &type, (LPBYTE)&out, &cb);
        found = (res == ERROR_SUCCESS);
    };
    DWORD v = 0; bool found = false;
    readDword(L"AutoDisplayMs", v, found); if (found && v > 0) g_settings.autoDisplayMs = ClampInt((int)v, SHOWTIME_MIN, SHOWTIME_MAX);
    readDword(L"HotkeyDisplayMs", v, found); if (found && v > 0) g_settings.hotkeyDisplayMs = ClampInt((int)v, HOTKEYTIME_MIN, HOTKEYTIME_MAX);
    readDword(L"PollIntervalMs", v, found); if (found && v > 0) g_settings.pollIntervalMs = ClampInt((int)v, POLL_MIN, POLL_MAX);
    readDword(L"Location", v, found); if (found && v < LOCATION_COUNT) g_settings.location = (int)v;
    readDword(L"Opacity", v, found); if (found && v > 0 && v <= 100) g_settings.opacity = ClampInt((int)v, OPACITY_MIN, OPACITY_MAX);
    readDword(L"FontSize", v, found); if (found && v > 0 && v <= FONTSIZE_MAX) g_settings.fontSize = ClampInt((int)v, FONTSIZE_MIN, FONTSIZE_MAX);
    readDword(L"BgColor", v, found); if (found) g_settings.bgColor = (COLORREF)v;
    readDword(L"FontColor", v, found); if (found) g_settings.fontColor = (COLORREF)v;
    readDword(L"PauseOnStartup", v, found); if (found) g_settings.pauseOnStartup = (v != 0);
    RegCloseKey(hKey);
}

// ---- Language helpers ----
static std::wstring GetLanguageShort(LANGID lid) {
    wchar_t buf[16] = {};
    if (lid == 0) return L"??";
    if (GetLocaleInfoW(lid, LOCALE_SISO639LANGNAME, buf, 16) == 0) return L"??";
    for (auto& c : buf) if (c >= L'a' && c <= L'z') c = static_cast<wchar_t>(c - 32);
    return buf;
}

static std::wstring GetLanguageFull(LANGID lid) {
    wchar_t buf[128] = {};
    if (lid == 0) return L"Unknown";
    if (GetLocaleInfoW(lid, LOCALE_SNATIVELANGNAME, buf, 128) == 0) {
        if (GetLocaleInfoW(lid, LOCALE_SLANGUAGE, buf, 128) == 0) return L"Unknown";
    }
    return buf;
}

static std::wstring BuildText(HKL hkl) {
    if (!hkl) return L"Unknown language";
    LANGID lid = LOWORD(reinterpret_cast<UINT_PTR>(hkl));
    std::wstring code = GetLanguageShort(lid);
    std::wstring full = GetLanguageFull(lid);
    if (code == L"??" && full == L"Unknown") return L"Unknown language";
    return code + L"  " + full;
}

struct ForegroundInfo {
    HWND hwnd = nullptr;
    DWORD tid = 0;
    HKL hkl = nullptr;
};

static ForegroundInfo GetForegroundInfo() {
    ForegroundInfo info;
    info.hwnd = GetForegroundWindow();
    if (!info.hwnd) return info;
    info.tid = GetWindowThreadProcessId(info.hwnd, nullptr);
    info.hkl = GetKeyboardLayout(info.tid);
    if (!info.hkl) info.hkl = GetKeyboardLayout(0);
    return info;
}

// ---- OSD window ----
static void RecreateOSDFont() {
    if (g_osdFont) { DeleteObject(g_osdFont); g_osdFont = nullptr; }
    g_osdFont = CreateFontW(
        -g_settings.fontSize, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

static void ApplyOSDRegion() {
    if (!g_hOSD) return;
    HRGN rgn = CreateRoundRectRgn(0, 0, OSD_WIDTH + 1, OSD_HEIGHT + 1, 16, 16);
    if (rgn) SetWindowRgn(g_hOSD, rgn, TRUE);
}

static void UpdateOSDPosition() {
    if (!g_hOSD) return;
    // While the settings panel is open the overlay is a live preview and must
    // stay on the panel's monitor, even if another app currently has focus.
    HWND anchor = (g_settingsOpen && g_hSettings) ? g_hSettings : GetForegroundWindow();
    HMONITOR hm = anchor ? MonitorFromWindow(anchor, MONITOR_DEFAULTTONEAREST)
                         : MonitorFromWindow(g_hOSD, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(hm, &mi);
    const RECT& work = mi.rcWork;
    int w = OSD_WIDTH, h = OSD_HEIGHT;
    int x = work.left, y = work.top;
    switch (g_settings.location) {
    case 0: x = work.left; y = work.top; break;
    case 1: x = work.left + (work.right - work.left - w) / 2; y = work.top; break;
    case 2: x = work.right - w; y = work.top; break;
    case 3: x = work.left; y = work.top + (work.bottom - work.top - h) / 2; break;
    case 4: x = work.left + (work.right - work.left - w) / 2; y = work.top + (work.bottom - work.top - h) / 2; break;
    case 5: x = work.right - w; y = work.top + (work.bottom - work.top - h) / 2; break;
    case 6: x = work.left; y = work.bottom - h; break;
    case 7: x = work.left + (work.right - work.left - w) / 2; y = work.bottom - h; break;
    case 8: x = work.right - w; y = work.bottom - h; break;
    }
    x += 10; y += 10;
    SetWindowPos(g_hOSD, HWND_TOPMOST, x, y, w, h,
        SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

static void PaintOSD(HDC hdc) {
    RECT rc = { 0, 0, OSD_WIDTH, OSD_HEIGHT };
    HBRUSH bg = CreateSolidBrush(g_settings.bgColor);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, g_settings.fontColor);
    HFONT font = g_osdFont ? g_osdFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    HFONT old = (HFONT)SelectObject(hdc, font);
    RECT tr = { 12, 8, OSD_WIDTH - 12, OSD_HEIGHT - 8 };

    // Auto-fit oversized text into the OSD box.
    SIZE sz = {};
    GetTextExtentPoint32W(hdc, g_text.c_str(), (int)g_text.size(), &sz);
    HFONT fitFont = nullptr;
    int availW = tr.right - tr.left;
    int availH = tr.bottom - tr.top;
    if (sz.cx > availW || sz.cy > availH) {
        double scaleW = (double)availW / (double)(sz.cx > 0 ? sz.cx : 1);
        double scaleH = (double)availH / (double)(sz.cy > 0 ? sz.cy : 1);
        double k = scaleW < scaleH ? scaleW : scaleH;
        int newHeight = (int)(g_settings.fontSize * k) - 1;
        if (newHeight < 8) newHeight = 8;
        LOGFONTW lf = {};
        if (GetObjectW(font, sizeof(lf), &lf)) {
            lf.lfHeight = -newHeight;
            lf.lfWidth = 0;
            fitFont = CreateFontIndirectW(&lf);
            if (fitFont) SelectObject(hdc, fitFont);
        }
    }
    DrawTextW(hdc, g_text.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, old);
    if (fitFont) DeleteObject(fitFont);
}

static LRESULT CALLBACK OSDProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintOSD(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_ERASEBKGND:
        return 1;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static int OpacityToAlpha() {
    return ClampInt((255 * g_settings.opacity) / 100, 1, 255);
}

static void ShowOSD(int displayMs) {
    if (!g_hOSD) return;
    g_fading = false;
    g_opacityAlpha = OpacityToAlpha();
    g_alpha = g_opacityAlpha;
    SetLayeredWindowAttributes(g_hOSD, 0, (BYTE)g_alpha, LWA_ALPHA);
    UpdateOSDPosition();
    ShowWindow(g_hOSD, SW_SHOWNOACTIVATE);
    InvalidateRect(g_hOSD, nullptr, TRUE);
    if (g_hTray) {
        KillTimer(g_hTray, TIMER_HIDE);
        KillTimer(g_hTray, TIMER_FADE);
        SetTimer(g_hTray, TIMER_HIDE, (UINT)(displayMs > 0 ? displayMs : 1), nullptr);
    }
}

static void StartFade() {
    g_fading = true;
    if (g_hTray) {
        KillTimer(g_hTray, TIMER_HIDE);
        SetTimer(g_hTray, TIMER_FADE, FADE_STEP_MS, nullptr);
    }
}

static void TickFade() {
    int step = g_opacityAlpha * FADE_STEP_MS / FADE_DURATION_MS;
    if (step < 1) step = 1;
    g_alpha -= step;
    if (g_alpha <= 0) {
        g_alpha = 0;
        if (g_hTray) KillTimer(g_hTray, TIMER_FADE);
        if (g_hOSD) ShowWindow(g_hOSD, SW_HIDE);
        g_fading = false;
    } else if (g_hOSD) {
        SetLayeredWindowAttributes(g_hOSD, 0, (BYTE)g_alpha, LWA_ALPHA);
    }
}

// ---- Detection ----
static void PollForChanges() {
    if (g_settingsOpen) return;
    ForegroundInfo info = GetForegroundInfo();
    if (!info.hwnd) return;
    if (!g_lastForeground) {
        g_lastForeground = info.hwnd;
        g_lastHKL = info.hkl;
        return;
    }
    if (info.hwnd != g_lastForeground || info.hkl != g_lastHKL) {
        g_lastForeground = info.hwnd;
        g_lastHKL = info.hkl;
        g_text = BuildText(info.hkl);
        ShowOSD(g_settings.autoDisplayMs);
    }
}

static void ShowCurrentLanguageOSD() {
    ForegroundInfo info = GetForegroundInfo();
    g_lastForeground = info.hwnd;
    g_lastHKL = info.hkl;
    g_text = BuildText(info.hkl);
    ShowOSD(g_settings.hotkeyDisplayMs);
}

// ==== Settings UI ====

static const DWORD SETTINGS_WINDOW_STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
    WS_MINIMIZEBOX | WS_CLIPCHILDREN;
static const DWORD SETTINGS_WINDOW_EXSTYLE = WS_EX_APPWINDOW | WS_EX_WINDOWEDGE;
static const float SETTINGS_MAX_CLIENT_LOGICAL = 980.0f;

static void AddRoundRect(GraphicsPath& path, const RectF& r, float radius) {
    float d = radius * 2.0f;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    if (d <= 0.0f) { path.AddRectangle(r); return; }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

static RECT MakeRect(int l, int t, int r, int b) {
    RECT rc = { l, t, r, b };
    return rc;
}

struct UiMetrics {
    int dpi;
    float scale;
    int marginX, marginTop, marginBottom;
    int headerH, previewW, previewH;
    int cardPadX, cardPadY, cardTitleH, titleGap, cardGap, footerGap;
    int rowH, rowGap, chkH;
    int editW, spinW, unitW, unitGap;
    int btnW, btnH, resetW;
    int pickerW, pickerH;
    int swatchW, hexW, chooseW;
    int minClientW, minClientH;

    RECT rcHeader, rcPreview;
    RECT rcDisplay;
    RECT rcShowEdit, rcShowSpin, rcShowUnit;
    RECT rcHotkeyEdit, rcHotkeySpin, rcHotkeyUnit;
    RECT rcPollEdit, rcPollSpin, rcPollUnit;
    RECT rcPause;
    RECT rcPosition, rcPicker, rcPositionText;
    RECT rcAppearance;
    RECT rcOpacitySlider, rcOpacityEdit, rcOpacityUnit;
    RECT rcFontEdit, rcFontSpin, rcFontUnit;
    RECT rcBgSwatch, rcBgText, rcBgBtn;
    RECT rcFgSwatch, rcFgText, rcFgBtn;
    RECT rcReset, rcCancel, rcApply, rcOk;
};
static UiMetrics g_m = {};

struct SettingsUi {
    HWND lblShow = nullptr, showEdit = nullptr, showSpin = nullptr, showUnit = nullptr;
    HWND lblHotkey = nullptr, hotkeyEdit = nullptr, hotkeySpin = nullptr, hotkeyUnit = nullptr;
    HWND lblPoll = nullptr, pollEdit = nullptr, pollSpin = nullptr, pollUnit = nullptr;
    HWND pauseChk = nullptr;
    HWND picker = nullptr;
    HWND lblOpacity = nullptr, opacitySlider = nullptr, opacityEdit = nullptr, opacityUnit = nullptr;
    HWND lblFontSize = nullptr, fontSizeEdit = nullptr, fontSizeSpin = nullptr, fontSizeUnit = nullptr;
    HWND lblBg = nullptr, bgSwatch = nullptr, bgText = nullptr, bgBtn = nullptr;
    HWND lblFg = nullptr, fgSwatch = nullptr, fgText = nullptr, fgBtn = nullptr;
    HWND resetBtn = nullptr, cancelBtn = nullptr, applyBtn = nullptr, okBtn = nullptr;
};
static SettingsUi g_ui;

static void ComputeMetricsInto(UiMetrics& m, int clientW, int clientH, int dpi) {
    m = UiMetrics{};
    float s = dpi / 96.0f;
    auto S = [s](float v) { return (int)lroundf(v * s); };
    m.dpi = dpi;
    m.scale = s;
    m.marginX = S(20);
    m.marginTop = S(18);
    m.marginBottom = S(16);
    m.headerH = S(40);
    m.previewW = S(168);
    m.previewH = S(40);
    m.cardPadX = S(16);
    m.cardPadY = S(12);
    m.cardTitleH = S(16);
    m.titleGap = S(6);
    m.cardGap = S(10);
    m.footerGap = S(14);
    m.rowH = S(26);
    m.rowGap = S(8);
    m.chkH = S(22);
    m.editW = S(92);
    m.spinW = S(18);
    m.unitW = S(20);
    m.unitGap = S(4);
    m.btnW = S(84);
    m.btnH = S(30);
    m.resetW = S(128);
    m.pickerW = S(168);
    m.pickerH = S(112);
    m.swatchW = S(40);
    m.hexW = S(62);
    m.chooseW = S(76);
    m.minClientW = S(520);

    int left = m.marginX, right = clientW - m.marginX;
    if (right < left + S(200)) right = left + S(200);
    int innerL = left + m.cardPadX, innerR = right - m.cardPadX;

    m.rcHeader = MakeRect(left, m.marginTop, right, m.marginTop + m.headerH);
    m.rcPreview = MakeRect(right - m.previewW, m.marginTop, right, m.marginTop + m.previewH);

    int y = m.marginTop + m.headerH + m.cardGap;
    int titleBlock = m.cardPadY + m.cardTitleH + m.titleGap;

    // ---- Display card ----
    int displayH = titleBlock + 3 * m.rowH + 2 * m.rowGap + m.rowGap + m.chkH + m.cardPadY;
    m.rcDisplay = MakeRect(left, y, right, y + displayH);
    int cy = y + titleBlock;
    auto placeNumericRow = [&](int rowY, RECT& rcEdit, RECT& rcSpin, RECT& rcUnit) {
        rcUnit = MakeRect(innerR - m.unitW, rowY, innerR, rowY + m.rowH);
        rcEdit = MakeRect(rcUnit.left - m.unitGap - m.editW, rowY, rcUnit.left - m.unitGap, rowY + m.rowH);
        rcSpin = MakeRect(rcEdit.right - m.spinW - 1, rowY + 1, rcEdit.right - 1, rowY + m.rowH - 1);
    };
    placeNumericRow(cy, m.rcShowEdit, m.rcShowSpin, m.rcShowUnit);
    placeNumericRow(cy + m.rowH + m.rowGap, m.rcHotkeyEdit, m.rcHotkeySpin, m.rcHotkeyUnit);
    placeNumericRow(cy + 2 * (m.rowH + m.rowGap), m.rcPollEdit, m.rcPollSpin, m.rcPollUnit);
    int chkY = cy + 3 * m.rowH + 2 * m.rowGap + m.rowGap;
    m.rcPause = MakeRect(innerL, chkY, innerR, chkY + m.chkH);
    y += displayH + m.cardGap;

    // ---- Position card ----
    int posH = titleBlock + m.pickerH + m.cardPadY;
    m.rcPosition = MakeRect(left, y, right, y + posH);
    int py = y + titleBlock;
    m.rcPicker = MakeRect(innerL, py, innerL + m.pickerW, py + m.pickerH);
    m.rcPositionText = MakeRect(m.rcPicker.right + S(18), py, innerR, py + m.pickerH);
    y += posH + m.cardGap;

    // ---- Appearance card ----
    int appH = titleBlock + 4 * m.rowH + 3 * m.rowGap + m.cardPadY;
    m.rcAppearance = MakeRect(left, y, right, y + appH);
    int ay = y + titleBlock;

    int row1 = ay;
    m.rcOpacityUnit = MakeRect(innerR - m.unitW, row1, innerR, row1 + m.rowH);
    m.rcOpacityEdit = MakeRect(m.rcOpacityUnit.left - m.unitGap - S(46), row1, m.rcOpacityUnit.left - m.unitGap, row1 + m.rowH);
    m.rcOpacitySlider = MakeRect(m.rcOpacityEdit.left - S(8) - S(128), row1, m.rcOpacityEdit.left - S(8), row1 + m.rowH);

    int row2 = row1 + m.rowH + m.rowGap;
    placeNumericRow(row2, m.rcFontEdit, m.rcFontSpin, m.rcFontUnit);

    auto placeColorRow = [&](int rowY, RECT& rcSw, RECT& rcHex, RECT& rcBtn) {
        rcBtn = MakeRect(innerR - m.chooseW, rowY, innerR, rowY + m.rowH);
        rcHex = MakeRect(rcBtn.left - S(8) - m.hexW, rowY, rcBtn.left - S(8), rowY + m.rowH);
        rcSw = MakeRect(rcHex.left - S(8) - m.swatchW, rowY, rcHex.left - S(8), rowY + m.rowH);
    };
    int row3 = row2 + m.rowH + m.rowGap;
    placeColorRow(row3, m.rcBgSwatch, m.rcBgText, m.rcBgBtn);
    int row4 = row3 + m.rowH + m.rowGap;
    placeColorRow(row4, m.rcFgSwatch, m.rcFgText, m.rcFgBtn);
    y += appH;

    // ---- Footer ----
    m.minClientH = y + m.footerGap + m.btnH + m.marginBottom;
    int effectiveH = clientH > m.minClientH ? clientH : m.minClientH;
    int fy = effectiveH - m.marginBottom - m.btnH;
    m.rcOk = MakeRect(right - m.btnW, fy, right, fy + m.btnH);
    m.rcApply = MakeRect(m.rcOk.left - S(8) - m.btnW, fy, m.rcOk.left - S(8), fy + m.btnH);
    m.rcCancel = MakeRect(m.rcApply.left - S(8) - m.btnW, fy, m.rcApply.left - S(8), fy + m.btnH);
    m.rcReset = MakeRect(left, fy, left + m.resetW, fy + m.btnH);
}

static void ComputeMetricsFor(int clientW, int clientH, int dpi) {
    ComputeMetricsInto(g_m, clientW, clientH, dpi);
}

static void ComputeMinClientSize(int dpi, int& outW, int& outH) {
    float s = dpi / 96.0f;
    int cw = (int)lroundf(520.0f * s);
    UiMetrics m{};
    ComputeMetricsInto(m, cw, 0, dpi);
    outW = m.minClientW;
    outH = m.minClientH;
}

// ---- UI fonts ----
static HFONT CreatePointFont(int pointSize, int weight, int dpi) {
    LOGFONTW lf = {};
    lf.lfHeight = -MulDiv(pointSize, dpi, 72);
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfOutPrecision = OUT_DEFAULT_PRECIS;
    lf.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    lf.lfQuality = CLEARTYPE_QUALITY;
    lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    wcscpy_s(lf.lfFaceName, L"Segoe UI");
    return CreateFontIndirectW(&lf);
}

static void RecreateUIFonts(int dpi) {
    if (g_uiFontNormal) DeleteObject(g_uiFontNormal);
    if (g_uiFontSemibold) DeleteObject(g_uiFontSemibold);
    if (g_uiFontTitle) DeleteObject(g_uiFontTitle);
    if (g_uiFontSubtitle) DeleteObject(g_uiFontSubtitle);
    if (g_uiFontSection) DeleteObject(g_uiFontSection);
    if (g_uiFontName) DeleteObject(g_uiFontName);

    g_uiFontNormal = CreatePointFont(9, FW_NORMAL, dpi);
    g_uiFontSemibold = CreatePointFont(9, FW_SEMIBOLD, dpi);
    g_uiFontTitle = CreatePointFont(14, FW_SEMIBOLD, dpi);
    g_uiFontSubtitle = CreatePointFont(9, FW_NORMAL, dpi);
    g_uiFontSection = CreatePointFont(10, FW_SEMIBOLD, dpi);
    g_uiFontName = CreatePointFont(12, FW_SEMIBOLD, dpi);
}

// ---- Custom controls ----

// Color swatch button.
static LRESULT CALLBACK SwatchProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_brushCard);
        COLORREF c = (COLORREF)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        Graphics g(hdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath path;
        RectF rf(1.0f, 1.0f, (REAL)(rc.right - 2), (REAL)(rc.bottom - 2));
        AddRoundRect(path, rf, 5.0f * g_m.scale);
        SolidBrush fill(Color(255, GetRValue(c), GetGValue(c), GetBValue(c)));
        g.FillPath(&fill, &path);
        bool focused = (GetFocus() == hwnd);
        float penW = focused ? 2.0f : 1.0f;
        RectF borderRect(penW * 0.5f, penW * 0.5f, (REAL)rc.right - penW, (REAL)rc.bottom - penW);
        GraphicsPath borderPath;
        AddRoundRect(borderPath, borderRect, 5.0f * g_m.scale);
        Pen border(focused ? Color(255, 0x00, 0x67, 0xC0) : Color(255, 0xC4, 0xC4, 0xC4), penW);
        g.DrawPath(&border, &borderPath);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        SendMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(hwnd), BN_CLICKED), (LPARAM)hwnd);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_SPACE || wParam == VK_RETURN) {
            SendMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(hwnd), BN_CLICKED), (LPARAM)hwnd);
            return 0;
        }
        break;
    case WM_GETDLGCODE:
        return DLGC_BUTTON | DLGC_WANTCHARS;
    case WM_SETCURSOR:
        SetCursor(LoadCursor(nullptr, IDC_HAND));
        return TRUE;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Custom opacity slider (0..100).
static HWND g_sliderCapture = nullptr;

static int SliderThumbRadius(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int r = (int)lroundf(8.0f * g_m.scale);
    if (r * 2 > rc.bottom - 2) r = (rc.bottom - 2) / 2;
    if (r < 4) r = 4;
    return r;
}

static void SliderSetFromX(HWND hwnd, int x) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int r = SliderThumbRadius(hwnd);
    int minX = r, maxX = rc.right - r;
    float t = 0.0f;
    if (maxX > minX) t = (float)(x - minX) / (float)(maxX - minX);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    int value = (int)lroundf(t * 100.0f);
    int old = (int)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (value != old) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, value);
        InvalidateRect(hwnd, nullptr, FALSE);
        SendMessageW(GetParent(hwnd), WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, value), (LPARAM)hwnd);
    }
}

static void SliderStep(HWND hwnd, int delta) {
    int old = (int)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    int value = ClampInt(old + delta, 0, 100);
    if (value != old) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, value);
        InvalidateRect(hwnd, nullptr, FALSE);
        SendMessageW(GetParent(hwnd), WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, value), (LPARAM)hwnd);
    }
}

static LRESULT CALLBACK SliderProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_brushCard);
        int w = rc.right, h = rc.bottom;
        float s = g_m.scale;
        int value = ClampInt((int)GetWindowLongPtrW(hwnd, GWLP_USERDATA), 0, 100);
        Graphics g(hdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);

        int trackH = (int)lroundf(4.0f * s);
        if (trackH < 2) trackH = 2;
        int thumbR = SliderThumbRadius(hwnd);
        float cy = h / 2.0f;
        float trackX0 = (float)thumbR;
        float trackX1 = (float)(w - thumbR);
        if (trackX1 < trackX0) trackX1 = trackX0;

        RectF track(trackX0, cy - trackH / 2.0f, trackX1 - trackX0, (REAL)trackH);
        GraphicsPath pTrack;
        AddRoundRect(pTrack, track, trackH / 2.0f);
        SolidBrush trackBrush(Color(255, 0xE2, 0xE2, 0xE2));
        g.FillPath(&trackBrush, &pTrack);

        float thumbX = trackX0 + (trackX1 - trackX0) * (value / 100.0f);
        float fillW = thumbX - trackX0;
        if (fillW > 0.5f) {
            RectF fill(trackX0, cy - trackH / 2.0f, fillW, (REAL)trackH);
            GraphicsPath pFill;
            AddRoundRect(pFill, fill, trackH / 2.0f);
            SolidBrush fillBrush(Color(255, 0x00, 0x67, 0xC0));
            g.FillPath(&fillBrush, &pFill);
        }

        bool focused = (GetFocus() == hwnd);
        RectF thumb(thumbX - (REAL)thumbR, cy - (REAL)thumbR, (REAL)thumbR * 2.0f, (REAL)thumbR * 2.0f);
        SolidBrush thumbFill(Color(255, 255, 255, 255));
        g.FillEllipse(&thumbFill, thumb);
        Pen thumbPen(Color(255, 0x00, 0x67, 0xC0), focused ? 2.5f * s : 2.0f * s);
        g.DrawEllipse(&thumbPen, thumb);

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        g_sliderCapture = hwnd;
        SetCapture(hwnd);
        SliderSetFromX(hwnd, GET_X_LPARAM(lParam));
        return 0;
    case WM_MOUSEMOVE:
        if (g_sliderCapture == hwnd) SliderSetFromX(hwnd, GET_X_LPARAM(lParam));
        return 0;
    case WM_LBUTTONUP:
        if (g_sliderCapture == hwnd) {
            SliderSetFromX(hwnd, GET_X_LPARAM(lParam));
            g_sliderCapture = nullptr;
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (g_sliderCapture == hwnd) g_sliderCapture = nullptr;
        return 0;
    case WM_KEYDOWN:
        switch (wParam) {
        case VK_LEFT: case VK_DOWN: SliderStep(hwnd, -1); return 0;
        case VK_RIGHT: case VK_UP: SliderStep(hwnd, 1); return 0;
        case VK_PRIOR: SliderStep(hwnd, 10); return 0;
        case VK_NEXT: SliderStep(hwnd, -10); return 0;
        case VK_HOME: SliderStep(hwnd, -100); return 0;
        case VK_END: SliderStep(hwnd, 100); return 0;
        }
        break;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Custom 3x3 position picker.
static int g_pickerHover = -1;

static void PickerGeometry(HWND hwnd, float& pad, float& gap, float& cw, float& ch) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    pad = 10.0f * g_m.scale;
    gap = 6.0f * g_m.scale;
    cw = ((float)rc.right - 2.0f * pad - 2.0f * gap) / 3.0f;
    ch = ((float)rc.bottom - 2.0f * pad - 2.0f * gap) / 3.0f;
}

static int PickerHitTest(HWND hwnd, int x, int y) {
    float pad, gap, cw, ch;
    PickerGeometry(hwnd, pad, gap, cw, ch);
    for (int i = 0; i < 9; ++i) {
        int col = i % 3, row = i / 3;
        float cx = pad + col * (cw + gap);
        float cy = pad + row * (ch + gap);
        if (x >= cx && x <= cx + cw && y >= cy && y <= cy + ch) return i;
    }
    return -1;
}

static void PickerSetSelection(HWND hwnd, int idx) {
    idx = ClampInt(idx, 0, LOCATION_COUNT - 1);
    int old = (int)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (idx != old) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, idx);
        InvalidateRect(hwnd, nullptr, FALSE);
        SendMessageW(GetParent(hwnd), WM_APP_PICKER_CHANGED, (WPARAM)GetDlgCtrlID(hwnd), 0);
    }
}

static LRESULT CALLBACK PickerProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_brushCard);
        float s = g_m.scale;
        int selected = (int)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        float pad, gap, cw, ch;
        PickerGeometry(hwnd, pad, gap, cw, ch);

        Graphics g(hdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);

        RectF frame(1.0f, 1.0f, (REAL)rc.right - 2.0f, (REAL)rc.bottom - 2.0f);
        GraphicsPath fp;
        AddRoundRect(fp, frame, 12.0f * s);
        SolidBrush frameFill(Color(255, 0xF7, 0xF7, 0xF7));
        g.FillPath(&frameFill, &fp);
        bool focused = (GetFocus() == hwnd);
        Pen framePen(focused ? Color(255, 0x00, 0x67, 0xC0) : Color(255, 0xD6, 0xD6, 0xD6), focused ? 2.0f : 1.0f);
        g.DrawPath(&framePen, &fp);

        for (int i = 0; i < 9; ++i) {
            int col = i % 3, row = i / 3;
            float cx = pad + col * (cw + gap);
            float cy = pad + row * (ch + gap);
            RectF cell(cx, cy, cw, ch);
            GraphicsPath cp;
            AddRoundRect(cp, cell, 5.0f * s);
            Color fillCol;
            if (i == selected) fillCol = Color(255, 0x00, 0x67, 0xC0);
            else if (i == g_pickerHover) fillCol = Color(255, 0xDD, 0xE7, 0xF3);
            else fillCol = Color(255, 0xEC, 0xEC, 0xEC);
            SolidBrush cb(fillCol);
            g.FillPath(&cb, &cp);

            float bw = cw * 0.42f;
            float bh = 3.0f * s;
            if (bh < 2.0f) bh = 2.0f;
            RectF bar(cx + (cw - bw) / 2.0f, cy + (ch - bh) / 2.0f, bw, bh);
            GraphicsPath bp;
            AddRoundRect(bp, bar, bh / 2.0f);
            SolidBrush bb(i == selected ? Color(255, 255, 255, 255) : Color(255, 0xBF, 0xBF, 0xBF));
            g.FillPath(&bb, &bp);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        int idx = PickerHitTest(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (idx != g_pickerHover) {
            g_pickerHover = idx;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_pickerHover != -1) {
            g_pickerHover = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        int idx = PickerHitTest(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (idx >= 0) PickerSetSelection(hwnd, idx);
        return 0;
    }
    case WM_KEYDOWN: {
        int cur = ClampInt((int)GetWindowLongPtrW(hwnd, GWLP_USERDATA), 0, LOCATION_COUNT - 1);
        int next = cur;
        if (wParam == VK_LEFT) { int col = cur % 3; if (col > 0) next = cur - 1; }
        else if (wParam == VK_RIGHT) { int col = cur % 3; if (col < 2) next = cur + 1; }
        else if (wParam == VK_UP) { if (cur >= 3) next = cur - 3; }
        else if (wParam == VK_DOWN) { if (cur < 6) next = cur + 3; }
        else if (wParam == VK_HOME) next = 0;
        else if (wParam == VK_END) next = 8;
        else break;
        PickerSetSelection(hwnd, next);
        return 0;
    }
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void RegisterUiClasses() {
    auto reg = [](const wchar_t* name, WNDPROC proc) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = proc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = name;
        RegisterClassW(&wc);
    };
    reg(SWATCH_CLASS, SwatchProc);
    reg(SLIDER_CLASS, SliderProc);
    reg(PICKER_CLASS, PickerProc);
}

static std::wstring FormatHexColor(COLORREF c) {
    wchar_t buf[16];
    swprintf_s(buf, L"#%02X%02X%02X", (unsigned)GetRValue(c), (unsigned)GetGValue(c), (unsigned)GetBValue(c));
    return buf;
}

static void ApplyUiFonts(HWND hwnd) {
    if (!hwnd) return;
    EnumChildWindows(hwnd, [](HWND child, LPARAM) -> BOOL {
        wchar_t name[64] = {};
        GetClassNameW(child, name, 64);
        if (wcscmp(name, SWATCH_CLASS) != 0 && wcscmp(name, SLIDER_CLASS) != 0 && wcscmp(name, PICKER_CLASS) != 0) {
            SendMessageW(child, WM_SETFONT, (WPARAM)g_uiFontNormal, FALSE);
        }
        return TRUE;
    }, 0);
    if (g_ui.okBtn) SendMessageW(g_ui.okBtn, WM_SETFONT, (WPARAM)g_uiFontSemibold, TRUE);
}

static HWND MakeLabel(HWND parent, const wchar_t* text, int id, bool secondary) {
    HWND h = CreateWindowExW(0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    if (h) {
        SendMessageW(h, WM_SETFONT, (WPARAM)g_uiFontNormal, FALSE);
        if (secondary) SetWindowLongPtrW(h, GWLP_USERDATA, 1);
    }
    return h;
}

static HWND MakeEdit(HWND parent, int id, bool withSpin) {
    HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    if (h) {
        SendMessageW(h, WM_SETFONT, (WPARAM)g_uiFontNormal, FALSE);
        int leftMargin = (int)lroundf(6.0f * g_m.scale);
        int rightMargin = withSpin ? g_m.spinW + (int)lroundf(4.0f * g_m.scale) : leftMargin;
        SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(leftMargin, rightMargin));
    }
    return h;
}

static HWND MakeSpin(HWND parent, int id, HWND buddy, int minV, int maxV) {
    HWND h = CreateWindowExW(0, L"msctls_updown32", L"",
        WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS | UDS_HOTTRACK,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    if (h) {
        SendMessageW(h, UDM_SETBUDDY, (WPARAM)buddy, 0);
        SendMessageW(h, UDM_SETRANGE32, (WPARAM)minV, (LPARAM)maxV);
    }
    return h;
}

static HWND MakeButton(HWND parent, int id, const wchar_t* text, bool isDefault) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | (isDefault ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
    HWND h = CreateWindowExW(0, L"BUTTON", text, style, 0, 0, 10, 10, parent,
        (HMENU)(INT_PTR)id, g_hInst, nullptr);
    if (h) SendMessageW(h, WM_SETFONT, (WPARAM)g_uiFontNormal, FALSE);
    return h;
}

static HWND MakeSwatch(HWND parent, int id) {
    return CreateWindowExW(0, SWATCH_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
}

static void PositionSettingsControls();

// Keeps edit text clear of the up-down buttons (margins can be reset by the spinner).
static void ApplyEditMargins() {
    int left = (int)lroundf(6.0f * g_m.scale);
    int spinRight = g_m.spinW + (int)lroundf(4.0f * g_m.scale);
    auto set = [&](HWND h, bool withSpin) {
        if (h) SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
            MAKELPARAM(left, withSpin ? spinRight : left));
    };
    set(g_ui.showEdit, true);
    set(g_ui.hotkeyEdit, true);
    set(g_ui.pollEdit, true);
    set(g_ui.fontSizeEdit, true);
    set(g_ui.opacityEdit, false);
}

static void CreateSettingsControls(HWND hwnd) {
    g_ui = SettingsUi();
    g_sliderCapture = nullptr;
    g_pickerHover = -1;

    // Display card
    g_ui.lblShow = MakeLabel(hwnd, L"Show after window switch", 0, false);
    g_ui.showEdit = MakeEdit(hwnd, IDC_SHOWTIME_EDIT, true);
    g_ui.showSpin = MakeSpin(hwnd, IDC_SHOWTIME_SPIN, g_ui.showEdit, SHOWTIME_MIN, SHOWTIME_MAX);
    g_ui.showUnit = MakeLabel(hwnd, L"ms", 0, true);

    g_ui.lblHotkey = MakeLabel(hwnd, L"Show after hotkey", 0, false);
    g_ui.hotkeyEdit = MakeEdit(hwnd, IDC_HOTKEY_EDIT, true);
    g_ui.hotkeySpin = MakeSpin(hwnd, IDC_HOTKEY_SPIN, g_ui.hotkeyEdit, HOTKEYTIME_MIN, HOTKEYTIME_MAX);
    g_ui.hotkeyUnit = MakeLabel(hwnd, L"ms", 0, true);

    g_ui.lblPoll = MakeLabel(hwnd, L"Detection interval", 0, false);
    g_ui.pollEdit = MakeEdit(hwnd, IDC_POLL_EDIT, true);
    g_ui.pollSpin = MakeSpin(hwnd, IDC_POLL_SPIN, g_ui.pollEdit, POLL_MIN, POLL_MAX);
    g_ui.pollUnit = MakeLabel(hwnd, L"ms", 0, true);

    g_ui.pauseChk = CreateWindowExW(0, L"BUTTON", L"Start paused (resume from the tray menu)",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_PAUSE_CHK, g_hInst, nullptr);
    if (g_ui.pauseChk) SendMessageW(g_ui.pauseChk, WM_SETFONT, (WPARAM)g_uiFontNormal, FALSE);

    // Position card
    g_ui.picker = CreateWindowExW(0, PICKER_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_POSITION_PICKER, g_hInst, nullptr);

    // Appearance card
    g_ui.lblOpacity = MakeLabel(hwnd, L"Opacity", 0, false);
    g_ui.opacitySlider = CreateWindowExW(0, SLIDER_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_OPACITY_SLIDER, g_hInst, nullptr);
    g_ui.opacityEdit = MakeEdit(hwnd, IDC_OPACITY_EDIT, false);
    g_ui.opacityUnit = MakeLabel(hwnd, L"%", 0, true);

    g_ui.lblFontSize = MakeLabel(hwnd, L"Font size", 0, false);
    g_ui.fontSizeEdit = MakeEdit(hwnd, IDC_FONTSIZE_EDIT, true);
    g_ui.fontSizeSpin = MakeSpin(hwnd, IDC_FONTSIZE_SPIN, g_ui.fontSizeEdit, FONTSIZE_MIN, FONTSIZE_MAX);
    g_ui.fontSizeUnit = MakeLabel(hwnd, L"px", 0, true);

    g_ui.lblBg = MakeLabel(hwnd, L"Background color", 0, false);
    g_ui.bgSwatch = MakeSwatch(hwnd, IDC_BGCOLOR_SWATCH);
    g_ui.bgText = MakeLabel(hwnd, L"#2D2D2D", IDC_BGCOLOR_TEXT, true);
    g_ui.bgBtn = MakeButton(hwnd, IDC_BGCOLOR_BTN, L"Choose\u2026", false);

    g_ui.lblFg = MakeLabel(hwnd, L"Text color", 0, false);
    g_ui.fgSwatch = MakeSwatch(hwnd, IDC_FGCOLOR_SWATCH);
    g_ui.fgText = MakeLabel(hwnd, L"#FFFFFF", IDC_FGCOLOR_TEXT, true);
    g_ui.fgBtn = MakeButton(hwnd, IDC_FGCOLOR_BTN, L"Choose\u2026", false);

    // Footer
    g_ui.resetBtn = MakeButton(hwnd, IDC_RESET_BTN, L"Reset to defaults", false);
    g_ui.cancelBtn = MakeButton(hwnd, IDC_CANCEL_BTN, L"Cancel", false);
    g_ui.applyBtn = MakeButton(hwnd, IDC_APPLY_BTN, L"Apply", false);
    g_ui.okBtn = MakeButton(hwnd, IDC_OK_BTN, L"OK", true);

    PositionSettingsControls();
    ApplyUiFonts(hwnd);
}

static void PositionSettingsControls() {
    if (!g_hSettings) return;
    float s = g_m.scale;
    int gap = (int)lroundf(8.0f * s);
    int innerL = g_m.marginX + g_m.cardPadX;

    auto put = [](HWND h, const RECT& rc) {
        if (h) SetWindowPos(h, nullptr, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
    };
    auto putLabel = [&](HWND h, const RECT& rowCtrl) {
        if (!h) return;
        SetWindowPos(h, nullptr, innerL, rowCtrl.top, rowCtrl.left - gap - innerL, rowCtrl.bottom - rowCtrl.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
    };

    putLabel(g_ui.lblShow, g_m.rcShowEdit);
    put(g_ui.showEdit, g_m.rcShowEdit);
    put(g_ui.showSpin, g_m.rcShowSpin);
    put(g_ui.showUnit, g_m.rcShowUnit);

    putLabel(g_ui.lblHotkey, g_m.rcHotkeyEdit);
    put(g_ui.hotkeyEdit, g_m.rcHotkeyEdit);
    put(g_ui.hotkeySpin, g_m.rcHotkeySpin);
    put(g_ui.hotkeyUnit, g_m.rcHotkeyUnit);

    putLabel(g_ui.lblPoll, g_m.rcPollEdit);
    put(g_ui.pollEdit, g_m.rcPollEdit);
    put(g_ui.pollSpin, g_m.rcPollSpin);
    put(g_ui.pollUnit, g_m.rcPollUnit);

    put(g_ui.pauseChk, g_m.rcPause);
    put(g_ui.picker, g_m.rcPicker);

    putLabel(g_ui.lblOpacity, g_m.rcOpacitySlider);
    put(g_ui.opacitySlider, g_m.rcOpacitySlider);
    put(g_ui.opacityEdit, g_m.rcOpacityEdit);
    put(g_ui.opacityUnit, g_m.rcOpacityUnit);

    putLabel(g_ui.lblFontSize, g_m.rcFontEdit);
    put(g_ui.fontSizeEdit, g_m.rcFontEdit);
    put(g_ui.fontSizeSpin, g_m.rcFontSpin);
    put(g_ui.fontSizeUnit, g_m.rcFontUnit);

    putLabel(g_ui.lblBg, g_m.rcBgSwatch);
    put(g_ui.bgSwatch, g_m.rcBgSwatch);
    put(g_ui.bgText, g_m.rcBgText);
    put(g_ui.bgBtn, g_m.rcBgBtn);

    putLabel(g_ui.lblFg, g_m.rcFgSwatch);
    put(g_ui.fgSwatch, g_m.rcFgSwatch);
    put(g_ui.fgText, g_m.rcFgText);
    put(g_ui.fgBtn, g_m.rcFgBtn);

    put(g_ui.resetBtn, g_m.rcReset);
    put(g_ui.cancelBtn, g_m.rcCancel);
    put(g_ui.applyBtn, g_m.rcApply);
    put(g_ui.okBtn, g_m.rcOk);
    ApplyEditMargins();
}

// ---- Painting ----
static void DrawCardShape(Graphics& g, const RECT& rc, float radius) {
    RectF r((REAL)rc.left + 0.5f, (REAL)rc.top + 0.5f,
        (REAL)(rc.right - rc.left) - 1.0f, (REAL)(rc.bottom - rc.top) - 1.0f);
    GraphicsPath path;
    AddRoundRect(path, r, radius);
    SolidBrush fill(Color(255, 255, 255, 255));
    g.FillPath(&fill, &path);
    Pen border(Color(255, 0xE2, 0xE2, 0xE2), 1.0f);
    g.DrawPath(&border, &path);
}

static void DrawPreviewBox(Graphics& g) {
    float s = g_m.scale;
    RECT rc = g_m.rcPreview;
    RectF pr((REAL)rc.left, (REAL)rc.top, (REAL)(rc.right - rc.left), (REAL)(rc.bottom - rc.top));
    GraphicsPath path;
    AddRoundRect(path, pr, 8.0f * s);

    int alpha = ClampInt((255 * g_settingsPending.opacity) / 100, 0, 255);
    SolidBrush bg(Color((BYTE)alpha, GetRValue(g_settingsPending.bgColor),
        GetGValue(g_settingsPending.bgColor), GetBValue(g_settingsPending.bgColor)));
    g.FillPath(&bg, &path);
    Pen border(Color(255, 0xD5, 0xD5, 0xD5), 1.0f);
    g.DrawPath(&border, &path);

    float px = (float)g_settingsPending.fontSize * 0.5f;
    if (px < 9.0f) px = 9.0f;
    if (px > 22.0f) px = 22.0f;
    px *= s;

    FontFamily family(L"Segoe UI");
    Font font(&family, px, FontStyleBold, UnitPixel);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush tb(Color((BYTE)alpha, GetRValue(g_settingsPending.fontColor),
        GetGValue(g_settingsPending.fontColor), GetBValue(g_settingsPending.fontColor)));
    g.DrawString(L"EN  English", -1, &font, pr, &fmt, &tb);
}

static void PaintSettings(HDC hdc, HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    HBRUSH bg = CreateSolidBrush(CLR_WINDOW_BG);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    float s = g_m.scale;
    {
        Graphics g(hdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawCardShape(g, g_m.rcDisplay, 8.0f * s);
        DrawCardShape(g, g_m.rcPosition, 8.0f * s);
        DrawCardShape(g, g_m.rcAppearance, 8.0f * s);
        DrawPreviewBox(g);
    }

    SetBkMode(hdc, TRANSPARENT);
    int gap = (int)lroundf(8.0f * s);

    // Header
    HFONT oldFont = (HFONT)SelectObject(hdc, g_uiFontTitle);
    SetTextColor(hdc, CLR_TEXT);
    RECT tr = MakeRect(g_m.marginX, g_m.marginTop, g_m.rcPreview.left - gap, g_m.marginTop + (int)lroundf(24.0f * s));
    DrawTextW(hdc, L"LanguageOSD Settings", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(hdc, g_uiFontSubtitle);
    SetTextColor(hdc, CLR_TEXT_SECONDARY);
    RECT sr = MakeRect(g_m.marginX, g_m.marginTop + (int)lroundf(23.0f * s),
        g_m.rcPreview.left - gap, g_m.marginTop + (int)lroundf(40.0f * s));
    DrawTextW(hdc, L"Keyboard language overlay", -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // Card titles
    SelectObject(hdc, g_uiFontSection);
    SetTextColor(hdc, CLR_TEXT);
    auto cardTitle = [&](const RECT& card, const wchar_t* text) {
        RECT r = MakeRect(card.left + g_m.cardPadX, card.top + g_m.cardPadY,
            card.right - g_m.cardPadX, card.top + g_m.cardPadY + g_m.cardTitleH);
        DrawTextW(hdc, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };
    cardTitle(g_m.rcDisplay, L"Display");
    cardTitle(g_m.rcPosition, L"Position");
    cardTitle(g_m.rcAppearance, L"Appearance");

    // Selected position text
    int loc = ClampInt(g_settingsPending.location, 0, LOCATION_COUNT - 1);
    RECT pr = g_m.rcPositionText;
    RECT cap = MakeRect(pr.left, pr.top, pr.right, pr.top + (int)lroundf(16.0f * s));
    SelectObject(hdc, g_uiFontSubtitle);
    SetTextColor(hdc, CLR_TEXT_SECONDARY);
    DrawTextW(hdc, L"SELECTED POSITION", -1, &cap, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT nr = MakeRect(pr.left, pr.top + (int)lroundf(19.0f * s), pr.right, pr.top + (int)lroundf(42.0f * s));
    SelectObject(hdc, g_uiFontName);
    SetTextColor(hdc, CLR_TEXT);
    DrawTextW(hdc, LOCATION_NAMES[loc], -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT hr = MakeRect(pr.left, pr.top + (int)lroundf(48.0f * s), pr.right, pr.bottom);
    SelectObject(hdc, g_uiFontSubtitle);
    SetTextColor(hdc, CLR_TEXT_SECONDARY);
    DrawTextW(hdc, L"Click a cell or use the arrow keys to move the overlay on screen.", -1, &hr,
        DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

    SelectObject(hdc, oldFont);
}

// ---- Live apply / preview ----
static void ApplySettingsToOSD() {
    RecreateOSDFont();
    if (g_hOSD) {
        g_opacityAlpha = OpacityToAlpha();
        if (!g_fading && IsWindowVisible(g_hOSD)) {
            g_alpha = g_opacityAlpha;
            SetLayeredWindowAttributes(g_hOSD, 0, (BYTE)g_alpha, LWA_ALPHA);
        }
        UpdateOSDPosition();
        InvalidateRect(g_hOSD, nullptr, TRUE);
    }
    if (g_hTray) {
        KillTimer(g_hTray, TIMER_POLL);
        SetTimer(g_hTray, TIMER_POLL, (UINT)ClampInt(g_settings.pollIntervalMs, POLL_MIN, POLL_MAX), nullptr);
    }
}

static void ShowPreviewOSD() {
    if (!g_hOSD) return;
    if (g_hTray) {
        KillTimer(g_hTray, TIMER_HIDE);
        KillTimer(g_hTray, TIMER_FADE);
    }
    g_fading = false;
    g_text = L"EN  English";
    g_opacityAlpha = OpacityToAlpha();
    g_alpha = g_opacityAlpha;
    SetLayeredWindowAttributes(g_hOSD, 0, (BYTE)g_alpha, LWA_ALPHA);
    UpdateOSDPosition();
    ShowWindow(g_hOSD, SW_SHOWNOACTIVATE);
    InvalidateRect(g_hOSD, nullptr, TRUE);
}

static void HidePreviewOSD() {
    if (g_hTray) {
        KillTimer(g_hTray, TIMER_HIDE);
        KillTimer(g_hTray, TIMER_FADE);
    }
    g_fading = false;
    if (g_hOSD) ShowWindow(g_hOSD, SW_HIDE);
}

static void ApplyPendingPreview() {
    g_settings = g_settingsPending;
    g_settings.autoDisplayMs = ClampInt(g_settings.autoDisplayMs, SHOWTIME_MIN, SHOWTIME_MAX);
    g_settings.hotkeyDisplayMs = ClampInt(g_settings.hotkeyDisplayMs, HOTKEYTIME_MIN, HOTKEYTIME_MAX);
    g_settings.pollIntervalMs = ClampInt(g_settings.pollIntervalMs, POLL_MIN, POLL_MAX);
    g_settings.location = ClampInt(g_settings.location, 0, LOCATION_COUNT - 1);
    g_settings.opacity = ClampInt(g_settings.opacity, OPACITY_MIN, OPACITY_MAX);
    g_settings.fontSize = ClampInt(g_settings.fontSize, FONTSIZE_MIN, FONTSIZE_MAX);

    ApplySettingsToOSD();
    if (g_hSettings) {
        InvalidateRect(g_hSettings, &g_m.rcHeader, FALSE);
        InvalidateRect(g_hSettings, &g_m.rcPreview, FALSE);
        InvalidateRect(g_hSettings, &g_m.rcPositionText, FALSE);
    }
    if (g_settingsOpen) ShowPreviewOSD();
}

static void LoadSettingsIntoControls(HWND hwnd) {
    if (!hwnd) return;
    bool prev = g_updatingUi;
    g_updatingUi = true;

    SetDlgItemInt(hwnd, IDC_SHOWTIME_EDIT, g_settingsPending.autoDisplayMs, FALSE);
    SendDlgItemMessageW(hwnd, IDC_SHOWTIME_SPIN, UDM_SETPOS32, 0, g_settingsPending.autoDisplayMs);
    SetDlgItemInt(hwnd, IDC_HOTKEY_EDIT, g_settingsPending.hotkeyDisplayMs, FALSE);
    SendDlgItemMessageW(hwnd, IDC_HOTKEY_SPIN, UDM_SETPOS32, 0, g_settingsPending.hotkeyDisplayMs);
    SetDlgItemInt(hwnd, IDC_POLL_EDIT, g_settingsPending.pollIntervalMs, FALSE);
    SendDlgItemMessageW(hwnd, IDC_POLL_SPIN, UDM_SETPOS32, 0, g_settingsPending.pollIntervalMs);
    SetDlgItemInt(hwnd, IDC_FONTSIZE_EDIT, g_settingsPending.fontSize, FALSE);
    SendDlgItemMessageW(hwnd, IDC_FONTSIZE_SPIN, UDM_SETPOS32, 0, g_settingsPending.fontSize);

    SetDlgItemInt(hwnd, IDC_OPACITY_EDIT, g_settingsPending.opacity, FALSE);
    if (g_ui.opacitySlider) {
        SetWindowLongPtrW(g_ui.opacitySlider, GWLP_USERDATA, g_settingsPending.opacity);
        InvalidateRect(g_ui.opacitySlider, nullptr, FALSE);
    }
    if (g_ui.picker) {
        SetWindowLongPtrW(g_ui.picker, GWLP_USERDATA, g_settingsPending.location);
        InvalidateRect(g_ui.picker, nullptr, FALSE);
    }
    if (g_ui.bgSwatch) {
        SetWindowLongPtrW(g_ui.bgSwatch, GWLP_USERDATA, (LONG_PTR)g_settingsPending.bgColor);
        InvalidateRect(g_ui.bgSwatch, nullptr, FALSE);
    }
    if (g_ui.fgSwatch) {
        SetWindowLongPtrW(g_ui.fgSwatch, GWLP_USERDATA, (LONG_PTR)g_settingsPending.fontColor);
        InvalidateRect(g_ui.fgSwatch, nullptr, FALSE);
    }
    SetDlgItemTextW(hwnd, IDC_BGCOLOR_TEXT, FormatHexColor(g_settingsPending.bgColor).c_str());
    SetDlgItemTextW(hwnd, IDC_FGCOLOR_TEXT, FormatHexColor(g_settingsPending.fontColor).c_str());
    if (g_ui.pauseChk) {
        SendMessageW(g_ui.pauseChk, BM_SETCHECK, g_settingsPending.pauseOnStartup ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    ApplyEditMargins();

    g_updatingUi = prev;
}

static void PickColorForControl(HWND hwnd, bool background) {
    COLORREF current = background ? g_settingsPending.bgColor : g_settingsPending.fontColor;
    CHOOSECOLORW cc = {};
    static COLORREF customColors[16] = {};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd;
    cc.lpCustColors = customColors;
    cc.rgbResult = current;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT | CC_ANYCOLOR;
    if (!ChooseColorW(&cc)) return;

    HWND swatch = background ? g_ui.bgSwatch : g_ui.fgSwatch;
    if (background) g_settingsPending.bgColor = cc.rgbResult;
    else g_settingsPending.fontColor = cc.rgbResult;
    if (swatch) {
        SetWindowLongPtrW(swatch, GWLP_USERDATA, (LONG_PTR)cc.rgbResult);
        InvalidateRect(swatch, nullptr, FALSE);
    }
    SetDlgItemTextW(hwnd, background ? IDC_BGCOLOR_TEXT : IDC_FGCOLOR_TEXT,
        FormatHexColor(cc.rgbResult).c_str());
    ApplyPendingPreview();
}

static int ReadIntControl(HWND hwnd, int editId, int spinId, int minV, int maxV, int fallback, bool normalize) {
    HWND hEdit = GetDlgItem(hwnd, editId);
    if (!hEdit) return fallback;
    wchar_t buf[32] = {};
    GetWindowTextW(hEdit, buf, 32);
    if (buf[0] == 0) {
        if (!normalize) return fallback;
        int v = ClampInt(fallback, minV, maxV);
        bool prev = g_updatingUi;
        g_updatingUi = true;
        SetDlgItemInt(hwnd, editId, v, FALSE);
        if (spinId) SendDlgItemMessageW(hwnd, spinId, UDM_SETPOS32, 0, v);
        g_updatingUi = prev;
        return v;
    }
    wchar_t* end = nullptr;
    long parsed = wcstol(buf, &end, 10);
    int v;
    if (parsed < minV) v = minV;
    else if (parsed > maxV) v = maxV;
    else v = (int)parsed;

    if (normalize) {
        bool prev = g_updatingUi;
        g_updatingUi = true;
        SetDlgItemInt(hwnd, editId, v, FALSE);
        if (spinId) SendDlgItemMessageW(hwnd, spinId, UDM_SETPOS32, 0, v);
        g_updatingUi = prev;
    }
    return v;
}

static void ReadControlsIntoPending(HWND hwnd, bool normalize) {
    g_settingsPending.autoDisplayMs = ReadIntControl(hwnd, IDC_SHOWTIME_EDIT, IDC_SHOWTIME_SPIN, SHOWTIME_MIN, SHOWTIME_MAX, g_settingsPending.autoDisplayMs, normalize);
    g_settingsPending.hotkeyDisplayMs = ReadIntControl(hwnd, IDC_HOTKEY_EDIT, IDC_HOTKEY_SPIN, HOTKEYTIME_MIN, HOTKEYTIME_MAX, g_settingsPending.hotkeyDisplayMs, normalize);
    g_settingsPending.pollIntervalMs = ReadIntControl(hwnd, IDC_POLL_EDIT, IDC_POLL_SPIN, POLL_MIN, POLL_MAX, g_settingsPending.pollIntervalMs, normalize);
    g_settingsPending.fontSize = ReadIntControl(hwnd, IDC_FONTSIZE_EDIT, IDC_FONTSIZE_SPIN, FONTSIZE_MIN, FONTSIZE_MAX, g_settingsPending.fontSize, normalize);
    if (g_ui.opacitySlider) {
        g_settingsPending.opacity = ClampInt((int)GetWindowLongPtrW(g_ui.opacitySlider, GWLP_USERDATA), OPACITY_MIN, OPACITY_MAX);
    }
    if (g_ui.picker) {
        g_settingsPending.location = ClampInt((int)GetWindowLongPtrW(g_ui.picker, GWLP_USERDATA), 0, LOCATION_COUNT - 1);
    }
    if (g_ui.pauseChk) {
        g_settingsPending.pauseOnStartup = (SendMessageW(g_ui.pauseChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
    }
}

static void CommitSettings(HWND hwnd, bool close) {
    ReadControlsIntoPending(hwnd, true);
    g_settings = g_settingsPending;
    SaveSettings();
    g_settingsBackup = g_settings;
    ApplyPendingPreview();
    if (close) {
        g_settingsOpen = false;
        HidePreviewOSD();
        g_lastForeground = nullptr;
        g_lastHKL = nullptr;
        g_hSettings = nullptr;
        DestroyWindow(hwnd);
        g_ui = SettingsUi();
    }
}

static void CloseSettingsWindow(HWND hwnd, bool revert) {
    if (revert) {
        g_settings = g_settingsBackup;
        g_settingsPending = g_settings;
    }
    g_settingsOpen = false;
    HidePreviewOSD();
    if (revert) ApplySettingsToOSD();
    g_lastForeground = nullptr;
    g_lastHKL = nullptr;
    g_hSettings = nullptr;
    if (hwnd) DestroyWindow(hwnd);
    g_ui = SettingsUi();
}

static void ResetSettingsToDefaults(HWND hwnd) {
    g_settingsPending = Settings();
    g_settingsPending.opacity = ClampInt(g_settingsPending.opacity, OPACITY_MIN, OPACITY_MAX);
    LoadSettingsIntoControls(hwnd);
    ApplyPendingPreview();
}

// ---- Settings window procedure ----
static LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hSettings = hwnd;
        INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_UPDOWN_CLASS | ICC_STANDARD_CLASSES };
        InitCommonControlsEx(&icc);
        if (!g_brushCard) g_brushCard = CreateSolidBrush(CLR_CARD_BG);
        int dpi = GetDpiForWindow(hwnd);
        if (dpi <= 0) dpi = 96;
        RecreateUIFonts(dpi);
        RECT rc;
        GetClientRect(hwnd, &rc);
        ComputeMetricsFor(rc.right, rc.bottom, dpi);
        CreateSettingsControls(hwnd);
        LoadSettingsIntoControls(hwnd);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        int dpi = GetDpiForWindow(hwnd);
        if (dpi <= 0) dpi = 96;
        int minW = 0, minH = 0;
        ComputeMinClientSize(dpi, minW, minH);
        RECT r = { 0, 0, minW, minH };
        AdjustWindowRectEx(&r, SETTINGS_WINDOW_STYLE, FALSE, SETTINGS_WINDOW_EXSTYLE);
        MINMAXINFO* mmi = (MINMAXINFO*)lParam;
        mmi->ptMinTrackSize.x = r.right - r.left;
        mmi->ptMinTrackSize.y = r.bottom - r.top;
        // Keep the panel from stretching across very large monitors.
        int maxClient = (int)lroundf(SETTINGS_MAX_CLIENT_LOGICAL * dpi / 96.0f);
        if (maxClient < minW) maxClient = minW;
        if (maxClient < minH) maxClient = minH;
        RECT rMax = { 0, 0, maxClient, maxClient };
        AdjustWindowRectEx(&rMax, SETTINGS_WINDOW_STYLE, FALSE, SETTINGS_WINDOW_EXSTYLE);
        mmi->ptMaxTrackSize.x = rMax.right - rMax.left;
        mmi->ptMaxTrackSize.y = rMax.bottom - rMax.top;
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        if (w > 0 && h > 0) {
            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
            if (mem && bmp) {
                HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
                PaintSettings(mem, hwnd);
                BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
                SelectObject(mem, oldBmp);
            }
            if (bmp) DeleteObject(bmp);
            if (mem) DeleteDC(mem);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE: {
        if (wParam != SIZE_MINIMIZED) {
            int dpi = GetDpiForWindow(hwnd);
            if (dpi <= 0) dpi = 96;
            RECT rc;
            GetClientRect(hwnd, &rc);
            ComputeMetricsFor(rc.right, rc.bottom, dpi);
            PositionSettingsControls();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_DPICHANGED: {
        int newDpi = HIWORD(wParam);
        if (newDpi <= 0) newDpi = 96;
        RecreateUIFonts(newDpi);
        ApplyUiFonts(hwnd);
        const RECT* suggested = (const RECT*)lParam;
        if (suggested) {
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                suggested->right - suggested->left, suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        RECT rc;
        GetClientRect(hwnd, &rc);
        ComputeMetricsFor(rc.right, rc.bottom, newDpi);
        PositionSettingsControls();
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        HWND ctl = (HWND)lParam;
        SetBkMode(hdc, TRANSPARENT);
        bool secondary = ctl && GetWindowLongPtrW(ctl, GWLP_USERDATA) != 0;
        SetTextColor(hdc, secondary ? CLR_TEXT_SECONDARY : CLR_TEXT);
        return (LRESULT)g_brushCard;
    }
    case WM_CTLCOLORBTN: {
        HDC hdc = (HDC)wParam;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, CLR_TEXT);
        return (LRESULT)g_brushCard;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, CLR_CARD_BG);
        SetTextColor(hdc, CLR_TEXT);
        return (LRESULT)g_brushCard;
    }
    case WM_HSCROLL: {
        if ((HWND)lParam == g_ui.opacitySlider) {
            int pos = ClampInt((int)GetWindowLongPtrW((HWND)lParam, GWLP_USERDATA), OPACITY_MIN, OPACITY_MAX);
            g_settingsPending.opacity = pos;
            bool prev = g_updatingUi;
            g_updatingUi = true;
            SetDlgItemInt(hwnd, IDC_OPACITY_EDIT, pos, FALSE);
            g_updatingUi = prev;
            ApplyPendingPreview();
        }
        return 0;
    }
    case WM_APP_PICKER_CHANGED: {
        if ((int)wParam == IDC_POSITION_PICKER && g_ui.picker) {
            g_settingsPending.location = ClampInt((int)GetWindowLongPtrW(g_ui.picker, GWLP_USERDATA), 0, LOCATION_COUNT - 1);
            ApplyPendingPreview();
        }
        return 0;
    }
    case WM_APP_REFRESH_CONTROLS: {
        if (g_updatingUi) return 0;
        ReadControlsIntoPending(hwnd, false);
        ApplyPendingPreview();
        return 0;
    }
    case WM_NOTIFY: {
        LPNMHDR hdr = (LPNMHDR)lParam;
        if (hdr && hdr->code == UDN_DELTAPOS) {
            PostMessageW(hwnd, WM_APP_REFRESH_CONTROLS, 0, 0);
        }
        return 0;
    }
    case WM_COMMAND: {
        if (g_updatingUi) return 0;
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);
        switch (id) {
        case IDOK:
            CommitSettings(hwnd, true);
            return 0;
        case IDCANCEL:
            CloseSettingsWindow(hwnd, true);
            return 0;
        case IDC_SHOWTIME_EDIT:
        case IDC_HOTKEY_EDIT:
        case IDC_POLL_EDIT:
        case IDC_FONTSIZE_EDIT:
            if (code == EN_CHANGE) {
                ReadControlsIntoPending(hwnd, false);
                ApplyPendingPreview();
            } else if (code == EN_KILLFOCUS) {
                ReadControlsIntoPending(hwnd, true);
                ApplyPendingPreview();
            }
            return 0;
        case IDC_OPACITY_EDIT:
            if (code == EN_CHANGE) {
                int v = (int)GetWindowLongPtrW(g_ui.opacitySlider, GWLP_USERDATA);
                wchar_t buf[16] = {};
                GetWindowTextW(g_ui.opacityEdit, buf, 16);
                if (buf[0]) {
                    wchar_t* end = nullptr;
                    long parsed = wcstol(buf, &end, 10);
                    if (parsed < OPACITY_MIN) v = OPACITY_MIN;
                    else if (parsed > OPACITY_MAX) v = OPACITY_MAX;
                    else v = (int)parsed;
                }
                v = ClampInt(v, OPACITY_MIN, OPACITY_MAX);
                if (v != (int)GetWindowLongPtrW(g_ui.opacitySlider, GWLP_USERDATA)) {
                    SetWindowLongPtrW(g_ui.opacitySlider, GWLP_USERDATA, v);
                    InvalidateRect(g_ui.opacitySlider, nullptr, FALSE);
                }
                g_settingsPending.opacity = v;
                ApplyPendingPreview();
            } else if (code == EN_KILLFOCUS) {
                int v = ClampInt((int)GetWindowLongPtrW(g_ui.opacitySlider, GWLP_USERDATA), OPACITY_MIN, OPACITY_MAX);
                g_settingsPending.opacity = v;
                bool prev = g_updatingUi;
                g_updatingUi = true;
                SetDlgItemInt(hwnd, IDC_OPACITY_EDIT, v, FALSE);
                g_updatingUi = prev;
                ApplyPendingPreview();
            }
            return 0;
        case IDC_BGCOLOR_SWATCH:
        case IDC_BGCOLOR_BTN:
            if (code == BN_CLICKED) PickColorForControl(hwnd, true);
            return 0;
        case IDC_FGCOLOR_SWATCH:
        case IDC_FGCOLOR_BTN:
            if (code == BN_CLICKED) PickColorForControl(hwnd, false);
            return 0;
        case IDC_PAUSE_CHK:
            if (code == BN_CLICKED) {
                g_settingsPending.pauseOnStartup = (SendMessageW(g_ui.pauseChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
            }
            return 0;
        case IDC_APPLY_BTN:
            if (code == BN_CLICKED) CommitSettings(hwnd, false);
            return 0;
        case IDC_OK_BTN:
            if (code == BN_CLICKED) CommitSettings(hwnd, true);
            return 0;
        case IDC_CANCEL_BTN:
            if (code == BN_CLICKED) CloseSettingsWindow(hwnd, true);
            return 0;
        case IDC_RESET_BTN:
            if (code == BN_CLICKED) ResetSettingsToDefaults(hwnd);
            return 0;
        default:
            return 0;
        }
    }
    case WM_CLOSE:
        CloseSettingsWindow(hwnd, true);
        return 0;
    case WM_DESTROY:
        g_hSettings = nullptr;
        g_settingsOpen = false;
        if (g_hOSD) ShowWindow(g_hOSD, SW_HIDE);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static void OpenSettings() {
    if (g_hSettings) {
        if (IsIconic(g_hSettings)) ShowWindow(g_hSettings, SW_RESTORE);
        ShowWindow(g_hSettings, SW_SHOW);
        SetForegroundWindow(g_hSettings);
        return;
    }

    POINT cursor;
    GetCursorPos(&cursor);
    HMONITOR hm = MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(hm, &mi);

    UINT dpiX = 96, dpiY = 96;
    if (FAILED(GetDpiForMonitor(hm, MDT_EFFECTIVE_DPI, &dpiX, &dpiY)) || dpiX == 0) {
        dpiX = GetDpiForSystem();
        if (dpiX == 0) dpiX = 96;
    }
    int dpi = (int)dpiX;
    int clientW = 0, clientH = 0;
    ComputeMinClientSize(dpi, clientW, clientH);
    ComputeMetricsFor(clientW, clientH, dpi);

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, SETTINGS_WINDOW_STYLE, FALSE, SETTINGS_WINDOW_EXSTYLE);
    int ww = wr.right - wr.left;
    int wh = wr.bottom - wr.top;

    int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - ww) / 2;
    int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - wh) / 2;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y < mi.rcWork.top) y = mi.rcWork.top;

    g_settingsBackup = g_settings;
    g_settingsPending = g_settings;
    g_settingsOpen = true;
    HWND hwnd = CreateWindowExW(SETTINGS_WINDOW_EXSTYLE, SETTINGS_CLASS, L"LanguageOSD Settings",
        SETTINGS_WINDOW_STYLE, x, y, ww, wh, nullptr, nullptr, g_hInst, nullptr);
    if (!hwnd) {
        g_settingsOpen = false;
        return;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);
    ShowPreviewOSD();
}

// ---- Tray ----
static HICON LoadAppIcon(int cx, int cy) {
    HICON h = nullptr;
    if (SUCCEEDED(LoadIconWithScaleDown(g_hInst, MAKEINTRESOURCEW(IDI_APP_ICON), cx, cy, &h)) && h) return h;
    return (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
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
        if (g_settings.autoDisplayMs == ms) flags |= MF_CHECKED;
        AppendMenuW(hDur, flags, IDM_DURATION_BASE + i, label);
    }
    if (!IsDurationPreset(g_settings.autoDisplayMs)) {
        wchar_t custom[64];
        swprintf_s(custom, L"Custom: %d ms", g_settings.autoDisplayMs);
        AppendMenuW(hDur, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(hDur, MF_STRING | MF_GRAYED, 0, custom);
    }
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hDur, L"Show duration");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_PAUSE, g_paused ? L"Resume detection" : L"Pause detection");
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
    if (!g_hTray || !g_hTrayIcon) return false;
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hTray;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_hTrayIcon;
    lstrcpynW(g_nid.szTip, L"LanguageOSD - keyboard language overlay",
        (int)(sizeof(g_nid.szTip) / sizeof(g_nid.szTip[0])));
    return Shell_NotifyIconW(NIM_ADD, &g_nid) != FALSE;
}

static LRESULT CALLBACK TrayProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_msgTaskbarCreated != 0 && msg == g_msgTaskbarCreated) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        AddTrayIcon();
        return 0;
    }
    switch (msg) {
    case WM_TIMER:
        if (wParam == TIMER_POLL) {
            if (!g_paused && !g_settingsOpen) PollForChanges();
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
            g_paused = !g_paused;
        } else if (id == IDM_SETTINGS) {
            OpenSettings();
        } else if (id == IDM_EXIT) {
            PostQuitMessage(0);
        } else if (id == IDM_SHOW_NOW) {
            ShowCurrentLanguageOSD();
        } else if (id >= IDM_DURATION_BASE && id < IDM_DURATION_BASE + DURATION_PRESET_COUNT) {
            g_settings.autoDisplayMs = DURATION_PRESETS_MS[id - IDM_DURATION_BASE];
            SaveSettings();
            if (g_hSettings) {
                g_settingsPending.autoDisplayMs = g_settings.autoDisplayMs;
                g_settingsBackup.autoDisplayMs = g_settings.autoDisplayMs;
                if (!g_updatingUi) {
                    g_updatingUi = true;
                    SetDlgItemInt(g_hSettings, IDC_SHOWTIME_EDIT, g_settings.autoDisplayMs, FALSE);
                    SendDlgItemMessageW(g_hSettings, IDC_SHOWTIME_SPIN, UDM_SETPOS32, 0, g_settings.autoDisplayMs);
                    g_updatingUi = false;
                }
            }
        }
        return 0;
    }
    case WM_DESTROY:
        if (g_hotkeyRegistered) { UnregisterHotKey(hwnd, HOTKEY_ID); g_hotkeyRegistered = false; }
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

// ---- Entry point ----
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    g_hInst = hInst;
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    GdiplusStartupInput gsi;
    GdiplusStartup(&g_gdiplusToken, &gsi, nullptr);

    LoadSettings();
    g_paused = g_settings.pauseOnStartup;

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"LanguageOSD_SingleInstance_Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        GdiplusShutdown(g_gdiplusToken);
        return 0;
    }

    g_brushCard = CreateSolidBrush(CLR_CARD_BG);
    g_hIconLarge = LoadAppIcon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    g_hIconSmall = LoadAppIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));

    WNDCLASSW wc = {};
    wc.lpfnWndProc = OSDProc;
    wc.hInstance = hInst;
    wc.lpszClassName = OSD_CLASS;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    WNDCLASSW twc = {};
    twc.lpfnWndProc = TrayProc;
    twc.hInstance = hInst;
    twc.lpszClassName = TRAY_CLASS;
    twc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    twc.hIcon = g_hIconLarge;
    RegisterClassW(&twc);

    WNDCLASSEXW swc = {};
    swc.cbSize = sizeof(swc);
    swc.style = CS_HREDRAW | CS_VREDRAW;
    swc.lpfnWndProc = SettingsProc;
    swc.hInstance = hInst;
    swc.lpszClassName = SETTINGS_CLASS;
    swc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    swc.hIcon = g_hIconLarge;
    swc.hIconSm = g_hIconSmall;
    RegisterClassExW(&swc);

    RegisterUiClasses();

    g_hOSD = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
        OSD_CLASS, L"", WS_POPUP,
        0, 0, OSD_WIDTH, OSD_HEIGHT, nullptr, nullptr, hInst, nullptr);
    if (!g_hOSD) { CloseHandle(mutex); GdiplusShutdown(g_gdiplusToken); return 1; }
    ApplyOSDRegion();
    RecreateOSDFont();

    g_hTray = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        TRAY_CLASS, L"", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!g_hTray) { DestroyWindow(g_hOSD); CloseHandle(mutex); GdiplusShutdown(g_gdiplusToken); return 1; }

    g_hTrayIcon = LoadAppIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    AddTrayIcon();

    g_hotkeyRegistered = RegisterHotKey(g_hTray, HOTKEY_ID,
        MOD_CONTROL | MOD_ALT, 0x4F) != FALSE;

    SetTimer(g_hTray, TIMER_POLL, (UINT)ClampInt(g_settings.pollIntervalMs, POLL_MIN, POLL_MAX), nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (g_hSettings && IsDialogMessageW(g_hSettings, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_hotkeyRegistered) UnregisterHotKey(g_hTray, HOTKEY_ID);
    if (g_hTray) {
        KillTimer(g_hTray, TIMER_POLL);
        KillTimer(g_hTray, TIMER_HIDE);
        KillTimer(g_hTray, TIMER_FADE);
    }
    if (g_hSettings) {
        HWND hs = g_hSettings;
        g_hSettings = nullptr;
        g_settingsOpen = false;
        DestroyWindow(hs);
    }
    if (g_hTrayIcon) { Shell_NotifyIconW(NIM_DELETE, &g_nid); DestroyIcon(g_hTrayIcon); g_hTrayIcon = nullptr; }
    if (g_hOSD) { DestroyWindow(g_hOSD); g_hOSD = nullptr; }
    if (g_hTray) { DestroyWindow(g_hTray); g_hTray = nullptr; }
    if (g_osdFont) { DeleteObject(g_osdFont); g_osdFont = nullptr; }
    if (g_uiFontNormal) { DeleteObject(g_uiFontNormal); g_uiFontNormal = nullptr; }
    if (g_uiFontSemibold) { DeleteObject(g_uiFontSemibold); g_uiFontSemibold = nullptr; }
    if (g_uiFontTitle) { DeleteObject(g_uiFontTitle); g_uiFontTitle = nullptr; }
    if (g_uiFontSubtitle) { DeleteObject(g_uiFontSubtitle); g_uiFontSubtitle = nullptr; }
    if (g_uiFontSection) { DeleteObject(g_uiFontSection); g_uiFontSection = nullptr; }
    if (g_uiFontName) { DeleteObject(g_uiFontName); g_uiFontName = nullptr; }
    if (g_brushCard) { DeleteObject(g_brushCard); g_brushCard = nullptr; }
    if (g_hIconLarge) { DestroyIcon(g_hIconLarge); g_hIconLarge = nullptr; }
    if (g_hIconSmall) { DestroyIcon(g_hIconSmall); g_hIconSmall = nullptr; }
    CloseHandle(mutex);
    GdiplusShutdown(g_gdiplusToken);
    return 0;
}
