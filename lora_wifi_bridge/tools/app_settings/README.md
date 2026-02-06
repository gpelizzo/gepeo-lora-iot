# LoRa WiFi Bridge Settings Tool

Python utility for managing LoRa WiFi Bridge device settings via USB CDC text protocol.

## Requirements

```bash
pip install pyserial
```

## Protocol

Simple text-based protocol over USB CDC:

| Command | Description | Response |
|---------|-------------|----------|
| `GET` | Read settings | JSON string |
| `SET <json>` | Write settings | `OK` or `ERROR:<code>` |
| `REBOOT` | Reboot device | `OK` |

All commands terminated by `\r\n`.

## Usage

### Read Settings

```bash
python settings_tool.py -p COM17 get
```

**Output:**
```
Reading settings from COM17...
Settings read successfully:
{
  "hardware_type": 2,
  "id": 2,
  "name": "Remote-01",
  "rf_device_address": 2,
  "rf_master_address": 1,
  "rf_tx_power_level": 14,
  "tx_temp_interval_min": 30
}
```

### Write Settings

From JSON file:
```bash
python settings_tool.py -p COM17 set -f settings.json
```

From JSON string (partial update):
```bash
python settings_tool.py -p COM17 set -j '{"name":"MyDevice","id":42}'
```

**Note:** Only fields present in the JSON are updated.

### Reboot Device

```bash
python settings_tool.py -p COM17 reboot
```

### Generate PSK (Local)

Generate a random 32-byte PSK for future ATECC608 support:

```bash
python settings_tool.py psk generate -o psk.json
```

**Output (`psk.json`):**
```json
{
  "_comment": "Generated: 2025-12-14 15:30:00 | KEEP SECURE",
  "psk": "A0ABD0CA25943154885201645D04714D78FEDA6225EE8D5913246049CF73D9AC"
}
```

## Settings Fields

### Common Fields (all hardware types)

| Field | Type | Description |
|-------|------|-------------|
| `hardware_type` | int | 1 = Gateway, 2 or 3 = Remote (read-only) |
| `id` | int | Device ID (0-65535) |
| `name` | string | Device name (max 63 chars) |
| `rf_device_address` | int | RF address (1-254) |
| `rf_tx_power_level` | int | TX power (see table below) |
| `tx_temp_interval_min` | int | Temperature TX interval (0-1440 min, 0=disabled) |

### Gateway only (hardware_type = 1)

Additional fields:

| Field | Type | Description |
|-------|------|-------------|
| `wifi_ssid` | string | WiFi SSID |
| `wifi_password` | string | WiFi password (write-only) |
| `wifi_connect_timeout_s` | int | WiFi timeout (seconds) |
| `api_host` | string | API server host |
| `api_port` | int | API server port |
| `gateway_name` | string | Gateway name |
| `api_username` | string | API username |
| `api_password` | string | API password (write-only) |

**Note:** Passwords are write-only - they are NOT returned by GET.

### Remote only (hardware_type = 2 or 3)

Additional fields:

| Field               | Type | Description               |
|---------------------|------|---------------------------|
| `rf_master_address` | int  | Master RF address (0-254) |

### TX Power Levels

| Value | Power |
|-------|-------|
| 10 | +10 dBm |
| 14 | +14 dBm (default) |
| 17 | +17 dBm |
| 20 | +20 dBm |
| 22 | +22 dBm |

## Example Files

- `settings_slave.json` - Remote device settings
- `settings_master.json` - Gateway settings (with WiFi)
- `psk.json` - Generated PSK (gitignored)

**Remote example (`settings_slave.json`):**
```json
{
  "id": 2,
  "name": "Remote-02",
  "rf_device_address": 2,
  "rf_master_address": 1,
  "rf_tx_power_level": 14,
  "tx_temp_interval_min": 30
}
```

**Gateway example (`settings_master.json`):**
```json
{
  "id": 1,
  "name": "Gateway-01",
  "wifi_ssid": "MyNetwork",
  "wifi_password": "MyPassword",
  "wifi_connect_timeout_s": 30,
  "api_host": "192.168.1.100",
  "api_port": 8080,
  "rf_device_address": 1,
  "rf_tx_power_level": 14,
  "tx_temp_interval_min": 60
}
```

## Error Codes

| Code | Description |
|------|-------------|
| `NO_SETTINGS` | Settings not initialized |
| `NO_DATA` | Missing JSON data for SET |
| `PARSE_FAILED` | Invalid JSON format |
| `SAVE_FAILED` | EEPROM write failed |
| `UNKNOWN_CMD` | Unknown command |

## Troubleshooting

### Port not found
```
ERROR: could not open port 'COM17'
```
Check device manager for correct COM port.

### Timeout / No response
1. Verify device is in **settings mode** (button pressed at boot)
2. Check USB connection
3. Verify firmware is running (LED should blink)

### Parse error
```
ERROR:PARSE_FAILED
```
Check JSON syntax - must be valid compact JSON.

## Testing with Terminal

You can test manually with PuTTY or minicom:

```
GET<Enter>
{"hardware_type":2,"id":2,"name":"Remote-01","tx_temp_interval_min":30,...}

SET {"id":42}<Enter>
OK

SET {"tx_temp_interval_min":15}<Enter>
OK

REBOOT<Enter>
OK
```

## Files

- `settings_tool.py` - Main Python script
- `settings_master.json` - Gateway config (gitignored)
- `settings_slave.json` - Remote config
- `settings_*_example.json` - Example configs (tracked)
- `psk.json` - Generated PSK (gitignored)
