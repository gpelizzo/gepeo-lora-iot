# Script pour télécharger les fichiers HAL STM32WL
# Exécuter depuis le répertoire racine du projet

$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $projectRoot) {
    $projectRoot = Get-Location
}

Write-Host "Téléchargement des fichiers HAL STM32WL..." -ForegroundColor Cyan
Write-Host "Répertoire projet: $projectRoot"

# Créer un répertoire temporaire
$tempDir = Join-Path $env:TEMP "stm32wl_hal_temp"
if (Test-Path $tempDir) {
    Remove-Item -Recurse -Force $tempDir
}
New-Item -ItemType Directory -Path $tempDir | Out-Null

# Télécharger CMSIS Core
Write-Host "`nTéléchargement CMSIS Core..." -ForegroundColor Yellow
$cmsisCoreUrl = "https://github.com/ARM-software/CMSIS_5/archive/refs/heads/develop.zip"
$cmsisCoreZip = Join-Path $tempDir "cmsis_core.zip"
Invoke-WebRequest -Uri $cmsisCoreUrl -OutFile $cmsisCoreZip
Expand-Archive -Path $cmsisCoreZip -DestinationPath $tempDir

$cmsisSrc = Join-Path $tempDir "CMSIS_5-develop\CMSIS\Core\Include\*"
$cmsisDst = Join-Path $projectRoot "drivers\CMSIS\Include"
Copy-Item -Path $cmsisSrc -Destination $cmsisDst -Recurse -Force
Write-Host "  CMSIS Core copié vers drivers/CMSIS/Include/" -ForegroundColor Green

# Télécharger CMSIS Device STM32WL
Write-Host "`nTéléchargement CMSIS Device STM32WL..." -ForegroundColor Yellow
$cmsisDeviceUrl = "https://github.com/STMicroelectronics/cmsis_device_wl/archive/refs/heads/main.zip"
$cmsisDeviceZip = Join-Path $tempDir "cmsis_device.zip"
Invoke-WebRequest -Uri $cmsisDeviceUrl -OutFile $cmsisDeviceZip
Expand-Archive -Path $cmsisDeviceZip -DestinationPath $tempDir

$deviceSrc = Join-Path $tempDir "cmsis_device_wl-main\Include\*"
$deviceDst = Join-Path $projectRoot "drivers\CMSIS\Device\ST\STM32WLxx\Include"
Copy-Item -Path $deviceSrc -Destination $deviceDst -Recurse -Force
Write-Host "  CMSIS Device copié vers drivers/CMSIS/Device/ST/STM32WLxx/Include/" -ForegroundColor Green

# Télécharger STM32WL HAL Driver
Write-Host "`nTéléchargement STM32WL HAL Driver..." -ForegroundColor Yellow
$halUrl = "https://github.com/STMicroelectronics/stm32wlxx_hal_driver/archive/refs/heads/main.zip"
$halZip = Join-Path $tempDir "hal_driver.zip"
Invoke-WebRequest -Uri $halUrl -OutFile $halZip
Expand-Archive -Path $halZip -DestinationPath $tempDir

$halIncSrc = Join-Path $tempDir "stm32wlxx_hal_driver-main\Inc\*"
$halIncDst = Join-Path $projectRoot "drivers\STM32WLxx_HAL\Inc"
Copy-Item -Path $halIncSrc -Destination $halIncDst -Recurse -Force
Write-Host "  HAL Inc copié vers drivers/STM32WLxx_HAL/Inc/" -ForegroundColor Green

$halSrcSrc = Join-Path $tempDir "stm32wlxx_hal_driver-main\Src\*"
$halSrcDst = Join-Path $projectRoot "drivers\STM32WLxx_HAL\Src"
Copy-Item -Path $halSrcSrc -Destination $halSrcDst -Recurse -Force
Write-Host "  HAL Src copié vers drivers/STM32WLxx_HAL/Src/" -ForegroundColor Green

# Nettoyage
Write-Host "`nNettoyage..." -ForegroundColor Yellow
Remove-Item -Recurse -Force $tempDir

Write-Host "`nTerminé! Les fichiers HAL ont été installés." -ForegroundColor Green
Write-Host "Tu peux maintenant compiler le projet avec: cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake" -ForegroundColor Cyan
