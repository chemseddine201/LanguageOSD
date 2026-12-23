#include "ui/ui_metrics.hpp"

#include <cmath>

namespace languageosd {
namespace {

void ComputeMetricsInto(UiMetrics& m, int clientW, int clientH, int dpi) {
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
    int displayH = titleBlock + 3 * m.rowH + 2 * m.rowGap + m.rowGap + 2 * m.chkH + S(4) + m.cardPadY;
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
    m.rcAppSwitch = MakeRect(innerL, chkY + m.chkH + S(4), innerR, chkY + 2 * m.chkH + S(4));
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

} // namespace

UiMetrics& Ui() {
    static UiMetrics instance = {};
    return instance;
}

RECT MakeRect(int l, int t, int r, int b) {
    RECT rc = { l, t, r, b };
    return rc;
}

void ComputeMetricsFor(int clientW, int clientH, int dpi) {
    ComputeMetricsInto(Ui(), clientW, clientH, dpi);
}

void ComputeMinClientSize(int dpi, int& outW, int& outH) {
    float s = dpi / 96.0f;
    int cw = (int)lroundf(520.0f * s);
    UiMetrics m{};
    ComputeMetricsInto(m, cw, 0, dpi);
    outW = m.minClientW;
    outH = m.minClientH;
}

} // namespace languageosd
