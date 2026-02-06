# Web Settings - Architecture Documentation

## Overview

**web_settings** is a Flutter Web application for managing LoRa WiFi Bridge device settings via USB CDC (Serial) communication. It runs in modern web browsers that support the Web Serial API.

**Version:** 2.3.0
**Platform:** Flutter Web (Chrome, Edge, Opera)
**Protocol:** Text-based CDC over USB Serial

---

## Project Structure

```
web_settings/
├── lib/
│   ├── main.dart                    # Application entry point & UI
│   ├── serial_cdc_service.dart      # Web Serial API communication
│   └── web_apis/
│       ├── web_file_api.dart        # File picker abstraction
│       └── web_file_interop.dart    # JS interop for File API
├── docs/
│   └── ARCHITECTURE.md              # This file
├── web/
│   ├── index.html                   # HTML entry point
│   └── manifest.json                # PWA manifest
├── CDC_PROTOCOL_SPEC.md             # Protocol specification
├── pubspec.yaml                     # Flutter dependencies
└── README.md                        # User documentation
```

---

## Module Descriptions

### 1. main.dart

**Purpose:** Application entry point, UI layout, and business logic.

**Key Components:**

| Component | Description |
|-----------|-------------|
| `MyApp` | Root widget, Material theme configuration |
| `SettingsPage` | Main stateful widget with all UI and logic |
| `_SettingsPageState` | State management, form controllers, CDC operations |

**Constants Block:**
```dart
const String kAppVersion = '2.3.0';
const int kHardwareTypeGateway = 1;
const int kHardwareTypeRemote = 2;
const int kMaxDeviceId = 65535;
const int kMaxNameLength = 63;
// ... validation limits, timeouts, UI constants
```

**Key Methods:**

| Method | Description |
|--------|-------------|
| `_connectSerial()` | Connect to device, auto-read settings |
| `_disconnectSerial()` | Release serial port |
| `_readSettings()` | Read current settings from device |
| `_writeSettings()` | Validate and write changed settings |
| `_uploadSettingsJson()` | Import settings from JSON file |
| `_uploadPskFile()` | Import PSK from file |
| `_lockDataZone()` | Lock ATECC608 data zone (irreversible) |
| `_espFlash()` | Put ESP32 in bootloader mode |
| `_rebootDevice()` | Reboot the device |

**Hardware Type Detection:**
- Detects Gateway vs Remote based on presence of `wifi_ssid` field in JSON response
- Gateway (type 1): Has WiFi/API settings
- Remote (type 2/3): Has RF master address only

---

### 2. serial_cdc_service.dart

**Purpose:** Web Serial API wrapper for CDC text protocol communication.

**Key Components:**

| Component | Description |
|-----------|-------------|
| `SerialCdcService` | Main service class |
| `SerialPort` | JS extension type for Web Serial port |
| `ReadableStream` / `WritableStream` | Stream extension types |
| `Navigator` | Extension type for `navigator.serial` |

**Constants:**
```dart
const int kBaudRate = 115200;
const int kDefaultTimeoutMs = 5000;
const int kRebootTimeoutMs = 2000;
const int kProcessDelayMs = 200;
const int kPskHexLength = 32;
const int kNewlineChar = 10;
```

**Public API:**

| Method | Returns | Description |
|--------|---------|-------------|
| `connect()` | `Future<bool>` | Request port and open connection |
| `disconnect()` | `Future<void>` | Close port and release resources |
| `readSettings()` | `Future<Map<String, dynamic>>` | Send GET, parse JSON response |
| `writeSettings(map)` | `Future<bool>` | Send SET with JSON payload |
| `sendPsk(hex)` | `Future<bool>` | Write PSK to ATECC608 |
| `lockDataZone()` | `Future<(bool, String)>` | Lock ATECC608 data zone |
| `espFlash()` | `Future<(bool, String)>` | Enter ESP32 bootloader mode |
| `reboot()` | `Future<bool>` | Reboot device |

**Protocol Format:**
- Commands terminated by `\r\n`
- Responses terminated by `\n`
- JSON responses parsed with `dart:convert`

---

### 3. web_apis/web_file_api.dart

**Purpose:** High-level Dart interface for browser File API (no JS types exposed).

**Public API:**

| Method | Returns | Description |
|--------|---------|-------------|
| `pickFileAsBytes({accept})` | `Future<Uint8List>` | Pick file, return raw bytes |
| `pickFileAsString({accept})` | `Future<String>` | Pick file, return as Latin-1 string |

**Design Decision:** Returns bytes/Latin-1 instead of UTF-8 to avoid encoding issues with binary PSK data.

---

### 4. web_apis/web_file_interop.dart

**Purpose:** Low-level JS interop implementation for File API.

**Implementation Details:**
- Creates hidden `<input type="file">` element
- Uses `FileReader.readAsArrayBuffer()` for raw byte access
- Converts `JSArrayBuffer` to `Uint8List`
- All JS types isolated in this file

---

## Dependencies

| Package | Version | Purpose |
|---------|---------|---------|
| `flutter` | SDK | Framework |
| `cupertino_icons` | ^1.0.8 | iOS-style icons |
| `web` | ^1.1.0 | Web platform interop |

**Dev Dependencies:**
- `flutter_test` - Testing framework
- `flutter_lints` - Static analysis

---

## Communication Protocol

See [CDC_PROTOCOL_SPEC.md](../CDC_PROTOCOL_SPEC.md) for full protocol specification.

**Commands Summary:**

| Command | Description |
|---------|-------------|
| `GET` | Read all settings as JSON |
| `SET {json}` | Write settings (partial update) |
| `REBOOT` | Reboot device |
| `LOCK_DATA` | Lock ATECC608 data zone |
| `ESP_FLASH` | Enter ESP32 bootloader mode |

---

## Data Flow

```
┌─────────────┐     ┌──────────────────┐     ┌─────────────┐
│   main.dart │────▶│ SerialCdcService │────▶│ Web Serial  │
│   (UI/Logic)│◀────│   (Protocol)     │◀────│   API       │
└─────────────┘     └──────────────────┘     └─────────────┘
       │                                            │
       │                                            ▼
       │            ┌──────────────────┐     ┌─────────────┐
       │            │   WebFileApi     │     │ USB CDC     │
       └───────────▶│ (File Picker)    │     │ Device      │
                    └──────────────────┘     └─────────────┘
```

---

## Hardware Support

### Gateway (hardware_type = 1)

Full settings including:
- WiFi configuration (SSID, password, timeout)
- API server settings (host, port, credentials)
- RF settings (address, TX power)
- Temperature interval
- ESP32 flash capability

### Remote (hardware_type = 2 or 3)

Limited settings:
- RF settings (device address, master address, TX power)
- Temperature interval
- No WiFi/API configuration

---

## Security Considerations

1. **PSK Handling:**
   - 16-byte AES-128 key (32 hex characters)
   - Write-only (not returned by GET)
   - Stored in ATECC608 secure element

2. **Passwords:**
   - WiFi and API passwords are write-only
   - Not returned in GET response
   - Only sent when modified

3. **LOCK_DATA:**
   - Irreversible operation
   - Locks ATECC608 data zone permanently
   - Requires user confirmation dialog

---

## Build & Deployment

**Development:**
```bash
flutter run -d chrome
```

**Production Build:**
```bash
flutter build web --release
```

**Output:** `build/web/`

**Requirements:**
- HTTPS or localhost (Web Serial API requirement)
- Compatible browser (Chrome, Edge, Opera)

---

## Version History

| Version | Changes |
|---------|---------|
| 2.3.0 | Code audit: constants, naming conventions, dead code removal |
| 2.2.0 | Add LOCK_DATA, ESP_FLASH commands, PSK 16 bytes |
| 2.1.0 | Add tx_temp_interval_min for all hardware types |
| 2.0.0 | Switch from binary to text CDC protocol |

---

**Last Updated:** 2026-01-11
