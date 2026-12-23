#pragma once

#include "app/platform.hpp"

namespace languageosd {

HICON LoadAppIcon(int cx, int cy);
bool AddTrayIcon();

// Window procedure for the hidden tray message window.
LRESULT CALLBACK TrayWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

} // namespace languageosd
