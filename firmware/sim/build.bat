@echo off
rem Builds the desktop simulator with the Visual Studio C++ build tools: sim\build\reefsim.exe (a window; --console for the console view)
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
rem U8g2 (the OLED graphics library) from PlatformIO's copy: build the firmware once (pio run) to fetch it.
rem Its C sources are compiled once into build\u8g2.lib (the fonts file alone is 40 MB); delete that to rebuild it.
set "U8G2=..\.pio\libdeps\esp32s3\U8g2\src"
if not exist "%U8G2%\clib\u8g2.h" (
    echo U8g2 not found at %U8G2%: run "pio run" in the firmware folder once to download it
    exit /b 1
)
if not exist build\u8g2.lib (
    echo Building U8g2 once...
    if not exist build\u8g2 mkdir build\u8g2
    cl /nologo /c /O2 /W0 /I"%U8G2%\clib" "%U8G2%\clib\*.c" /Fobuild\u8g2\ >nul || exit /b 1
    lib /nologo /out:build\u8g2.lib build\u8g2\*.obj || exit /b 1
)
rem Dear ImGui (the simulator window, sim\imgui, MIT licence): compiled once into build\imgui.lib the same way
if not exist build\imgui.lib (
    echo Building Dear ImGui once...
    if not exist build\imgui mkdir build\imgui
    cl /nologo /c /std:c++17 /EHsc /O2 /W0 /Iimgui imgui\*.cpp /Fobuild\imgui\ >nul || exit /b 1
    lib /nologo /out:build\imgui.lib build\imgui\*.obj || exit /b 1
)
cl /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /I..\lib\reef_core /I"%RN%" /I"%U8G2%" /Iimgui sim_main.cpp gui.cpp ..\lib\reef_core\*.cpp "%RN%\*.cpp" build\u8g2.lib build\imgui.lib /Fo%OUT%\ /Fe%OUT%\%EXE% || exit /b 1
if /i "%1"=="run" %OUT%\%EXE%
if /i "%1"=="test" %OUT%\%EXE% --test
