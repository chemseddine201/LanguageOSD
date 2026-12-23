#pragma once

#include "app/platform.hpp"
#include <shellapi.h>
#include "app/settings_types.hpp"

namespace languageosd {

// Shared application-wide state. Always access it through App(): the instance
// is constructed on first use (thread-safe since C++11) instead of relying on
// cross-translation-unit static initialization order.
struct AppState {
    HINSTANCE hInst = nullptr;
    HWND hOSD = nullptr;
    HWND hTray = nullptr;
    HWND hSettings = nullptr;
    HICON hTrayIcon = nullptr;
    HICON hIconLarge = nullptr;
    HICON hIconSmall = nullptr;
    NOTIFYICONDATAW nid = {};
    UINT msgTaskbarCreated = 0;
    bool paused = false;
    bool hotkeyRegistered = false;
    bool settingsOpen = false;
    bool updatingUi = false;
    HKL lastHKL = nullptr;
    HWND lastForeground = nullptr;
    Settings settings;
    Settings settingsPending; // edited live in the settings panel
    Settings settingsBackup;  // snapshot for Cancel
};

AppState& App();

} // namespace languageosd
