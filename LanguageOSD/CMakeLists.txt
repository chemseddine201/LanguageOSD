cmake_minimum_required(VERSION 3.16)
project(LanguageOSD LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(LanguageOSD WIN32
    src/main.cpp
    src/app/app_state.cpp
    src/app/language.cpp
    src/app/settings_store.cpp
    src/osd/osd.cpp
    src/tray/tray.cpp
    src/ui/custom_controls.cpp
    src/ui/ui_draw.cpp
    src/ui/settings_window.cpp
    src/ui/ui_metrics.cpp
    src/ui/ui_theme.cpp
    res/app.rc
)
target_include_directories(LanguageOSD PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(LanguageOSD PRIVATE
    user32 gdi32 gdiplus shell32 shcore
)

if(MSVC)
    target_compile_options(LanguageOSD PRIVATE /W4 /permissive-)
else()
    target_compile_options(LanguageOSD PRIVATE -Wall -municode)
    target_link_options(LanguageOSD PRIVATE -municode)
endif()
