@echo off
setlocal

set "DIST_DIR=%~dp0dist"
set "EXE=%DIST_DIR%\xash3d.exe"

if not exist "%EXE%" (
    echo [ERROR] Engine binary not found at "%EXE%".
    echo Run: python build.py --target game --sdl2 C:\path\to\SDL2
    exit /b 1
)

if not exist "%DIST_DIR%\valve" (
    echo [WARN] Missing "%DIST_DIR%\valve" assets folder. Copy your Half-Life "valve" folder into "dist\valve".
)

if not exist "%DIST_DIR%\cstrike" (
    echo [WARN] Missing "%DIST_DIR%\cstrike" assets folder. Copy your CS 1.6 "cstrike" folder into "dist\cstrike".
)

pushd "%DIST_DIR%"
"%EXE%" -game cstrike %*
popd
