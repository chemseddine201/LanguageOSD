#pragma once

#include "app/platform.hpp"

namespace languageosd {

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
    RECT rcPause, rcAppSwitch;
    RECT rcPosition, rcPicker, rcPositionText;
    RECT rcAppearance;
    RECT rcOpacitySlider, rcOpacityEdit, rcOpacityUnit;
    RECT rcFontEdit, rcFontSpin, rcFontUnit;
    RECT rcBgSwatch, rcBgText, rcBgBtn;
    RECT rcFgSwatch, rcFgText, rcFgBtn;
    RECT rcReset, rcCancel, rcApply, rcOk;
};

// Shared metrics for the settings window, constructed on first use.
UiMetrics& Ui();

RECT MakeRect(int l, int t, int r, int b);
void ComputeMetricsFor(int clientW, int clientH, int dpi);
void ComputeMinClientSize(int dpi, int& outW, int& outH);

} // namespace languageosd
