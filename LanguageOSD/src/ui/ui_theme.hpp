#pragma once

#include "app/platform.hpp"

namespace languageosd {

struct UiTheme {
    HFONT normal = nullptr;
    HFONT semibold = nullptr;
    HFONT title = nullptr;
    HFONT subtitle = nullptr;
    HFONT section = nullptr;
    HFONT name = nullptr;
    HBRUSH cardBrush = nullptr;
};

// Shared GDI fonts and brushes, constructed on first use.
UiTheme& Theme();

void RecreateUIFonts(int dpi);
void ReleaseUiTheme();

} // namespace languageosd
