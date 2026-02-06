# Script PowerShell pour redémarrer un périphérique USB
# Nécessite des privilèges administrateur

# Lister tous les périphériques USB
Write-Host "Périphériques USB connectés:" -ForegroundColor Cyan
$usbDevices = Get-PnpDevice -Class USB | Where-Object {$_.Status -eq "OK"}
$usbDevices | Format-Table -AutoSize FriendlyName, InstanceId, Status

# Trouver les périphériques CDC/Serial
Write-Host "`nPériphériques CDC/Serial:" -ForegroundColor Cyan
$cdcDevices = Get-PnpDevice | Where-Object {
    $_.FriendlyName -like "*USB Serial*" -or
    $_.FriendlyName -like "*CDC*" -or
    $_.Class -eq "Ports" -and $_.Status -eq "OK"
}
$cdcDevices | Format-Table -AutoSize FriendlyName, InstanceId, Status

# Si vous connaissez le nom exact ou une partie du nom:
# Exemple: $deviceName = "USB Serial Device"
Write-Host "`nPour redémarrer un périphérique spécifique:" -ForegroundColor Yellow
Write-Host "Utilisez: Disable-PnpDevice -InstanceId 'INSTANCE_ID' -Confirm:`$false" -ForegroundColor Gray
Write-Host "Puis:     Enable-PnpDevice -InstanceId 'INSTANCE_ID' -Confirm:`$false" -ForegroundColor Gray

# Fonction pour redémarrer un périphérique par son nom
function Restart-USBDevice {
    param(
        [string]$FriendlyName
    )

    $device = Get-PnpDevice | Where-Object {$_.FriendlyName -like "*$FriendlyName*" -and $_.Status -eq "OK"}

    if ($device) {
        Write-Host "`nRedémarrage de: $($device.FriendlyName)" -ForegroundColor Green
        Write-Host "Instance ID: $($device.InstanceId)" -ForegroundColor Gray

        # Désactiver
        Disable-PnpDevice -InstanceId $device.InstanceId -Confirm:$false
        Write-Host "  Désactivé..." -ForegroundColor Yellow
        Start-Sleep -Seconds 2

        # Réactiver
        Enable-PnpDevice -InstanceId $device.InstanceId -Confirm:$false
        Write-Host "  Réactivé!" -ForegroundColor Green
    } else {
        Write-Host "Périphérique non trouvé: $FriendlyName" -ForegroundColor Red
    }
}

# Exemple d'utilisation:
# Restart-USBDevice -FriendlyName "USB Serial"
# Ou décommentez la ligne suivante et modifiez le nom:
# Restart-USBDevice -FriendlyName "SAMD51"

Write-Host "`n--- Instructions ---" -ForegroundColor Cyan
Write-Host "1. Trouvez l'InstanceId de votre périphérique dans la liste ci-dessus"
Write-Host "2. Exécutez les commandes de redémarrage ou utilisez la fonction Restart-USBDevice"
Write-Host "3. IMPORTANT: Ce script doit être exécuté en tant qu'Administrateur"
