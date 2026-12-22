@echo off
rem Builds the desktop simulator with the Visual Studio C++ build tools: sim\build\reefsim.exe
rem   build.bat          build
rem   build.bat run      build, then run it
rem   build.bat test     build sim\build\test\reefsim-test.exe and run the scripted self-test
rem                      (a separate exe, so it works while the simulator is open)
setlocal
set "VS="
set "VSPATH=%TEMP%\reefsim-vspath.txt"
"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%VSPATH%" 2>nul
if exist "%VSPATH%" set /p VS=<"%VSPATH%"
del "%VSPATH%" 2>nul
if not defined VS (
    echo Visual Studio C++ build tools not found.
    exit /b 1
)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
cd /d "%~dp0"
set "OUT=build"
set "EXE=reefsim.exe"
if /i "%1"=="test" set "OUT=build\test"
if /i "%1"=="test" set "EXE=reefsim-test.exe"
if not exist %OUT% mkdir %OUT%
rem the shared ReefNet library sits next to the PickleReef_V2 project
set "RN=..\..\..\ReefNet\src"
if not exist "%RN%\ReefNet.h" (
    echo ReefNet library not found at %RN%
    exit /b 1
)
cl /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /I..\lib\reef_core /I"%RN%" sim_main.cpp ..\lib\reef_core\*.cpp "%RN%\*.cpp" /Fo%OUT%\ /Fe%OUT%\%EXE% || exit /b 1
if /i "%1"=="run" %OUT%\%EXE%
if /i "%1"=="test" %OUT%\%EXE% --test
