@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
if not defined QT_ROOT set "QT_ROOT=D:\Tool\Qt\6.12.1\mingw_64"
if not defined GCC_ROOT set "GCC_ROOT=D:\Tool\GCC\mingw1510_64"
set "PATH=%QT_ROOT%\bin;%GCC_ROOT%\bin;%PATH%"
if not exist build\tmp mkdir build\tmp
set "TEMP=%CD%\build\tmp"
set "TMP=%TEMP%"
cmake --preset desktop || exit /b 1
cmake --build --preset desktop || exit /b 1
if /i "%~1"=="test" (
    ctest --test-dir build\desktop --output-on-failure
) else (
    start "" "build\desktop\Cloudscreen.exe"
)
exit /b %errorlevel%
