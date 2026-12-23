#include "ui/ui_theme.hpp"

#include <cwchar>

namespace languageosd {
namespace {

HFONT CreatePointFont(int pointSize, int weight, int dpi) {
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

} // namespace

UiTheme& Theme() {
    static UiTheme instance;
    return instance;
}

void RecreateUIFonts(int dpi) {
    UiTheme& t = Theme();
    if (t.normal) DeleteObject(t.normal);
    if (t.semibold) DeleteObject(t.semibold);
    if (t.title) DeleteObject(t.title);
    if (t.subtitle) DeleteObject(t.subtitle);
    if (t.section) DeleteObject(t.section);
    if (t.name) DeleteObject(t.name);

    t.normal = CreatePointFont(9, FW_NORMAL, dpi);
    t.semibold = CreatePointFont(9, FW_SEMIBOLD, dpi);
    t.title = CreatePointFont(14, FW_SEMIBOLD, dpi);
    t.subtitle = CreatePointFont(9, FW_NORMAL, dpi);
    t.section = CreatePointFont(10, FW_SEMIBOLD, dpi);
    t.name = CreatePointFont(12, FW_SEMIBOLD, dpi);
}

void ReleaseUiTheme() {
    UiTheme& t = Theme();
    if (t.normal) { DeleteObject(t.normal); t.normal = nullptr; }
    if (t.semibold) { DeleteObject(t.semibold); t.semibold = nullptr; }
    if (t.title) { DeleteObject(t.title); t.title = nullptr; }
    if (t.subtitle) { DeleteObject(t.subtitle); t.subtitle = nullptr; }
    if (t.section) { DeleteObject(t.section); t.section = nullptr; }
    if (t.name) { DeleteObject(t.name); t.name = nullptr; }
    if (t.cardBrush) { DeleteObject(t.cardBrush); t.cardBrush = nullptr; }
}

} // namespace languageosd
