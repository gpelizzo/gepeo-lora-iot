# Firmware LoRa WiFi Bridge

Firmware pour Raspberry Pi Pico 2 (RP2350).

## Prérequis

- [Raspberry Pi Pico VS Code Extension](https://marketplace.visualstudio.com/items?itemName=raspberry-pi.raspberry-pi-pico)
- Pico SDK 2.2.0 (installé automatiquement par l'extension)

## Commandes de compilation

### Configuration du projet (première fois ou après modification du CMakeLists.txt)

```bash
cmake -B build -G Ninja
```

### Build (compilation)

```bash
ninja -C build
```

Ou via VSCode : `Ctrl+Shift+B` (tâche "Compile Project")

### Clean (nettoyage)

Pour nettoyer les fichiers compilés :

```bash
ninja -C build clean
```

Pour un clean complet (suppression du dossier build) :

```bash
rm -rf build
```

Après un clean complet, relancer la configuration cmake avant le build.

### Fichiers générés

Après compilation, les fichiers de sortie se trouvent dans `build/` :
- `lora_wifi_bridge.uf2` - fichier pour flasher via USB (drag & drop)
- `lora_wifi_bridge.elf` - fichier pour debug
- `lora_wifi_bridge.hex` - fichier pour flasher via J-Link

## Flash via J-Link

### Prérequis J-Link

- J-Link installé : `C:\Program Files\SEGGER\JLink_V874a`
- Connexion SWD entre J-Link et Pico 2

### Commande de flash

Via Ninja (compile et flash automatiquement) :

```bash
ninja -C build flash
```

Ou via VSCode : `Ctrl+Shift+P` → "Tasks: Run Task" → "Flash (J-Link)"

### Commande manuelle

```bash
"C:\Program Files\SEGGER\JLink_V874a\JLink.exe" -device RP2350_M33_0 -if SWD -speed 4000 -autoconnect 1 -CommandFile flash.jlink
```

Le fichier `flash.jlink` contient :

```text
r
h
loadfile build/lora_wifi_bridge.hex
r
g
q
```

### Connexions SWD (J-Link vers Pico 2)

| J-Link | Pico 2 |
|--------|--------|
| SWDIO  | GPIO (SWDIO) |
| SWCLK  | GPIO (SWCLK) |
| GND    | GND |
| VTref  | 3V3 |

## Upload via USB (mode BOOTSEL)

Alternative au J-Link : upload via USB en mode BOOTSEL.

### Procédure

1. Maintenir le bouton BOOTSEL enfoncé
2. Brancher le câble USB (ou appuyer sur RESET si déjà branché)
3. Relâcher BOOTSEL - le Pico apparaît comme lecteur USB "RP2350"
4. Lancer la commande :

```bash
ninja -C build upload
```

Le script détecte automatiquement le lecteur par son nom de volume.

## Résumé des commandes

| Commande | Description |
|----------|-------------|
| `ninja -C build` | Compile le projet |
| `ninja -C build clean` | Nettoie les fichiers compilés |
| `ninja -C build flash` | Flash via J-Link (SWD) |
| `ninja -C build upload` | Upload via USB (mode BOOTSEL) |

## LED Patterns

Le firmware utilise des patterns LED pour indiquer l'état du système.

### Patterns de statut WiFi (Gateway uniquement)

| Pattern | Couleur | Description |
|---------|---------|-------------|
| `PATTERN_WIFI_CONNECTING` | Bleu | Double blink - Connexion WiFi en cours |
| `PATTERN_WIFI_AUTH` | Cyan | Triple blink - Authentification API en cours |
| `PATTERN_WIFI_OK` | Vert | Pulse lent (200ms on, 2.8s off) - Connecté et authentifié |
| `PATTERN_WIFI_ERROR` | Orange | Morse W (.--) - Erreur WiFi (affiché 3s avant reboot) |

### Séquence de boot Gateway (HARDWARE_TYPE=1)

```
Boot → Heartbeat → [Connexion WiFi: bleu] → [Auth API: cyan] → [OK: vert lent]
                                                            ↓
                                         [Timeout 60s] → [Erreur: orange 3s] → Reboot
```

### Patterns généraux

| Pattern | Couleur | Description |
|---------|---------|-------------|
| `PATTERN_HEARTBEAT` | Vert | Flash unique toutes les 10s - Fonctionnement normal |
| `PATTERN_SETTINGS` | Vert | Blink rapide (10 Hz) - Mode configuration |
| `PATTERN_ACTIVITY` | Vert | Flash rapide - Activité ponctuelle |
| `PATTERN_RF_ERROR` | Rouge | Morse R (.-.) - Erreur RF |
| `PATTERN_HARDWARE_FAIL` | Rouge | Blink très rapide - Erreur hardware |
| `PATTERN_OOM` | Rouge | Blink rapide - Out of memory |
| `PATTERN_CONFIG_ERROR` | Orange | 2 flashs - Erreur configuration |
| `PATTERN_TIMEOUT` | Jaune | Flash lent - Timeout |

### Priorités

Les patterns ont des priorités qui permettent aux patterns importants d'interrompre les moins importants :

| Niveau | Valeur | Usage |
|--------|--------|-------|
| `LED_PRIORITY_CRITICAL` | 255 | Erreurs critiques (OOM, hardware) |
| `LED_PRIORITY_HIGH` | 192 | Erreurs (RF, WiFi, crypto) |
| `LED_PRIORITY_NORMAL` | 128 | Statut courant (connexion, auth) |
| `LED_PRIORITY_LOW` | 64 | Statut normal (heartbeat, OK) |
| `LED_PRIORITY_BACKGROUND` | 32 | Idle |
