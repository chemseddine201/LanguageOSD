#pragma once

#include "app/platform.hpp"

namespace languageosd {

// Fonts and geometry.
void RecreateOSDFont();
void ReleaseOSDFont();
void ApplyOSDRegion();
void UpdateOSDPosition();

// Visibility and fade-out lifecycle.
void ShowOSD(int displayMs);
void StartFade();
void TickFade();

// Window procedure for the OSD overlay window.
LRESULT CALLBACK OsdWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Live preview while the settings panel is open.
void ApplySettingsToOSD();
void ShowPreviewOSD();
void HidePreviewOSD();

// Language-change detection and hotkey display.
void PollForChanges();
void CommitPendingLanguageChange();
void CancelPendingLanguageChange();
void ShowCurrentLanguageOSD();

} // namespace languageosd
