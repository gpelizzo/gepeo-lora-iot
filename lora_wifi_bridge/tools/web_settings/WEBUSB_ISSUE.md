# Problème WebUSB sur Windows

## Diagnostic

L'erreur `Failed to execute 'claimInterface' on 'USBDevice': Unable to claim interface` est causée par Windows qui réclame automatiquement l'interface CDC pour créer un port COM.

### Logs de debug:
```
Found 1 configuration(s)
Config 0: 2 interface(s)
  Interface 0: class 0x02 (CDC Communication)
  Interface 1: class 0x0a (CDC Data)
  -> Found CDC Data interface: 1
    Endpoint 1: bulk out
    Endpoint 1: bulk in
ERROR: Unable to claim interface
```

Le périphérique SAMD51 (VID_239A&PID_8014) apparaît comme **COM23** dans Windows.

## Solutions

### Solution 1: Installer le pilote WinUSB (Recommandé pour WebUSB)

1. Télécharger Zadig: https://zadig.akeo.ie/
2. Lancer Zadig en tant qu'Administrateur
3. Options > List All Devices
4. Sélectionner "USB Serial Device (Interface 1)" ou votre périphérique SAMD51
5. Remplacer le pilote par "WinUSB"
6. Cliquer sur "Replace Driver"

**⚠️ Attention:**
- Le port COM23 disparaîtra
- Le périphérique ne sera plus accessible via des applications Serial standard
- Pour restaurer, utilisez le Gestionnaire de périphériques > Mettre à jour le pilote > Parcourir > Choisir parmi les pilotes disponibles > USB Serial Device

### Solution 2: Utiliser l'API Web Serial (Alternative)

Puisque le périphérique expose déjà un port COM, utiliser Web Serial API au lieu de WebUSB:

**Avantages:**
- Pas besoin de changer de pilote
- Fonctionne directement avec COM23
- Plus simple à utiliser

**Implémentation:**
```dart
// Utiliser Web Serial API au lieu de WebUSB
import 'dart:js_interop';

extension type SerialPort._(JSObject _) implements JSObject {
  external JSPromise open(JSObject options);
  external JSPromise close();
  external ReadableStream readable;
  external WritableStream writable;
}

extension type Serial._(JSObject _) implements JSObject {
  external JSPromise requestPort(JSObject options);
}

extension type Navigator._(JSObject _) implements JSObject {
  external Serial get serial;
}
```

### Solution 3: Modifier le firmware SAMD51

Modifier le descripteur USB pour utiliser une classe personnalisée au lieu de CDC:
- Changer `bDeviceClass` de 0x02 (CDC) à 0xFF (Vendor Specific)
- Cela empêchera Windows de charger usbser.sys automatiquement

## Recommandation

Pour une application web destinée au grand public, **Solution 2 (Web Serial API)** est la meilleure option car:
- Aucune manipulation de pilote requise
- Fonctionne immédiatement
- Compatible avec l'usage normal du port série

Pour un usage spécialisé où WebUSB est requis, utilisez **Solution 1 (WinUSB)**.
