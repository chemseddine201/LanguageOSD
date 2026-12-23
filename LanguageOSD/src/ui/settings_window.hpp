#pragma once

#include "app/platform.hpp"

namespace languageosd {

// Opens (or re-activates) the settings panel.
void OpenSettings();

// Window procedure for the settings panel.
LRESULT CALLBACK SettingsWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

} // namespace languageosd
