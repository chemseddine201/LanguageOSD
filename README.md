# LanguageOSD

Windows 10+ C++ Win32 desktop utility that detects keyboard-language (HKL) changes in the active foreground window and shows a semi-transparent, topmost, click-through OSD overlay with the new language. Every display option can be tuned in a modern settings panel with a live preview.

## Features

- **Detection**: Polls the foreground window's keyboard layout every ~120 ms via timer. The layout is read from the foreground window's thread, so each application's active input language is reported correctly (not this app's own thread).
- **Triggers**: Shows when the keyboard language actually changes; app switches stay quiet by default (enable **Show OSD when switching between apps** to show on every app switch). Never flashes on startup.
- **Debounced language detection**: Language changes are compared against the previous layout and debounced by 250 ms, so switching rapidly between several languages shows only the settled final language, and returning to the previous language shows nothing.
- **Hotkey**: `Ctrl+Alt+O` shows the current language using the configured hotkey duration.
- **Language display**: Short code (ISO 639) + full native name.
- **OSD window**: `WS_POPUP` + layered, topmost, toolwindow, transparent, no-activate, click-through.
- **Rapid re-switch**: Updates text immediately and resets the display timer.
- **Custom logo**: Multi-resolution blue-to-violet app icon is embedded in the executable and used for the window, settings panel and notification-area icon.
- **Tray icon**: Right-click menu with:
  - `Show current language`
  - `Show duration` submenu with presets (1, 2, 3, 5, 8, 10 s)
  - `Pause / Resume detection`
  - `Settings…`
  - `Exit`
  - Double-click opens the settings panel. The icon is re-registered automatically if Explorer restarts.
- **Settings panel**: Resizable, DPI-aware, always opens cleanly and stays responsive:
  - Display: window-switch time, hotkey time and poll interval (numeric input with `+` / `−` steppers)
  - Position: 3×3 location picker (per monitor work area)
  - Appearance: opacity slider (10–100 %) with numeric entry, font size (8–200 px), background and text colors with hex readout and color picker
  - Extra: Pause detection on startup, and opt-in OSD display when switching between apps
  - Live preview overlay while editing; **Apply** saves without closing, **OK** saves and closes, **Cancel** / title-bar close reverts unsaved changes, **Reset** restores defaults
- **Persistence**: All settings stored in `HKCU\Software\LanguageOSD`.
- **Single instance**: Mutex prevents multiple instances.
- **No console/taskbar**: Pure GUI application.

## Build Instructions

### Prerequisites
- CMake 3.16+
- Visual Studio 2022 or later (or Visual Studio Build Tools) with C++ workload
- Windows SDK

### Build with Visual Studio (MSVC)

Visual Studio 2026 Build Tools is located at:
`C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools`

From the repository root:

```bat
build.bat
```

Or manually:

```bat
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"
cmake -G "Visual Studio 18 2026" -A x64 -B build .
msbuild "build\LanguageOSD.slnx" /p:Configuration=Release /m
```

The resulting executable is `Release\LanguageOSD.exe` for an in-source build
(if you configure the separate `build` directory instead, it is
`build\Release\LanguageOSD.exe`).

### Build with MinGW-w64

```bash
mkdir build && cd build
cmake -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ..
mingw32-make -j4
```

### Run

```bat
Release\LanguageOSD.exe
```

## Usage

- The application runs silently in the system tray with its own logo icon (no console window, no taskbar entry).
- Switch keyboard languages with `Alt+Shift` or `Win+Space` in any application: a semi-transparent overlay appears showing the new language for the configured time (default 2 s) and fades out. Switching between applications does not show the overlay unless their active language differs, or you enable **Show OSD when switching between apps** in Settings.
- `Ctrl+Alt+O` immediately shows the current language (default 1 s).
- Right-click the tray icon to show the current language, pick a display duration, pause/resume detection, open `Settings…`, or `Exit`.
- In the settings panel, changes preview live on the overlay; use `Apply` to keep the panel open, `OK` to save and close, or `Cancel` to discard.
- Settings are saved under `HKCU\Software\LanguageOSD`.

## Tests

The UI characterization script exercises startup, hotkey, live preview, all
settings controls, registry persistence, tray commands, and Explorer restart
handling against the built executable:

```powershell
powershell -ExecutionPolicy Bypass -File tests\characterization.ps1
```

## Project Structure

```
repository root/
├── .gitignore
├── CMakeLists.txt
├── build.bat
├── README.md
├── res/
│   ├── app.rc
│   └── app.ico
├── src/
│   ├── main.cpp                  # wWinMain, window classes, lifecycle
│   ├── app/                      # state, settings persistence, language helpers
│   │   ├── app_constants.hpp
│   │   ├── app_state.cpp / .hpp
│   │   ├── language.cpp / .hpp
│   │   ├── platform.hpp
│   │   ├── settings_store.cpp / .hpp
│   │   ├── settings_types.hpp
│   │   └── util.hpp
│   ├── osd/                      # overlay rendering, fade, preview, detection
│   │   └── osd.cpp / .hpp
│   ├── tray/                     # tray icon, menu, timers
│   │   └── tray.cpp / .hpp
│   └── ui/                       # settings panel, custom controls, theme
│       ├── custom_controls.cpp / .hpp
│       ├── settings_window.cpp / .hpp
│       ├── ui_draw.cpp / .hpp
│       ├── ui_metrics.cpp / .hpp
│       └── ui_theme.cpp / .hpp
└── tests/
    └── characterization.ps1
```

## License

MIT
