# SAMD51 Settings Manager

Application web Flutter pour gérer les paramètres du SAMD51 via USB CDC.

## Prérequis

- Flutter SDK installé
- Navigateur web compatible WebUSB (Chrome, Edge, Opera)
- HTTPS ou localhost (requis par WebUSB)

## Installation

```bash
cd samd51_settings_web
flutter pub get
```

## Utilisation

### Démarrer l'application

```bash
flutter run -d chrome
```

Ou pour un serveur web local:

```bash
flutter run -d web-server --web-port=8080
```

### Connexion au SAMD51

1. Cliquer sur **"Connect USB"**
2. Sélectionner le périphérique SAMD51 dans la popup du navigateur
3. Une fois connecté, le statut "Connected" s'affiche

### Lire les paramètres

1. Cliquer sur **"Read Settings"**
2. Les champs de formulaire sont automatiquement remplis avec les valeurs actuelles

### Modifier et écrire les paramètres

1. Modifier les valeurs dans les champs de formulaire
2. Cliquer sur **"Write Settings"**
3. Vérifier le message de confirmation

## Protocole de communication

L'application communique avec le SAMD51 via USB CDC en utilisant:

- **Commande 'G'**: Lire les paramètres (retourne un JSON)
- **Commande 'S' + JSON + '\n'**: Écrire les paramètres (retourne "OK" ou "ERROR")

## Paramètres supportés

- **Device ID**: Identifiant unique du device
- **Device Name**: Nom du device
- **WiFi SSID**: Nom du réseau WiFi
- **WiFi Password**: Mot de passe WiFi
- **WiFi Timeout**: Timeout de connexion WiFi (secondes)
- **API Host**: Adresse IP de l'API
- **API Port**: Port de l'API
- **RF TX Power**: Puissance d'émission RF (dBm)

## Limitations

- WebUSB nécessite une connexion HTTPS (ou localhost pour développement)
- Navigateurs supportés: Chrome, Edge, Opera (pas Firefox/Safari)
- L'utilisateur doit manuellement autoriser l'accès USB à chaque connexion

## Build pour production

```bash
flutter build web --release
```

Les fichiers seront générés dans `build/web/`

## Dépannage

### Le périphérique n'apparaît pas

- Vérifier que le SAMD51 est branché et reconnu par le système
- S'assurer que le périphérique implémente bien le profil CDC
- Vérifier les permissions USB

### Erreur de connexion

- Vérifier que le port série n'est pas déjà utilisé par un autre programme
- Relancer le navigateur
- Débrancher/rebrancher le périphérique

### Timeout lors de la lecture/écriture

- Vérifier que le firmware du SAMD51 répond correctement aux commandes 'G' et 'S'
- Augmenter les timeouts dans `usb_cdc_service.dart` si nécessaire
