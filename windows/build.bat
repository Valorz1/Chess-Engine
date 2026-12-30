@echo off
rem Builds windows\chess.exe and copies the assets next to it.
rem "build.bat test" builds and runs the tests instead.
rem Needs Visual Studio with the "Desktop development with C++" workload.
setlocal
cd /d "%~dp0.."
set "RAYLIB=raylib-5.5_win64_msvc16"

set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
set "VS="
for /f "usebackq delims=" %%i in (`vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio with C++ tools was not found.& exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

if not exist build\obj mkdir build\obj

if /i "%~1"=="test" goto test

if not exist "build\%RAYLIB%\lib\raylib.lib" (
    echo Downloading raylib...
    curl -fL -o build\raylib.zip "https://github.com/raysan5/raylib/releases/download/5.5/%RAYLIB%.zip" || exit /b 1
    "%SystemRoot%\System32\tar.exe" -xf build\raylib.zip -C build || exit /b 1
)

rem The C++ runtime is linked in, so chess.exe runs on PCs without Visual Studio.
cl /nologo /MP /std:c++17 /EHsc /O2 /W3 /utf-8 /MT /I"build\%RAYLIB%\include" ^
    src\main.cpp src\engine\*.cpp src\ai\*.cpp src\ui\*.cpp /Fobuild\obj\ /Fewindows\chess.exe ^
    /link /LIBPATH:"build\%RAYLIB%\lib" raylib.lib opengl32.lib gdi32.lib winmm.lib user32.lib shell32.lib ^
    ucrt.lib /NODEFAULTLIB:libucrt.lib /NODEFAULTLIB:msvcrt.lib /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup || exit /b 1

xcopy assets windows\assets /E /I /Y /Q >nul || exit /b 1
echo Done: windows\chess.exe
exit /b 0

:test
if not exist build\testobj mkdir build\testobj
cl /nologo /std:c++17 /EHsc /O2 /W3 /utf-8 tests\perft.cpp src\engine\*.cpp /Fobuild\testobj\ /Febuild\perft.exe && build\perft.exe
rem Must stay the last line: "|| exit /b 1" would report success to the caller.
exit /b %errorlevel%
