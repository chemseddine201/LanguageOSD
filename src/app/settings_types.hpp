#pragma once

#include "app/platform.hpp"

namespace languageosd {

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
    bool showOnAppSwitch = false;
};

} // namespace languageosd
