# Redémarrage du périphérique SAMD51
$instanceId = "USB\VID_239A&PID_8014&MI_00\8&5340B80&0&0000"

Write-Host "Redémarrage du périphérique SAMD51 (COM23)..." -ForegroundColor Cyan

try {
    # Désactiver
    Disable-PnpDevice -InstanceId $instanceId -Confirm:$false -ErrorAction Stop
    Write-Host "  Désactivé" -ForegroundColor Yellow
    Start-Sleep -Seconds 2

    # Réactiver
    Enable-PnpDevice -InstanceId $instanceId -Confirm:$false -ErrorAction Stop
    Write-Host "  Réactivé!" -ForegroundColor Green
    Write-Host "Périphérique redémarré avec succès" -ForegroundColor Green
} catch {
    Write-Host "Erreur: $_" -ForegroundColor Red
    Write-Host "Ce script nécessite des privilèges Administrateur" -ForegroundColor Yellow
}
