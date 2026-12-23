#include "osd/osd.hpp"

#include <string>

#include "app/app_constants.hpp"
#include "app/app_state.hpp"
#include "app/language.hpp"
#include "app/util.hpp"

namespace languageosd {
namespace {

// OSD-specific state. Constructed on first use to avoid static initialization
// order issues across translation units.
struct OsdState {
    std::wstring text;
    int alpha = 0;
    int opacityAlpha = 0;
    bool fading = false;
    HFONT font = nullptr;
    bool debounceActive = false;
    HWND pendingForeground = nullptr;
    HKL pendingHKL = nullptr;
};

OsdState& Osd() {
    static OsdState instance;
    return instance;
}

void PaintOSD(HDC hdc) {
    RECT rc = { 0, 0, OSD_WIDTH, OSD_HEIGHT };
    HBRUSH bg = CreateSolidBrush(App().settings.bgColor);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, App().settings.fontColor);
    const std::wstring& text = Osd().text;
    HFONT font = Osd().font ? Osd().font : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    HFONT old = (HFONT)SelectObject(hdc, font);
    RECT tr = { 12, 8, OSD_WIDTH - 12, OSD_HEIGHT - 8 };

    // Auto-fit oversized text into the OSD box.
    SIZE sz = {};
    GetTextExtentPoint32W(hdc, text.c_str(), (int)text.size(), &sz);
    HFONT fitFont = nullptr;
    int availW = tr.right - tr.left;
    int availH = tr.bottom - tr.top;
    if (sz.cx > availW || sz.cy > availH) {
        double scaleW = (double)availW / (double)(sz.cx > 0 ? sz.cx : 1);
        double scaleH = (double)availH / (double)(sz.cy > 0 ? sz.cy : 1);
        double k = scaleW < scaleH ? scaleW : scaleH;
        int newHeight = (int)(App().settings.fontSize * k) - 1;
        if (newHeight < 8) newHeight = 8;
        LOGFONTW lf = {};
        if (GetObjectW(font, sizeof(lf), &lf)) {
            lf.lfHeight = -newHeight;
            lf.lfWidth = 0;
            fitFont = CreateFontIndirectW(&lf);
            if (fitFont) SelectObject(hdc, fitFont);
        }
    }
    DrawTextW(hdc, text.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, old);
    if (fitFont) DeleteObject(fitFont);
}

int OpacityToAlpha() {
    return ClampInt((255 * App().settings.opacity) / 100, 1, 255);
}

void ScheduleLanguageChange(HWND foreground, HKL hkl) {
    Osd().debounceActive = true;
    Osd().pendingForeground = foreground;
    Osd().pendingHKL = hkl;
    if (App().hTray) {
        KillTimer(App().hTray, TIMER_DEBOUNCE);
        SetTimer(App().hTray, TIMER_DEBOUNCE, LANGUAGE_DEBOUNCE_MS, nullptr);
    }
}

} // namespace

void RecreateOSDFont() {
    if (Osd().font) { DeleteObject(Osd().font); Osd().font = nullptr; }
    Osd().font = CreateFontW(
        -App().settings.fontSize, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

void ReleaseOSDFont() {
    if (Osd().font) { DeleteObject(Osd().font); Osd().font = nullptr; }
}

void ApplyOSDRegion() {
    if (!App().hOSD) return;
    HRGN rgn = CreateRoundRectRgn(0, 0, OSD_WIDTH + 1, OSD_HEIGHT + 1, 16, 16);
    if (rgn) SetWindowRgn(App().hOSD, rgn, TRUE);
}

void UpdateOSDPosition() {
    if (!App().hOSD) return;
    // While the settings panel is open the overlay is a live preview and must
    // stay on the panel's monitor, even if another app currently has focus.
    HWND anchor = (App().settingsOpen && App().hSettings) ? App().hSettings : GetForegroundWindow();
    HMONITOR hm = anchor ? MonitorFromWindow(anchor, MONITOR_DEFAULTTONEAREST)
                         : MonitorFromWindow(App().hOSD, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(hm, &mi);
    const RECT& work = mi.rcWork;
    int w = OSD_WIDTH, h = OSD_HEIGHT;
    int x = work.left, y = work.top;
    switch (App().settings.location) {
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
    SetWindowPos(App().hOSD, HWND_TOPMOST, x, y, w, h,
        SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

LRESULT CALLBACK OsdWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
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

void ShowOSD(int displayMs) {
    if (!App().hOSD) return;
    Osd().fading = false;
    Osd().opacityAlpha = OpacityToAlpha();
    Osd().alpha = Osd().opacityAlpha;
    SetLayeredWindowAttributes(App().hOSD, 0, (BYTE)Osd().alpha, LWA_ALPHA);
    UpdateOSDPosition();
    ShowWindow(App().hOSD, SW_SHOWNOACTIVATE);
    InvalidateRect(App().hOSD, nullptr, TRUE);
    if (App().hTray) {
        KillTimer(App().hTray, TIMER_HIDE);
        KillTimer(App().hTray, TIMER_FADE);
        SetTimer(App().hTray, TIMER_HIDE, (UINT)(displayMs > 0 ? displayMs : 1), nullptr);
    }
}

void StartFade() {
    Osd().fading = true;
    if (App().hTray) {
        KillTimer(App().hTray, TIMER_HIDE);
        SetTimer(App().hTray, TIMER_FADE, FADE_STEP_MS, nullptr);
    }
}

void TickFade() {
    int step = Osd().opacityAlpha * FADE_STEP_MS / FADE_DURATION_MS;
    if (step < 1) step = 1;
    Osd().alpha -= step;
    if (Osd().alpha <= 0) {
        Osd().alpha = 0;
        if (App().hTray) KillTimer(App().hTray, TIMER_FADE);
        if (App().hOSD) ShowWindow(App().hOSD, SW_HIDE);
        Osd().fading = false;
    } else if (App().hOSD) {
        SetLayeredWindowAttributes(App().hOSD, 0, (BYTE)Osd().alpha, LWA_ALPHA);
    }
}

void ApplySettingsToOSD() {
    RecreateOSDFont();
    if (App().hOSD) {
        Osd().opacityAlpha = OpacityToAlpha();
        if (!Osd().fading && IsWindowVisible(App().hOSD)) {
            Osd().alpha = Osd().opacityAlpha;
            SetLayeredWindowAttributes(App().hOSD, 0, (BYTE)Osd().alpha, LWA_ALPHA);
        }
        UpdateOSDPosition();
        InvalidateRect(App().hOSD, nullptr, TRUE);
    }
    if (App().hTray) {
        KillTimer(App().hTray, TIMER_POLL);
        SetTimer(App().hTray, TIMER_POLL, (UINT)ClampInt(App().settings.pollIntervalMs, POLL_MIN, POLL_MAX), nullptr);
    }
}

void ShowPreviewOSD() {
    if (!App().hOSD) return;
    if (App().hTray) {
        KillTimer(App().hTray, TIMER_HIDE);
        KillTimer(App().hTray, TIMER_FADE);
    }
    Osd().fading = false;
    Osd().text = L"EN  English";
    Osd().opacityAlpha = OpacityToAlpha();
    Osd().alpha = Osd().opacityAlpha;
    SetLayeredWindowAttributes(App().hOSD, 0, (BYTE)Osd().alpha, LWA_ALPHA);
    UpdateOSDPosition();
    ShowWindow(App().hOSD, SW_SHOWNOACTIVATE);
    InvalidateRect(App().hOSD, nullptr, TRUE);
}

void HidePreviewOSD() {
    if (App().hTray) {
        KillTimer(App().hTray, TIMER_HIDE);
        KillTimer(App().hTray, TIMER_FADE);
    }
    Osd().fading = false;
    if (App().hOSD) ShowWindow(App().hOSD, SW_HIDE);
}

void CancelPendingLanguageChange() {
    Osd().debounceActive = false;
    Osd().pendingForeground = nullptr;
    Osd().pendingHKL = nullptr;
    if (App().hTray) KillTimer(App().hTray, TIMER_DEBOUNCE);
}

void PollForChanges() {
    if (App().settingsOpen) return;
    ForegroundInfo info = GetForegroundInfo();
    if (!info.hwnd) return;
    if (!App().lastForeground) {
        App().lastForeground = info.hwnd;
        App().lastHKL = info.hkl;
        CancelPendingLanguageChange();
        return;
    }
    if (info.hwnd != App().lastForeground) {
        App().lastForeground = info.hwnd;
        if (App().settings.showOnAppSwitch) {
            CancelPendingLanguageChange();
            App().lastHKL = info.hkl;
            Osd().text = BuildText(info.hkl);
            ShowOSD(App().settings.autoDisplayMs);
            return;
        }
        // App switches stay quiet unless the active language itself differs.
        if (info.hkl == App().lastHKL) {
            CancelPendingLanguageChange();
            return;
        }
    }
    if (info.hkl == App().lastHKL) {
        if (Osd().debounceActive) CancelPendingLanguageChange();
        return;
    }
    if (Osd().debounceActive && Osd().pendingForeground == info.hwnd && Osd().pendingHKL == info.hkl) {
        return;
    }
    ScheduleLanguageChange(info.hwnd, info.hkl);
}

void CommitPendingLanguageChange() {
    if (App().hTray) KillTimer(App().hTray, TIMER_DEBOUNCE);
    if (!Osd().debounceActive) return;
    HWND pendingForeground = Osd().pendingForeground;
    HKL pendingHKL = Osd().pendingHKL;
    Osd().debounceActive = false;
    Osd().pendingForeground = nullptr;
    Osd().pendingHKL = nullptr;
    if (App().paused || App().settingsOpen) return;
    ForegroundInfo info = GetForegroundInfo();
    if (!info.hwnd) return;
    if (info.hwnd != pendingForeground || info.hkl != pendingHKL) {
        // The foreground state moved again while waiting; evaluate the latest sample.
        PollForChanges();
        return;
    }
    if (pendingHKL == App().lastHKL) return;
    App().lastForeground = info.hwnd;
    App().lastHKL = pendingHKL;
    Osd().text = BuildText(pendingHKL);
    ShowOSD(App().settings.autoDisplayMs);
}

void ShowCurrentLanguageOSD() {
    CancelPendingLanguageChange();
    ForegroundInfo info = GetForegroundInfo();
    App().lastForeground = info.hwnd;
    App().lastHKL = info.hkl;
    Osd().text = BuildText(info.hkl);
    ShowOSD(App().settings.hotkeyDisplayMs);
}

} // namespace languageosd
