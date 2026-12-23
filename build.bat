@echo off
setlocal enabledelayedexpansion

REM Navigate to the repository root (folder containing this script)
cd /d "%~dp0"

REM Setup Visual Studio 2026 Developer Environment
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"

REM Run CMake to generate build files
cmake -G "Visual Studio 18 2026" -A x64 .

REM Build the project using MSVC
msbuild LanguageOSD.slnx /p:Configuration=Release /m

REM Run the executable
Release\LanguageOSD.exe
