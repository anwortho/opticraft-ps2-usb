@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0\.."

set "CMAKE_EXE=C:\Program Files\CMake\bin\cmake.exe"
if not exist "%CMAKE_EXE%" (
    echo ERROR: Native Windows CMake was not found at "%CMAKE_EXE%".
    exit /b 1
)

if exist "psdevwindows\ps2sdk" (
    set "PS2DEV=%CD%\psdevwindows"
    set "PS2SDK=%CD%\psdevwindows\ps2sdk"
)

echo === [1/3] Building usb_aoa.irx (requires make + PS2SDK IOP toolchain) ===
where make >nul 2>nul
if errorlevel 1 (
    echo WARNING: 'make' not found in PATH. Build ps2_aoa_irx\usb_aoa.irx inside WSL2/MSYS2 first.
) else (
    make -C ps2_aoa_irx clean all
    if errorlevel 1 exit /b 1
)

echo === [2/3] Configuring OptiCraft Heritage PS2 (USB AOA Bridge) ===
"%CMAKE_EXE%" --preset ps2-usb-aoa-release
if errorlevel 1 exit /b 1

echo === [3/3] Building OptiCraft.elf ===
"%CMAKE_EXE%" --build --preset ps2-usb-aoa-release --parallel
if errorlevel 1 exit /b 1

echo.
echo Done! Copy bin\ps2\usb\MCBETA\ to mass:\MCBETA\ on your USB drive alongside assets.pak.
pause
