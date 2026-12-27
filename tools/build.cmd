@echo off
setlocal
set VSLANG=1033
cd /d "%~dp0.."
if not defined VSCMD_VER (
    for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VSROOT=%%i"
)
if not defined VSCMD_VER call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo || exit /b 1
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE -DSPRIG_WINDOW_TEST=OFF %* || exit /b 1
cmake --build build --parallel 5 || exit /b 1
ctest --test-dir build --output-on-failure || exit /b 1
cmake --install build --prefix dist
