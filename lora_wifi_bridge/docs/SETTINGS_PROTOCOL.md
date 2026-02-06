# Settings Protocol Documentation

## Overview

The LoRa WiFi Bridge uses a text-based protocol over USB CDC for device configuration. Settings are stored in I2C EEPROM with CRC-16 validation.

## Architecture

```
PC (settings_tool.py)  <--USB CDC-->  Firmware (vTaskSettings)  <--I2C-->  EEPROM
                                              |
                                              v
                                        CAppSettings (JSON <-> struct)
```

## Protocol

### Transport

- **Interface**: USB CDC (Virtual COM Port)
- **Baud Rate**: 115200 (ignored by CDC, but set in tool)
- **Line Terminator**: `\r\n` (CRLF)
- **Encoding**: UTF-8
- **Max Command Length**: 1024 bytes

### Commands

| Command | Description | Response |
|---------|-------------|----------|
| `GET` | Read all settings | JSON object |
| `SET <json>` | Write settings | `OK` or `ERROR:<code>` |
| `REBOOT` | Reboot device | `OK` (then device reboots) |

### Error Codes

| Code | Description |
|------|-------------|
| `UNKNOWN_CMD` | Command not recognized |
| `NO_SETTINGS` | Settings manager not initialized |
| `NO_DATA` | SET command without JSON data |
| `PARSE_FAILED` | Invalid JSON format |
| `NO_MUTEX` | I2C mutex not available |
| `MUTEX_TIMEOUT` | I2C mutex acquisition timeout |
| `SAVE_FAILED` | EEPROM write failed |
| `EXPORT_FAILED` | JSON export failed |

## Settings Fields

### Common Settings (All Hardware Types)

| JSON Key | Type | Max Length | Description | Validation |
|----------|------|------------|-------------|------------|
| `id` | integer | - | Device ID (0-65535) | uint16_t range |
| `name` | string | 63 chars | Device name | < DEVICE_NAME_MAX_LEN (64) |
| `tx_temp_interval_min` | integer | 0-65535 | BME280 read interval in minutes (0 = disabled) | uint16_t |

### RF Settings (USE_SX1262 = 1)

| JSON Key | Type | Range | Description |
|----------|------|-------|-------------|
| `rf_device_address` | integer | 0x01-0xFE | This device's RF address |
| `rf_master_address` | integer | 0x01-0xFE | Master/Gateway address (HARDWARE_TYPE=2 Sensor only) |
| `rf_tx_power_dbm` | integer | 10-22 | TX power in dBm |

**TX Power Mapping:**
| dBm | Level |
|-----|-------|
| 10 | 0 (LOW) |
| 14 | 1 (default) |
| 17 | 2 |
| 20 | 3 |
| 22 | 4 (MAX) |

### Gateway Settings (HARDWARE_TYPE = 1)

| JSON Key | Type | Max Length | Description |
|----------|------|------------|-------------|
| `wifi_ssid` | string | 31 chars | WiFi network name |
| `wifi_password` | string | 63 chars | WiFi password (write-only) |
| `wifi_connect_timeout_s` | integer | - | Connection timeout (seconds) |
| `api_host` | string | 63 chars | API server hostname/IP |
| `api_port` | integer | 1-65535 | API server port |
| `gateway_name` | string | 31 chars | Gateway identifier for JSON |
| `api_username` | string | 31 chars | API authentication username |
| `api_password` | string | 31 chars | API authentication password (write-only) |

### Security Settings (Future - ATECC608)

| JSON Key | Type | Length | Description |
|----------|------|--------|-------------|
| `psk` | string | 64 chars | Pre-shared key (hex, 32 bytes) |

**Note:** PSK is currently debug-only (prints to UART). Will be stored in ATECC608 secure element.

## JSON Format

### GET Response (HARDWARE_TYPE = 1 Gateway)

```json
{
  "hardware_type": 1,
  "id": 1,
  "name": "LoRa-Node",
  "wifi_ssid": "MyNetwork",
  "wifi_connect_timeout_s": 30,
  "api_host": "api.example.com",
  "api_port": 443,
  "gateway_name": "Gateway-01",
  "api_username": "user",
  "rf_device_address": 16,
  "rf_tx_power_dbm": 14,
  "tx_temp_interval_min": 5
}
```

### GET Response (HARDWARE_TYPE = 2 Sensor)

```json
{
  "hardware_type": 2,
  "id": 1,
  "name": "LoRa-Sensor",
  "rf_device_address": 1,
  "rf_master_address": 16,
  "rf_tx_power_dbm": 14,
  "tx_temp_interval_min": 5
}
```

**Note:** Passwords (`wifi_password`, `api_password`) are NOT returned by GET for security.

### SET Request Examples

```bash
# Single field
SET {"id":42}

# Multiple fields
SET {"name":"MyDevice","id":42,"rf_tx_power_dbm":20}

# WiFi credentials
SET {"wifi_ssid":"MyNetwork","wifi_password":"secret123"}

# BME280 interval (minutes, 0 = disabled)
SET {"tx_temp_interval_min":10}

# PSK (debug only for now)
SET {"psk":"0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF"}
```

## PC Tool Usage

### Installation

```bash
pip install pyserial
```

### Commands

```bash
# Read settings
python settings_tool.py -p COM17 get

# Write from JSON string
python settings_tool.py -p COM17 set -j '{"name":"MyDevice","id":42}'

# Write from JSON file
python settings_tool.py -p COM17 set -f settings.json

# Reboot device
python settings_tool.py -p COM17 reboot

# Generate PSK (local only, no device communication)
python settings_tool.py psk generate -o psk.json
```

## Device Modes

### Settings Mode

- Activated by holding button GPIO 14 at boot
- LED blinks at different rate
- Full settings protocol available (GET, SET, REBOOT)
- RF task NOT running

### Normal Mode

- Default boot mode
- Only REBOOT command available via CDC
- RF task running
- Settings read-only after boot

## EEPROM Storage

### Structure Layout

```c
struct AppSettings {
    // Header (10 bytes)
    uint32_t magic;             // 0x53455454 ("SETT")
    uint16_t version;           // Structure version (5)
    uint16_t size;              // sizeof(AppSettings)
    uint16_t device_name_size;  // DEVICE_NAME_MAX_LEN

    // Device (67 bytes)
    uint16_t device_id;
    uint8_t reserved_device;
    char device_name[64];

    // WiFi (HARDWARE_TYPE=1 Gateway, 98 bytes)
    char wifi_ssid[32];
    char wifi_password[64];
    uint16_t wifi_connect_timeout_s;

    // API (HARDWARE_TYPE=1 Gateway, 162 bytes)
    char api_host[64];
    uint16_t api_port;
    char gateway_name[32];
    char api_username[32];
    char api_password[32];

    // RF (USE_SX1262=1, 6 bytes)
    uint8_t rf_device_address;
    uint8_t rf_master_address;  // Used by HARDWARE_TYPE=2 Sensor only
    uint8_t rf_tx_power_level;
    uint8_t reserved_rf[3];

    // Sensor Settings (2 bytes)
    uint16_t tx_temp_interval_min;  // BME280 interval in minutes (0 = disabled)

    // CRC (2 bytes) - MUST BE LAST
    uint16_t crc16;
};
```

### Validation

- Magic: `0x53455454` ("SETT")
- Version: <= current SETTINGS_VERSION
- Size: matches sizeof(AppSettings)
- CRC-16-CCITT: polynomial 0x1021, init 0xFFFF

---

# Adding a New Setting

## Step 1: Define Constants (project_config.h)

```c
// Add max length if string
#define MY_SETTING_MAX_LEN  32

// Add default value
#define DEFAULT_MY_SETTING  "default"
```

## Step 2: Add to Structure (CAppSettings.h)

```c
struct AppSettings {
    // ... existing fields ...

    // My new setting (add BEFORE crc16!)
    char my_setting[MY_SETTING_MAX_LEN];

    // CRC - MUST BE LAST
    uint16_t crc16;
};
```

**Important:** Always add new fields BEFORE `crc16`.

## Step 3: Add Accessors (CAppSettings.h)

```c
class CAppSettings {
public:
    // ... existing ...

    // My setting
    const char* getMySetting() const;
    void setMySetting(const char* pValue);
};
```

## Step 4: Implement Accessors (CAppSettings.cpp)

```c
const char* CAppSettings::getMySetting() const {
    return m_settings.my_setting;
}

void CAppSettings::setMySetting(const char* pValue) {
    if (pValue) {
        strncpy(m_settings.my_setting, pValue, MY_SETTING_MAX_LEN - 1);
        m_settings.my_setting[MY_SETTING_MAX_LEN - 1] = '\0';
    }
}
```

## Step 5: Initialize Default (CAppSettings.cpp)

In `resetToDefaults()`:

```c
void CAppSettings::resetToDefaults() {
    // ... existing ...

    strncpy(m_settings.my_setting, DEFAULT_MY_SETTING, MY_SETTING_MAX_LEN - 1);
}
```

## Step 6: Add to JSON Export (CAppSettings.cpp)

In `exportJson()`:

```c
l_written = snprintf(pBuffer, bufferSize,
    "{"
    // ... existing fields ...
    "\"my_setting\":\"%s\""  // Add field
    "}",
    // ... existing values ...
    m_settings.my_setting    // Add value
);
```

## Step 7: Add to JSON Import (CAppSettings.cpp)

In `importJson()`:

```c
// My Setting
l_pValue = jsonFindString(pJson, "my_setting", &l_len);
if (l_pValue != nullptr && l_len < MY_SETTING_MAX_LEN) {
    strncpy(m_settings.my_setting, l_pValue, l_len);
    m_settings.my_setting[l_len] = '\0';
    l_updated = true;
}
```

For integer settings:

```c
// My Integer Setting
if (jsonFindInt(pJson, "my_int_setting", &l_intVal)) {
    m_settings.my_int_setting = (uint16_t)l_intVal;
    l_updated = true;
}
```

## Step 8: Add Debug Output (CAppSettings.cpp)

In `printDebug()`:

```c
DEBUG_PRINTF("  My Setting: %s\r\n", m_settings.my_setting);
```

## Step 9: Update Version (project_config.h)

```c
#define SETTINGS_VERSION  6  // Increment version
```

## Step 10: Handle Migration (Optional)

If backwards compatibility needed, update `validateOldFormat()` and `migrateFromOldFormat()`.

---

# Validation Rules

## String Fields

- Length check: `l_len < MAX_LEN`
- Null termination: `field[l_len] = '\0'`
- No embedded quotes (JSON limitation)

## Integer Fields

- Parsed with `atoi()` (no range validation in parser)
- Cast to appropriate type (uint8_t, uint16_t, etc.)
- Range validation should be done in setters if needed

## Security Fields

- Passwords: write-only (not returned by GET)
- PSK: 64 hex characters (32 bytes), validated length

---

# Files Reference

| File | Purpose |
|------|---------|
| `project_config.h` | Constants, max lengths, defaults |
| `CAppSettings.h` | Structure definition, class interface |
| `CAppSettings.cpp` | Implementation, JSON export/import |
| `vtask_settings.cpp` | CDC command processing |
| `vtask_cdc.cpp` | Normal mode CDC (REBOOT only) |
| `CCdc.cpp` | CDC driver, reboot function |
| `settings_tool.py` | PC configuration tool |
