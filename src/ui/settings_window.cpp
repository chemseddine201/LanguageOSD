#include "ui/settings_window.hpp"

#include <windowsx.h>
#include <objidl.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellscalingapi.h>
#include <gdiplus.h>
#include <string>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

#include "app/app_constants.hpp"
#include "app/app_state.hpp"
#include "app/settings_store.hpp"
#include "app/settings_types.hpp"
#include "app/util.hpp"
#include "osd/osd.hpp"
#include "ui/custom_controls.hpp"
#include "ui/ui_draw.hpp"
#include "ui/ui_metrics.hpp"
#include "ui/ui_theme.hpp"

using namespace Gdiplus;

namespace languageosd {

static const DWORD SETTINGS_WINDOW_STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
    WS_MINIMIZEBOX | WS_CLIPCHILDREN;
static const DWORD SETTINGS_WINDOW_EXSTYLE = WS_EX_APPWINDOW | WS_EX_WINDOWEDGE;
static const float SETTINGS_MAX_CLIENT_LOGICAL = 980.0f;

struct SettingsUi {
    HWND lblShow = nullptr, showEdit = nullptr, showSpin = nullptr, showUnit = nullptr;
    HWND lblHotkey = nullptr, hotkeyEdit = nullptr, hotkeySpin = nullptr, hotkeyUnit = nullptr;
    HWND lblPoll = nullptr, pollEdit = nullptr, pollSpin = nullptr, pollUnit = nullptr;
    HWND pauseChk = nullptr;
    HWND appSwitchChk = nullptr;
    HWND picker = nullptr;
    HWND lblOpacity = nullptr, opacitySlider = nullptr, opacityEdit = nullptr, opacityUnit = nullptr;
    HWND lblFontSize = nullptr, fontSizeEdit = nullptr, fontSizeSpin = nullptr, fontSizeUnit = nullptr;
    HWND lblBg = nullptr, bgSwatch = nullptr, bgText = nullptr, bgBtn = nullptr;
    HWND lblFg = nullptr, fgSwatch = nullptr, fgText = nullptr, fgBtn = nullptr;
    HWND resetBtn = nullptr, cancelBtn = nullptr, applyBtn = nullptr, okBtn = nullptr;
};
SettingsUi& UiControls() {
    static SettingsUi instance;
    return instance;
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
            SendMessageW(child, WM_SETFONT, (WPARAM)Theme().normal, FALSE);
        }
        return TRUE;
    }, 0);
    if (UiControls().okBtn) SendMessageW(UiControls().okBtn, WM_SETFONT, (WPARAM)Theme().semibold, TRUE);
}

static HWND MakeLabel(HWND parent, const wchar_t* text, int id, bool secondary) {
    HWND h = CreateWindowExW(0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, App().hInst, nullptr);
    if (h) {
        SendMessageW(h, WM_SETFONT, (WPARAM)Theme().normal, FALSE);
        if (secondary) SetWindowLongPtrW(h, GWLP_USERDATA, 1);
    }
    return h;
}

static HWND MakeEdit(HWND parent, int id, bool withSpin) {
    HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, App().hInst, nullptr);
    if (h) {
        SendMessageW(h, WM_SETFONT, (WPARAM)Theme().normal, FALSE);
        int leftMargin = (int)lroundf(6.0f * Ui().scale);
        int rightMargin = withSpin ? Ui().spinW + (int)lroundf(4.0f * Ui().scale) : leftMargin;
        SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(leftMargin, rightMargin));
    }
    return h;
}

static HWND MakeSpin(HWND parent, int id, HWND buddy, int minV, int maxV) {
    HWND h = CreateWindowExW(0, L"msctls_updown32", L"",
        WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS | UDS_HOTTRACK,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, App().hInst, nullptr);
    if (h) {
        SendMessageW(h, UDM_SETBUDDY, (WPARAM)buddy, 0);
        SendMessageW(h, UDM_SETRANGE32, (WPARAM)minV, (LPARAM)maxV);
    }
    return h;
}

static HWND MakeButton(HWND parent, int id, const wchar_t* text, bool isDefault) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | (isDefault ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
    HWND h = CreateWindowExW(0, L"BUTTON", text, style, 0, 0, 10, 10, parent,
        (HMENU)(INT_PTR)id, App().hInst, nullptr);
    if (h) SendMessageW(h, WM_SETFONT, (WPARAM)Theme().normal, FALSE);
    return h;
}

static HWND MakeSwatch(HWND parent, int id) {
    return CreateWindowExW(0, SWATCH_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, App().hInst, nullptr);
}

static void PositionSettingsControls();

// Keeps edit text clear of the up-down buttons (margins can be reset by the spinner).
static void ApplyEditMargins() {
    int left = (int)lroundf(6.0f * Ui().scale);
    int spinRight = Ui().spinW + (int)lroundf(4.0f * Ui().scale);
    auto set = [&](HWND h, bool withSpin) {
        if (h) SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
            MAKELPARAM(left, withSpin ? spinRight : left));
    };
    set(UiControls().showEdit, true);
    set(UiControls().hotkeyEdit, true);
    set(UiControls().pollEdit, true);
    set(UiControls().fontSizeEdit, true);
    set(UiControls().opacityEdit, false);
}

static void CreateSettingsControls(HWND hwnd) {
    UiControls() = SettingsUi();
    ResetCustomControlState();

    // Display card
    UiControls().lblShow = MakeLabel(hwnd, L"Show after window switch", 0, false);
    UiControls().showEdit = MakeEdit(hwnd, IDC_SHOWTIME_EDIT, true);
    UiControls().showSpin = MakeSpin(hwnd, IDC_SHOWTIME_SPIN, UiControls().showEdit, SHOWTIME_MIN, SHOWTIME_MAX);
    UiControls().showUnit = MakeLabel(hwnd, L"ms", 0, true);

    UiControls().lblHotkey = MakeLabel(hwnd, L"Show after hotkey", 0, false);
    UiControls().hotkeyEdit = MakeEdit(hwnd, IDC_HOTKEY_EDIT, true);
    UiControls().hotkeySpin = MakeSpin(hwnd, IDC_HOTKEY_SPIN, UiControls().hotkeyEdit, HOTKEYTIME_MIN, HOTKEYTIME_MAX);
    UiControls().hotkeyUnit = MakeLabel(hwnd, L"ms", 0, true);

    UiControls().lblPoll = MakeLabel(hwnd, L"Detection interval", 0, false);
    UiControls().pollEdit = MakeEdit(hwnd, IDC_POLL_EDIT, true);
    UiControls().pollSpin = MakeSpin(hwnd, IDC_POLL_SPIN, UiControls().pollEdit, POLL_MIN, POLL_MAX);
    UiControls().pollUnit = MakeLabel(hwnd, L"ms", 0, true);

    UiControls().pauseChk = CreateWindowExW(0, L"BUTTON", L"Start paused (resume from the tray menu)",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_PAUSE_CHK, App().hInst, nullptr);
    if (UiControls().pauseChk) SendMessageW(UiControls().pauseChk, WM_SETFONT, (WPARAM)Theme().normal, FALSE);
    UiControls().appSwitchChk = CreateWindowExW(0, L"BUTTON", L"Show OSD when switching between apps",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_APP_SWITCH_CHK, App().hInst, nullptr);
    if (UiControls().appSwitchChk) SendMessageW(UiControls().appSwitchChk, WM_SETFONT, (WPARAM)Theme().normal, FALSE);

    // Position card
    UiControls().picker = CreateWindowExW(0, PICKER_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_POSITION_PICKER, App().hInst, nullptr);

    // Appearance card
    UiControls().lblOpacity = MakeLabel(hwnd, L"Opacity", 0, false);
    UiControls().opacitySlider = CreateWindowExW(0, SLIDER_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_OPACITY_SLIDER, App().hInst, nullptr);
    UiControls().opacityEdit = MakeEdit(hwnd, IDC_OPACITY_EDIT, false);
    UiControls().opacityUnit = MakeLabel(hwnd, L"%", 0, true);

    UiControls().lblFontSize = MakeLabel(hwnd, L"Font size", 0, false);
    UiControls().fontSizeEdit = MakeEdit(hwnd, IDC_FONTSIZE_EDIT, true);
    UiControls().fontSizeSpin = MakeSpin(hwnd, IDC_FONTSIZE_SPIN, UiControls().fontSizeEdit, FONTSIZE_MIN, FONTSIZE_MAX);
    UiControls().fontSizeUnit = MakeLabel(hwnd, L"px", 0, true);

    UiControls().lblBg = MakeLabel(hwnd, L"Background color", 0, false);
    UiControls().bgSwatch = MakeSwatch(hwnd, IDC_BGCOLOR_SWATCH);
    UiControls().bgText = MakeLabel(hwnd, L"#2D2D2D", IDC_BGCOLOR_TEXT, true);
    UiControls().bgBtn = MakeButton(hwnd, IDC_BGCOLOR_BTN, L"Choose\u2026", false);

    UiControls().lblFg = MakeLabel(hwnd, L"Text color", 0, false);
    UiControls().fgSwatch = MakeSwatch(hwnd, IDC_FGCOLOR_SWATCH);
    UiControls().fgText = MakeLabel(hwnd, L"#FFFFFF", IDC_FGCOLOR_TEXT, true);
    UiControls().fgBtn = MakeButton(hwnd, IDC_FGCOLOR_BTN, L"Choose\u2026", false);

    // Footer
    UiControls().resetBtn = MakeButton(hwnd, IDC_RESET_BTN, L"Reset to defaults", false);
    UiControls().cancelBtn = MakeButton(hwnd, IDC_CANCEL_BTN, L"Cancel", false);
    UiControls().applyBtn = MakeButton(hwnd, IDC_APPLY_BTN, L"Apply", false);
    UiControls().okBtn = MakeButton(hwnd, IDC_OK_BTN, L"OK", true);

    PositionSettingsControls();
    ApplyUiFonts(hwnd);
}

static void PositionSettingsControls() {
    if (!App().hSettings) return;
    float s = Ui().scale;
    int gap = (int)lroundf(8.0f * s);
    int innerL = Ui().marginX + Ui().cardPadX;

    auto put = [](HWND h, const RECT& rc) {
        if (h) SetWindowPos(h, nullptr, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
    };
    auto putLabel = [&](HWND h, const RECT& rowCtrl) {
        if (!h) return;
        SetWindowPos(h, nullptr, innerL, rowCtrl.top, rowCtrl.left - gap - innerL, rowCtrl.bottom - rowCtrl.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
    };

    putLabel(UiControls().lblShow, Ui().rcShowEdit);
    put(UiControls().showEdit, Ui().rcShowEdit);
    put(UiControls().showSpin, Ui().rcShowSpin);
    put(UiControls().showUnit, Ui().rcShowUnit);

    putLabel(UiControls().lblHotkey, Ui().rcHotkeyEdit);
    put(UiControls().hotkeyEdit, Ui().rcHotkeyEdit);
    put(UiControls().hotkeySpin, Ui().rcHotkeySpin);
    put(UiControls().hotkeyUnit, Ui().rcHotkeyUnit);

    putLabel(UiControls().lblPoll, Ui().rcPollEdit);
    put(UiControls().pollEdit, Ui().rcPollEdit);
    put(UiControls().pollSpin, Ui().rcPollSpin);
    put(UiControls().pollUnit, Ui().rcPollUnit);

    put(UiControls().pauseChk, Ui().rcPause);
    put(UiControls().appSwitchChk, Ui().rcAppSwitch);
    put(UiControls().picker, Ui().rcPicker);

    putLabel(UiControls().lblOpacity, Ui().rcOpacitySlider);
    put(UiControls().opacitySlider, Ui().rcOpacitySlider);
    put(UiControls().opacityEdit, Ui().rcOpacityEdit);
    put(UiControls().opacityUnit, Ui().rcOpacityUnit);

    putLabel(UiControls().lblFontSize, Ui().rcFontEdit);
    put(UiControls().fontSizeEdit, Ui().rcFontEdit);
    put(UiControls().fontSizeSpin, Ui().rcFontSpin);
    put(UiControls().fontSizeUnit, Ui().rcFontUnit);

    putLabel(UiControls().lblBg, Ui().rcBgSwatch);
    put(UiControls().bgSwatch, Ui().rcBgSwatch);
    put(UiControls().bgText, Ui().rcBgText);
    put(UiControls().bgBtn, Ui().rcBgBtn);

    putLabel(UiControls().lblFg, Ui().rcFgSwatch);
    put(UiControls().fgSwatch, Ui().rcFgSwatch);
    put(UiControls().fgText, Ui().rcFgText);
    put(UiControls().fgBtn, Ui().rcFgBtn);

    put(UiControls().resetBtn, Ui().rcReset);
    put(UiControls().cancelBtn, Ui().rcCancel);
    put(UiControls().applyBtn, Ui().rcApply);
    put(UiControls().okBtn, Ui().rcOk);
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
    float s = Ui().scale;
    RECT rc = Ui().rcPreview;
    RectF pr((REAL)rc.left, (REAL)rc.top, (REAL)(rc.right - rc.left), (REAL)(rc.bottom - rc.top));
    GraphicsPath path;
    AddRoundRect(path, pr, 8.0f * s);

    int alpha = ClampInt((255 * App().settingsPending.opacity) / 100, 0, 255);
    SolidBrush bg(Color((BYTE)alpha, GetRValue(App().settingsPending.bgColor),
        GetGValue(App().settingsPending.bgColor), GetBValue(App().settingsPending.bgColor)));
    g.FillPath(&bg, &path);
    Pen border(Color(255, 0xD5, 0xD5, 0xD5), 1.0f);
    g.DrawPath(&border, &path);

    float px = (float)App().settingsPending.fontSize * 0.5f;
    if (px < 9.0f) px = 9.0f;
    if (px > 22.0f) px = 22.0f;
    px *= s;

    FontFamily family(L"Segoe UI");
    Font font(&family, px, FontStyleBold, UnitPixel);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush tb(Color((BYTE)alpha, GetRValue(App().settingsPending.fontColor),
        GetGValue(App().settingsPending.fontColor), GetBValue(App().settingsPending.fontColor)));
    g.DrawString(L"EN  English", -1, &font, pr, &fmt, &tb);
}

static void PaintSettings(HDC hdc, HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    HBRUSH bg = CreateSolidBrush(CLR_WINDOW_BG);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    float s = Ui().scale;
    {
        Graphics g(hdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        DrawCardShape(g, Ui().rcDisplay, 8.0f * s);
        DrawCardShape(g, Ui().rcPosition, 8.0f * s);
        DrawCardShape(g, Ui().rcAppearance, 8.0f * s);
        DrawPreviewBox(g);
    }

    SetBkMode(hdc, TRANSPARENT);
    int gap = (int)lroundf(8.0f * s);

    // Header
    HFONT oldFont = (HFONT)SelectObject(hdc, Theme().title);
    SetTextColor(hdc, CLR_TEXT);
    RECT tr = MakeRect(Ui().marginX, Ui().marginTop, Ui().rcPreview.left - gap, Ui().marginTop + (int)lroundf(24.0f * s));
    DrawTextW(hdc, L"LanguageOSD Settings", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(hdc, Theme().subtitle);
    SetTextColor(hdc, CLR_TEXT_SECONDARY);
    RECT sr = MakeRect(Ui().marginX, Ui().marginTop + (int)lroundf(23.0f * s),
        Ui().rcPreview.left - gap, Ui().marginTop + (int)lroundf(40.0f * s));
    DrawTextW(hdc, L"Keyboard language overlay", -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // Card titles
    SelectObject(hdc, Theme().section);
    SetTextColor(hdc, CLR_TEXT);
    auto cardTitle = [&](const RECT& card, const wchar_t* text) {
        RECT r = MakeRect(card.left + Ui().cardPadX, card.top + Ui().cardPadY,
            card.right - Ui().cardPadX, card.top + Ui().cardPadY + Ui().cardTitleH);
        DrawTextW(hdc, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };
    cardTitle(Ui().rcDisplay, L"Display");
    cardTitle(Ui().rcPosition, L"Position");
    cardTitle(Ui().rcAppearance, L"Appearance");

    // Selected position text
    int loc = ClampInt(App().settingsPending.location, 0, LOCATION_COUNT - 1);
    RECT pr = Ui().rcPositionText;
    RECT cap = MakeRect(pr.left, pr.top, pr.right, pr.top + (int)lroundf(16.0f * s));
    SelectObject(hdc, Theme().subtitle);
    SetTextColor(hdc, CLR_TEXT_SECONDARY);
    DrawTextW(hdc, L"SELECTED POSITION", -1, &cap, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT nr = MakeRect(pr.left, pr.top + (int)lroundf(19.0f * s), pr.right, pr.top + (int)lroundf(42.0f * s));
    SelectObject(hdc, Theme().name);
    SetTextColor(hdc, CLR_TEXT);
    DrawTextW(hdc, LOCATION_NAMES[loc], -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT hr = MakeRect(pr.left, pr.top + (int)lroundf(48.0f * s), pr.right, pr.bottom);
    SelectObject(hdc, Theme().subtitle);
    SetTextColor(hdc, CLR_TEXT_SECONDARY);
    DrawTextW(hdc, L"Click a cell or use the arrow keys to move the overlay on screen.", -1, &hr,
        DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

    SelectObject(hdc, oldFont);
}

// ---- Live apply / preview ----
static void ApplyPendingPreview() {
    App().settings = App().settingsPending;
    App().settings.autoDisplayMs = ClampInt(App().settings.autoDisplayMs, SHOWTIME_MIN, SHOWTIME_MAX);
    App().settings.hotkeyDisplayMs = ClampInt(App().settings.hotkeyDisplayMs, HOTKEYTIME_MIN, HOTKEYTIME_MAX);
    App().settings.pollIntervalMs = ClampInt(App().settings.pollIntervalMs, POLL_MIN, POLL_MAX);
    App().settings.location = ClampInt(App().settings.location, 0, LOCATION_COUNT - 1);
    App().settings.opacity = ClampInt(App().settings.opacity, OPACITY_MIN, OPACITY_MAX);
    App().settings.fontSize = ClampInt(App().settings.fontSize, FONTSIZE_MIN, FONTSIZE_MAX);

    ApplySettingsToOSD();
    if (App().hSettings) {
        InvalidateRect(App().hSettings, &Ui().rcHeader, FALSE);
        InvalidateRect(App().hSettings, &Ui().rcPreview, FALSE);
        InvalidateRect(App().hSettings, &Ui().rcPositionText, FALSE);
    }
    if (App().settingsOpen) ShowPreviewOSD();
}

static void LoadSettingsIntoControls(HWND hwnd) {
    if (!hwnd) return;
    bool prev = App().updatingUi;
    App().updatingUi = true;

    SetDlgItemInt(hwnd, IDC_SHOWTIME_EDIT, App().settingsPending.autoDisplayMs, FALSE);
    SendDlgItemMessageW(hwnd, IDC_SHOWTIME_SPIN, UDM_SETPOS32, 0, App().settingsPending.autoDisplayMs);
    SetDlgItemInt(hwnd, IDC_HOTKEY_EDIT, App().settingsPending.hotkeyDisplayMs, FALSE);
    SendDlgItemMessageW(hwnd, IDC_HOTKEY_SPIN, UDM_SETPOS32, 0, App().settingsPending.hotkeyDisplayMs);
    SetDlgItemInt(hwnd, IDC_POLL_EDIT, App().settingsPending.pollIntervalMs, FALSE);
    SendDlgItemMessageW(hwnd, IDC_POLL_SPIN, UDM_SETPOS32, 0, App().settingsPending.pollIntervalMs);
    SetDlgItemInt(hwnd, IDC_FONTSIZE_EDIT, App().settingsPending.fontSize, FALSE);
    SendDlgItemMessageW(hwnd, IDC_FONTSIZE_SPIN, UDM_SETPOS32, 0, App().settingsPending.fontSize);

    SetDlgItemInt(hwnd, IDC_OPACITY_EDIT, App().settingsPending.opacity, FALSE);
    if (UiControls().opacitySlider) {
        SetWindowLongPtrW(UiControls().opacitySlider, GWLP_USERDATA, App().settingsPending.opacity);
        InvalidateRect(UiControls().opacitySlider, nullptr, FALSE);
    }
    if (UiControls().picker) {
        SetWindowLongPtrW(UiControls().picker, GWLP_USERDATA, App().settingsPending.location);
        InvalidateRect(UiControls().picker, nullptr, FALSE);
    }
    if (UiControls().bgSwatch) {
        SetWindowLongPtrW(UiControls().bgSwatch, GWLP_USERDATA, (LONG_PTR)App().settingsPending.bgColor);
        InvalidateRect(UiControls().bgSwatch, nullptr, FALSE);
    }
    if (UiControls().fgSwatch) {
        SetWindowLongPtrW(UiControls().fgSwatch, GWLP_USERDATA, (LONG_PTR)App().settingsPending.fontColor);
        InvalidateRect(UiControls().fgSwatch, nullptr, FALSE);
    }
    SetDlgItemTextW(hwnd, IDC_BGCOLOR_TEXT, FormatHexColor(App().settingsPending.bgColor).c_str());
    SetDlgItemTextW(hwnd, IDC_FGCOLOR_TEXT, FormatHexColor(App().settingsPending.fontColor).c_str());
    if (UiControls().pauseChk) {
        SendMessageW(UiControls().pauseChk, BM_SETCHECK, App().settingsPending.pauseOnStartup ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    if (UiControls().appSwitchChk) {
        SendMessageW(UiControls().appSwitchChk, BM_SETCHECK, App().settingsPending.showOnAppSwitch ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    ApplyEditMargins();

    App().updatingUi = prev;
}

static void PickColorForControl(HWND hwnd, bool background) {
    COLORREF current = background ? App().settingsPending.bgColor : App().settingsPending.fontColor;
    CHOOSECOLORW cc = {};
    static COLORREF customColors[16] = {};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd;
    cc.lpCustColors = customColors;
    cc.rgbResult = current;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT | CC_ANYCOLOR;
    if (!ChooseColorW(&cc)) return;

    HWND swatch = background ? UiControls().bgSwatch : UiControls().fgSwatch;
    if (background) App().settingsPending.bgColor = cc.rgbResult;
    else App().settingsPending.fontColor = cc.rgbResult;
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
        bool prev = App().updatingUi;
        App().updatingUi = true;
        SetDlgItemInt(hwnd, editId, v, FALSE);
        if (spinId) SendDlgItemMessageW(hwnd, spinId, UDM_SETPOS32, 0, v);
        App().updatingUi = prev;
        return v;
    }
    wchar_t* end = nullptr;
    long parsed = wcstol(buf, &end, 10);
    int v;
    if (parsed < minV) v = minV;
    else if (parsed > maxV) v = maxV;
    else v = (int)parsed;

    if (normalize) {
        bool prev = App().updatingUi;
        App().updatingUi = true;
        SetDlgItemInt(hwnd, editId, v, FALSE);
        if (spinId) SendDlgItemMessageW(hwnd, spinId, UDM_SETPOS32, 0, v);
        App().updatingUi = prev;
    }
    return v;
}

static void ReadControlsIntoPending(HWND hwnd, bool normalize) {
    App().settingsPending.autoDisplayMs = ReadIntControl(hwnd, IDC_SHOWTIME_EDIT, IDC_SHOWTIME_SPIN, SHOWTIME_MIN, SHOWTIME_MAX, App().settingsPending.autoDisplayMs, normalize);
    App().settingsPending.hotkeyDisplayMs = ReadIntControl(hwnd, IDC_HOTKEY_EDIT, IDC_HOTKEY_SPIN, HOTKEYTIME_MIN, HOTKEYTIME_MAX, App().settingsPending.hotkeyDisplayMs, normalize);
    App().settingsPending.pollIntervalMs = ReadIntControl(hwnd, IDC_POLL_EDIT, IDC_POLL_SPIN, POLL_MIN, POLL_MAX, App().settingsPending.pollIntervalMs, normalize);
    App().settingsPending.fontSize = ReadIntControl(hwnd, IDC_FONTSIZE_EDIT, IDC_FONTSIZE_SPIN, FONTSIZE_MIN, FONTSIZE_MAX, App().settingsPending.fontSize, normalize);
    if (UiControls().opacitySlider) {
        App().settingsPending.opacity = ClampInt((int)GetWindowLongPtrW(UiControls().opacitySlider, GWLP_USERDATA), OPACITY_MIN, OPACITY_MAX);
    }
    if (UiControls().picker) {
        App().settingsPending.location = ClampInt((int)GetWindowLongPtrW(UiControls().picker, GWLP_USERDATA), 0, LOCATION_COUNT - 1);
    }
    if (UiControls().pauseChk) {
        App().settingsPending.pauseOnStartup = (SendMessageW(UiControls().pauseChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
    }
    if (UiControls().appSwitchChk) {
        App().settingsPending.showOnAppSwitch = (SendMessageW(UiControls().appSwitchChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
    }
}

static void CommitSettings(HWND hwnd, bool close) {
    ReadControlsIntoPending(hwnd, true);
    App().settings = App().settingsPending;
    SaveSettings(App().settings);
    App().settingsBackup = App().settings;
    ApplyPendingPreview();
    if (close) {
        App().settingsOpen = false;
        CancelPendingLanguageChange();
        HidePreviewOSD();
        App().lastForeground = nullptr;
        App().lastHKL = nullptr;
        App().hSettings = nullptr;
        DestroyWindow(hwnd);
        UiControls() = SettingsUi();
    }
}

static void CloseSettingsWindow(HWND hwnd, bool revert) {
    if (revert) {
        App().settings = App().settingsBackup;
        App().settingsPending = App().settings;
    }
    App().settingsOpen = false;
    CancelPendingLanguageChange();
    HidePreviewOSD();
    if (revert) ApplySettingsToOSD();
    App().lastForeground = nullptr;
    App().lastHKL = nullptr;
    App().hSettings = nullptr;
    if (hwnd) DestroyWindow(hwnd);
    UiControls() = SettingsUi();
}

static void ResetSettingsToDefaults(HWND hwnd) {
    App().settingsPending = Settings();
    App().settingsPending.opacity = ClampInt(App().settingsPending.opacity, OPACITY_MIN, OPACITY_MAX);
    LoadSettingsIntoControls(hwnd);
    ApplyPendingPreview();
}

// ---- Settings window procedure ----
LRESULT CALLBACK SettingsWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        App().hSettings = hwnd;
        INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_UPDOWN_CLASS | ICC_STANDARD_CLASSES };
        InitCommonControlsEx(&icc);
        if (!Theme().cardBrush) Theme().cardBrush = CreateSolidBrush(CLR_CARD_BG);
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
        return (LRESULT)Theme().cardBrush;
    }
    case WM_CTLCOLORBTN: {
        HDC hdc = (HDC)wParam;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, CLR_TEXT);
        return (LRESULT)Theme().cardBrush;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, CLR_CARD_BG);
        SetTextColor(hdc, CLR_TEXT);
        return (LRESULT)Theme().cardBrush;
    }
    case WM_HSCROLL: {
        if ((HWND)lParam == UiControls().opacitySlider) {
            int pos = ClampInt((int)GetWindowLongPtrW((HWND)lParam, GWLP_USERDATA), OPACITY_MIN, OPACITY_MAX);
            App().settingsPending.opacity = pos;
            bool prev = App().updatingUi;
            App().updatingUi = true;
            SetDlgItemInt(hwnd, IDC_OPACITY_EDIT, pos, FALSE);
            App().updatingUi = prev;
            ApplyPendingPreview();
        }
        return 0;
    }
    case WM_APP_PICKER_CHANGED: {
        if ((int)wParam == IDC_POSITION_PICKER && UiControls().picker) {
            App().settingsPending.location = ClampInt((int)GetWindowLongPtrW(UiControls().picker, GWLP_USERDATA), 0, LOCATION_COUNT - 1);
            ApplyPendingPreview();
        }
        return 0;
    }
    case WM_APP_REFRESH_CONTROLS: {
        if (App().updatingUi) return 0;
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
        if (App().updatingUi) return 0;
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
                int v = (int)GetWindowLongPtrW(UiControls().opacitySlider, GWLP_USERDATA);
                wchar_t buf[16] = {};
                GetWindowTextW(UiControls().opacityEdit, buf, 16);
                if (buf[0]) {
                    wchar_t* end = nullptr;
                    long parsed = wcstol(buf, &end, 10);
                    if (parsed < OPACITY_MIN) v = OPACITY_MIN;
                    else if (parsed > OPACITY_MAX) v = OPACITY_MAX;
                    else v = (int)parsed;
                }
                v = ClampInt(v, OPACITY_MIN, OPACITY_MAX);
                if (v != (int)GetWindowLongPtrW(UiControls().opacitySlider, GWLP_USERDATA)) {
                    SetWindowLongPtrW(UiControls().opacitySlider, GWLP_USERDATA, v);
                    InvalidateRect(UiControls().opacitySlider, nullptr, FALSE);
                }
                App().settingsPending.opacity = v;
                ApplyPendingPreview();
            } else if (code == EN_KILLFOCUS) {
                int v = ClampInt((int)GetWindowLongPtrW(UiControls().opacitySlider, GWLP_USERDATA), OPACITY_MIN, OPACITY_MAX);
                App().settingsPending.opacity = v;
                bool prev = App().updatingUi;
                App().updatingUi = true;
                SetDlgItemInt(hwnd, IDC_OPACITY_EDIT, v, FALSE);
                App().updatingUi = prev;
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
                App().settingsPending.pauseOnStartup = (SendMessageW(UiControls().pauseChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
            }
            return 0;
        case IDC_APP_SWITCH_CHK:
            if (code == BN_CLICKED) {
                App().settingsPending.showOnAppSwitch = (SendMessageW(UiControls().appSwitchChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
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
        App().hSettings = nullptr;
        App().settingsOpen = false;
        if (App().hOSD) ShowWindow(App().hOSD, SW_HIDE);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

void OpenSettings() {
    CancelPendingLanguageChange();
    if (App().hSettings) {
        if (IsIconic(App().hSettings)) ShowWindow(App().hSettings, SW_RESTORE);
        ShowWindow(App().hSettings, SW_SHOW);
        SetForegroundWindow(App().hSettings);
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

    App().settingsBackup = App().settings;
    App().settingsPending = App().settings;
    App().settingsOpen = true;
    HWND hwnd = CreateWindowExW(SETTINGS_WINDOW_EXSTYLE, SETTINGS_CLASS, L"LanguageOSD Settings",
        SETTINGS_WINDOW_STYLE, x, y, ww, wh, nullptr, nullptr, App().hInst, nullptr);
    if (!hwnd) {
        App().settingsOpen = false;
        return;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);
    ShowPreviewOSD();
}


} // namespace languageosd
