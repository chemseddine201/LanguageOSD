#include "ui/custom_controls.hpp"

#include <cmath>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>

#include "app/app_constants.hpp"
#include "app/app_state.hpp"
#include "app/util.hpp"
#include "ui/ui_draw.hpp"
#include "ui/ui_metrics.hpp"
#include "ui/ui_theme.hpp"

using namespace Gdiplus;

namespace languageosd {
namespace {

struct ControlsState {
    HWND sliderCapture = nullptr;
    int pickerHover = -1;
};

ControlsState& Controls() {
    static ControlsState instance;
    return instance;
}

// Color swatch button.
static LRESULT CALLBACK SwatchProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, Theme().cardBrush);
        COLORREF c = (COLORREF)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        Graphics g(hdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath path;
        RectF rf(1.0f, 1.0f, (REAL)(rc.right - 2), (REAL)(rc.bottom - 2));
        AddRoundRect(path, rf, 5.0f * Ui().scale);
        SolidBrush fill(Color(255, GetRValue(c), GetGValue(c), GetBValue(c)));
        g.FillPath(&fill, &path);
        bool focused = (GetFocus() == hwnd);
        float penW = focused ? 2.0f : 1.0f;
        RectF borderRect(penW * 0.5f, penW * 0.5f, (REAL)rc.right - penW, (REAL)rc.bottom - penW);
        GraphicsPath borderPath;
        AddRoundRect(borderPath, borderRect, 5.0f * Ui().scale);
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
static int SliderThumbRadius(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int r = (int)lroundf(8.0f * Ui().scale);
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
        FillRect(hdc, &rc, Theme().cardBrush);
        int w = rc.right, h = rc.bottom;
        float s = Ui().scale;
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
        Controls().sliderCapture = hwnd;
        SetCapture(hwnd);
        SliderSetFromX(hwnd, GET_X_LPARAM(lParam));
        return 0;
    case WM_MOUSEMOVE:
        if (Controls().sliderCapture == hwnd) SliderSetFromX(hwnd, GET_X_LPARAM(lParam));
        return 0;
    case WM_LBUTTONUP:
        if (Controls().sliderCapture == hwnd) {
            SliderSetFromX(hwnd, GET_X_LPARAM(lParam));
            Controls().sliderCapture = nullptr;
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (Controls().sliderCapture == hwnd) Controls().sliderCapture = nullptr;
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
static void PickerGeometry(HWND hwnd, float& pad, float& gap, float& cw, float& ch) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    pad = 10.0f * Ui().scale;
    gap = 6.0f * Ui().scale;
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
        FillRect(hdc, &rc, Theme().cardBrush);
        float s = Ui().scale;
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
            else if (i == Controls().pickerHover) fillCol = Color(255, 0xDD, 0xE7, 0xF3);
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
        if (idx != Controls().pickerHover) {
            Controls().pickerHover = idx;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (Controls().pickerHover != -1) {
            Controls().pickerHover = -1;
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

} // namespace

void ResetCustomControlState() {
    Controls().sliderCapture = nullptr;
    Controls().pickerHover = -1;
}

void RegisterUiClasses() {
    auto reg = [](const wchar_t* name, WNDPROC proc) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = proc;
        wc.hInstance = App().hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = name;
        RegisterClassW(&wc);
    };
    reg(SWATCH_CLASS, SwatchProc);
    reg(SLIDER_CLASS, SliderProc);
    reg(PICKER_CLASS, PickerProc);
}


} // namespace languageosd
