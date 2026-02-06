@echo off
setlocal enabledelayedexpansion

set UF2_FILE=%1
set VOLUME_NAME=RP2350

:: Find drive by volume label
for /f "tokens=1" %%d in ('wmic logicaldisk where "VolumeName='%VOLUME_NAME%'" get DeviceID 2^>nul ^| findstr :') do (
    set DRIVE=%%d
)

if not defined DRIVE (
    echo ERROR: Pico not found. Make sure it's in BOOTSEL mode ^(volume: %VOLUME_NAME%^)
    exit /b 1
)

echo Found Pico at %DRIVE%
echo Copying %UF2_FILE% to %DRIVE%\
copy /y "%UF2_FILE%" "%DRIVE%\"

if %ERRORLEVEL% equ 0 (
    echo Upload successful!
) else (
    echo Upload failed!
    exit /b 1
)
