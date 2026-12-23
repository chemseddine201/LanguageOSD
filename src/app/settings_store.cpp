#include "app/settings_store.hpp"

#include "app/app_constants.hpp"
#include "app/util.hpp"

namespace languageosd {

void SaveSettings(const Settings& settings) {
    HKEY hKey;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExW(hKey, L"AutoDisplayMs", 0, REG_DWORD, (const BYTE*)&settings.autoDisplayMs, sizeof(DWORD));
    RegSetValueExW(hKey, L"HotkeyDisplayMs", 0, REG_DWORD, (const BYTE*)&settings.hotkeyDisplayMs, sizeof(DWORD));
    RegSetValueExW(hKey, L"PollIntervalMs", 0, REG_DWORD, (const BYTE*)&settings.pollIntervalMs, sizeof(DWORD));
    RegSetValueExW(hKey, L"Location", 0, REG_DWORD, (const BYTE*)&settings.location, sizeof(DWORD));
    RegSetValueExW(hKey, L"Opacity", 0, REG_DWORD, (const BYTE*)&settings.opacity, sizeof(DWORD));
    RegSetValueExW(hKey, L"FontSize", 0, REG_DWORD, (const BYTE*)&settings.fontSize, sizeof(DWORD));
    RegSetValueExW(hKey, L"BgColor", 0, REG_DWORD, (const BYTE*)&settings.bgColor, sizeof(DWORD));
    RegSetValueExW(hKey, L"FontColor", 0, REG_DWORD, (const BYTE*)&settings.fontColor, sizeof(DWORD));
    DWORD pause = settings.pauseOnStartup ? 1 : 0;
    RegSetValueExW(hKey, L"PauseOnStartup", 0, REG_DWORD, (const BYTE*)&pause, sizeof(DWORD));
    DWORD appSwitch = settings.showOnAppSwitch ? 1 : 0;
    RegSetValueExW(hKey, L"ShowOnAppSwitch", 0, REG_DWORD, (const BYTE*)&appSwitch, sizeof(DWORD));
    RegCloseKey(hKey);
}

void LoadSettings(Settings& settings) {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return;
    auto readDword = [&](const wchar_t* name, DWORD& out, bool& found) {
        DWORD type = 0, cb = sizeof(DWORD);
        LONG res = RegQueryValueExW(hKey, name, nullptr, &type, (LPBYTE)&out, &cb);
        found = (res == ERROR_SUCCESS);
    };
    DWORD v = 0; bool found = false;
    readDword(L"AutoDisplayMs", v, found); if (found && v > 0) settings.autoDisplayMs = ClampInt((int)v, SHOWTIME_MIN, SHOWTIME_MAX);
    readDword(L"HotkeyDisplayMs", v, found); if (found && v > 0) settings.hotkeyDisplayMs = ClampInt((int)v, HOTKEYTIME_MIN, HOTKEYTIME_MAX);
    readDword(L"PollIntervalMs", v, found); if (found && v > 0) settings.pollIntervalMs = ClampInt((int)v, POLL_MIN, POLL_MAX);
    readDword(L"Location", v, found); if (found && v < LOCATION_COUNT) settings.location = (int)v;
    readDword(L"Opacity", v, found); if (found && v > 0 && v <= 100) settings.opacity = ClampInt((int)v, OPACITY_MIN, OPACITY_MAX);
    readDword(L"FontSize", v, found); if (found && v > 0 && v <= FONTSIZE_MAX) settings.fontSize = ClampInt((int)v, FONTSIZE_MIN, FONTSIZE_MAX);
    readDword(L"BgColor", v, found); if (found) settings.bgColor = (COLORREF)v;
    readDword(L"FontColor", v, found); if (found) settings.fontColor = (COLORREF)v;
    readDword(L"PauseOnStartup", v, found); if (found) settings.pauseOnStartup = (v != 0);
    readDword(L"ShowOnAppSwitch", v, found); if (found) settings.showOnAppSwitch = (v != 0);
    RegCloseKey(hKey);
}

} // namespace languageosd
