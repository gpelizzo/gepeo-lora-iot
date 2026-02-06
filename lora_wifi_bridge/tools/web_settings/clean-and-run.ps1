# Script to clean everything and run Flutter with fresh build

Write-Host "================================================" -ForegroundColor Cyan
Write-Host "CLEAN AND RUN FLUTTER WEB APPLICATION" -ForegroundColor Cyan
Write-Host "================================================" -ForegroundColor Cyan
Write-Host ""

# 1. Kill all Dart and Chrome processes
Write-Host "[1/6] Killing all Dart and Chrome processes..." -ForegroundColor Yellow
taskkill /F /IM dart.exe 2>$null
taskkill /F /IM chrome.exe 2>$null
Start-Sleep -Seconds 2

# 2. Delete .dart_tool folder
Write-Host "[2/6] Deleting .dart_tool folder..." -ForegroundColor Yellow
if (Test-Path ".dart_tool") {
    Remove-Item -Path ".dart_tool" -Recurse -Force
}

# 3. Delete build folder
Write-Host "[3/6] Deleting build folder..." -ForegroundColor Yellow
if (Test-Path "build") {
    Remove-Item -Path "build" -Recurse -Force
}

# 4. Flutter clean
Write-Host "[4/6] Running flutter clean..." -ForegroundColor Yellow
flutter clean

# 5. Flutter pub get
Write-Host "[5/6] Running flutter pub get..." -ForegroundColor Yellow
flutter pub get

# 6. Run Flutter
Write-Host "[6/6] Running flutter with fresh build..." -ForegroundColor Yellow
Write-Host ""
Write-Host "================================================" -ForegroundColor Green
Write-Host "APPLICATION STARTING WITH CLEAN BUILD" -ForegroundColor Green
Write-Host "================================================" -ForegroundColor Green
Write-Host ""
Write-Host "IMPORTANT:" -ForegroundColor Red
Write-Host "1. Open Chrome DevTools (F12)" -ForegroundColor Red
Write-Host "2. Go to Console tab" -ForegroundColor Red
Write-Host "3. Upload PSK file" -ForegroundColor Red
Write-Host "4. You MUST see: [DEBUG] Using WebFileApi..." -ForegroundColor Red
Write-Host ""

flutter run -d chrome
