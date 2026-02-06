# CDC Text Protocol - LoRa WiFi Bridge Settings

## Overview

Simple text-based protocol over USB CDC for managing device settings.

**Baud rate**: 115200
**Line termination**: `\r\n`
**Encoding**: UTF-8

---

## Commands

| Command | Description | Response |
|---------|-------------|----------|
| `GET` | Read all settings | JSON string |
| `SET <json>` | Write settings (partial update) | `OK` or `ERROR:<code>` |
| `REBOOT` | Reboot the device | `OK` |
| `LOCK_DATA` | Lock ATECC608 data zone (irreversible) | `OK:<status>` or `ERROR:<code>` |
| `ESP_FLASH` | Put ESP32 in bootloader mode (Gateway only) | `OK:ESP32_BOOTLOADER` |

All commands are terminated by `\r\n`.

---

## GET - Read Settings

**Request:**
```
GET\r\n
```

**Response (success):**
```json
{"hardware_type":1,"id":1,"name":"Gateway-01","wifi_ssid":"MyNetwork","rf_device_address":1,"rf_tx_power_level":14,"tx_temp_interval_min":60}
```

**Response (error):**
```
ERROR:NO_SETTINGS
```

### Response Fields

**Common fields (all hardware types):**

| Field | Type | Description |
|-------|------|-------------|
| `hardware_type` | int | 1 = Gateway, 2 or 3 = Remote (read-only) |
| `id` | int | Device ID (0-65535) |
| `name` | string | Device name (max 63 chars) |
| `rf_device_address` | int | RF address (1-254) |
| `rf_tx_power_level` | int | TX power: 10, 14, 17, 20, 22 dBm |
| `tx_temp_interval_min` | int | Temperature TX interval (0-1440 min, 0=disabled) |

**Gateway only (hardware_type = 1):**

| Field | Type | Description |
|-------|------|-------------|
| `wifi_ssid` | string | WiFi SSID (max 31 chars) |
| `wifi_password` | string | WiFi password (write-only, max 63 chars) |
| `wifi_connect_timeout_s` | int | WiFi timeout in seconds |
| `api_host` | string | API server host (max 63 chars) |
| `api_port` | int | API server port (1-65535) |
| `gateway_name` | string | Gateway name (max 31 chars) |
| `api_username` | string | API username (max 32 chars) |
| `api_password` | string | API password (write-only, max 32 chars) |

**Remote only (hardware_type = 2 or 3):**

| Field | Type | Description |
|-------|------|-------------|
| `rf_master_address` | int | Master RF address (0-254) |

**Note:** Passwords are write-only - they are NOT returned by GET.

---

## SET - Write Settings

**Request:**
```
SET {"id":42,"name":"MyDevice"}\r\n
```

Only fields present in the JSON are updated (partial update).

**Response (success):**
```
OK
```

**Response (error):**
```
ERROR:PARSE_FAILED
```

### Examples

**Update single field:**
```
SET {"id":42}\r\n
```

**Update multiple fields:**
```
SET {"name":"Gateway-01","wifi_ssid":"MyNetwork","wifi_password":"secret"}\r\n
```

**Update temperature interval:**
```
SET {"tx_temp_interval_min":30}\r\n
```

**Write PSK:**
```
SET {"psk":"A0ABD0CA25943154885201645D04714D"}\r\n
```

---

## REBOOT - Reboot Device

**Request:**
```
REBOOT\r\n
```

**Response:**
```
OK
```

Note: Device may reboot before sending response.

---

## LOCK_DATA - Lock ATECC608 Data Zone

**WARNING: This operation is IRREVERSIBLE!**

Locks the ATECC608 data zone to enable AES encryption. Once locked, the PSK cannot be changed.

**Request:**

```text
LOCK_DATA\r\n
```

**Response (success):**

```text
OK:DATA_ZONE_LOCKED
```

or

```text
OK:ALREADY_LOCKED
```

**Response (error):**

```text
ERROR:ATECC_NULL
ERROR:ATECC_NOT_INIT
ERROR:LOCK_FAILED
ERROR:MUTEX_TIMEOUT
```

---

## ESP_FLASH - ESP32 Bootloader Mode

**Only available for Gateway (hardware_type = 1)**

Puts the ESP32 into firmware download mode for flashing new firmware.

**Request:**

```text
ESP_FLASH\r\n
```

**Response (success):**

```text
OK:ESP32_BOOTLOADER
Flash via UART0 (GPIO0/1) 115200bps
```

After this command, the ESP32 can be flashed via its UART0 interface at 115200 bps.

---

## Error Codes

| Code | Description |
|------|-------------|
| `NO_SETTINGS` | Settings not initialized |
| `NO_DATA` | Missing JSON data for SET |
| `PARSE_FAILED` | Invalid JSON format |
| `SAVE_FAILED` | EEPROM write failed |
| `UNKNOWN_CMD` | Unknown command |
| `ATECC_NULL` | ATECC608 not available |
| `ATECC_NOT_INIT` | ATECC608 not initialized |
| `LOCK_FAILED` | Data zone lock failed |
| `MUTEX_TIMEOUT` | Mutex acquisition timeout |

---

## TX Power Levels

| Value | Power |
|-------|-------|
| 10 | +10 dBm |
| 14 | +14 dBm (default) |
| 17 | +17 dBm |
| 20 | +20 dBm |
| 22 | +22 dBm |

---

## Example Session

### Connect and Read (Gateway)

```
TX: GET\r\n
RX: {"hardware_type":1,"id":1,"name":"Gateway-01","wifi_ssid":"MyNetwork","tx_temp_interval_min":60,...}\r\n
```

### Connect and Read (Remote)

```
TX: GET\r\n
RX: {"hardware_type":2,"id":2,"name":"Remote-01","rf_master_address":1,"tx_temp_interval_min":30,...}\r\n
```

### Modify and Write

```
TX: SET {"name":"Gateway-02","wifi_password":"newpassword"}\r\n
RX: OK\r\n
```

### Reboot

```
TX: REBOOT\r\n
RX: OK\r\n
```

---

## Testing with Terminal

You can test manually with PuTTY, minicom, or any serial terminal:

```
GET<Enter>
{"hardware_type":1,"id":1,"name":"Gateway-01",...}

SET {"id":42}<Enter>
OK

SET {"tx_temp_interval_min":15}<Enter>
OK

REBOOT<Enter>
OK
```

---

## Implementation References

**Python tool:**
`tools/app_settings/settings_tool.py`

**Flutter Web app:**
`tools/web_settings/lib/serial_cdc_service.dart`

---

**Version:** 2.5
**Date:** 2026-01-11
