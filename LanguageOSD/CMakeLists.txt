cmake_minimum_required(VERSION 3.16)
project(LanguageOSD LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -municode)
    add_link_options(-municode)
endif()

# Core application state, language detection helpers and settings persistence.
add_library(languageosd_app STATIC
    src/app/app_state.cpp
    src/app/language.cpp
    src/app/settings_store.cpp
)
target_include_directories(languageosd_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# OSD overlay window: rendering, fade lifecycle, live preview and detection loop.
add_library(languageosd_osd STATIC
    src/osd/osd.cpp
)
target_link_libraries(languageosd_osd PUBLIC languageosd_app)

# Settings panel, custom controls, layout metrics and shared theme resources.
add_library(languageosd_ui STATIC
    src/ui/custom_controls.cpp
    src/ui/settings_window.cpp
    src/ui/ui_draw.cpp
    src/ui/ui_metrics.cpp
    src/ui/ui_theme.cpp
)
target_link_libraries(languageosd_ui PUBLIC languageosd_app languageosd_osd)

# Tray icon, context menu and application timer dispatch.
add_library(languageosd_tray STATIC
    src/tray/tray.cpp
)
target_link_libraries(languageosd_tray PUBLIC languageosd_app languageosd_osd languageosd_ui)

add_executable(LanguageOSD WIN32
    src/main.cpp
    res/app.rc
)
target_link_libraries(LanguageOSD PRIVATE
    languageosd_tray
    languageosd_ui
    languageosd_osd
    languageosd_app
    user32
    gdi32
    gdiplus
    shell32
    shcore
    comdlg32
    comctl32
)
