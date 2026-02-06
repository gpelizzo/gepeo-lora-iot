# RF Message Types Specification

## Overview

This document defines the typed message structures used within RF packet payloads. Messages are placed **after the UUID** in the payload:

```
Packet Payload: [UUID 4B][MESSAGE NB]
```

All message structures use:
- **Little-endian** byte order (ARM native)
- **Packed** attribute (no padding)
- First byte is always **msg_id**

---

## Message ID Ranges

| Range | Category | Description |
|-------|----------|-------------|
| 0x01-0x0F | Sensor Data | Environmental sensors, battery |
| 0x10-0x1F | Commands | LED, reboot, sleep |
| 0x20-0x2F | Status | Heartbeat, errors |
| 0x30-0x3F | Configuration | Settings update |
| 0x40-0xFF | Reserved | Future use |

---

## Sensor Data Messages (0x01-0x0F)

### TEMPERATURE (0x01)

Simple temperature reading.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x01 |
| 1 | 2 | temp_x100 | Temperature x100 (signed, LE) |

**Total**: 3 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_TEMPERATURE (0x01)
    int16_t  temp_x100;     // Temperature x 100 (e.g., 2547 = 25.47 C)
} RfMsg_Temperature_t;
```

**Example**:
```
25.47 C -> temp_x100 = 2547 = 0x09F3
Wire: 01 F3 09
```

---

### TEMP_HUM (0x02)

Temperature and humidity data from HTU21D sensor.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x02 |
| 1 | 2 | temp_x100 | Temperature x100 (signed, LE) |
| 3 | 2 | humidity_x100 | Humidity x100 (unsigned, LE) |
| 5 | 4 | timestamp_ms | Timestamp since boot (ms) |

**Total**: 9 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;            // RF_MSG_ID_TEMP_HUM (0x02)
    int16_t  temp_x100;         // Temperature x 100 (C)
    uint16_t humidity_x100;     // Humidity x 100 (%)
    uint32_t timestamp_ms;      // Timestamp since boot
} RfMsg_TempHum_t;
```

**Example**:
```
Temp: 23.50 C   -> 2350 = 0x092E
Hum:  65.20 %   -> 6520 = 0x1978
Time: 1234567 ms = 0x0012D687

Wire: 02 2E 09 78 19 87 D6 12 00
```

---

### BATTERY (0x03)

Battery status.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x03 |
| 1 | 2 | voltage_mv | Voltage in mV (LE) |
| 3 | 1 | percent | Percentage 0-100 |

**Total**: 4 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_BATTERY (0x03)
    uint16_t voltage_mv;    // Voltage (mV)
    uint8_t  percent;       // Percentage (0-100)
} RfMsg_Battery_t;
```

**Example**:
```
3.85V = 3850mV = 0x0F0A
85% = 0x55

Wire: 03 0A 0F 55
```

---

### ANALOG (0x04)

Generic analog sensor reading.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x04 |
| 1 | 1 | channel | ADC channel (0-7) |
| 2 | 2 | raw_value | Raw ADC value (12-bit) |
| 4 | 2 | scaled_x100 | Scaled value x100 |

**Total**: 6 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_ANALOG (0x04)
    uint8_t  channel;       // ADC channel
    uint16_t raw_value;     // Raw ADC (0-4095)
    int16_t  scaled_x100;   // Scaled value x 100
} RfMsg_Analog_t;
```

---

## Command Messages (0x10-0x1F)

### LED_CONTROL (0x10)

Control LED state.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x10 |
| 1 | 1 | led_id | LED ID (0=all) |
| 2 | 1 | action | Action code |

**Total**: 3 bytes

**Action Codes**:
| Code | Action |
|------|--------|
| 0x00 | OFF |
| 0x01 | ON |
| 0x02 | TOGGLE |
| 0x03 | BLINK |

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;    // RF_MSG_ID_LED_CONTROL (0x10)
    uint8_t  led_id;    // LED ID (0=all, 1=LED1, etc.)
    uint8_t  action;    // 0=off, 1=on, 2=toggle, 3=blink
} RfMsg_LedControl_t;

#define LED_ACTION_OFF      0x00
#define LED_ACTION_ON       0x01
#define LED_ACTION_TOGGLE   0x02
#define LED_ACTION_BLINK    0x03
```

---

### REBOOT (0x11)

Request device reboot.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x11 |
| 1 | 1 | delay_sec | Delay before reboot |

**Total**: 2 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;            // RF_MSG_ID_REBOOT (0x11)
    uint8_t  delay_seconds;     // Delay (0=immediate)
} RfMsg_Reboot_t;
```

---

### SLEEP (0x12)

Enter low-power mode.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x12 |
| 1 | 2 | duration_sec | Sleep duration |

**Total**: 3 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;            // RF_MSG_ID_SLEEP (0x12)
    uint16_t duration_seconds;  // Duration (0=indefinite)
} RfMsg_Sleep_t;
```

---

### GPIO_CONTROL (0x13)

Control GPIO pin.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x13 |
| 1 | 1 | gpio_num | GPIO number |
| 2 | 1 | action | 0=low, 1=high, 2=toggle |

**Total**: 3 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;    // RF_MSG_ID_GPIO_CONTROL (0x13)
    uint8_t  gpio_num;  // GPIO pin number
    uint8_t  action;    // 0=low, 1=high, 2=toggle
} RfMsg_GpioControl_t;
```

---

### SET_TX_POWER (0x14)

Change TX power level.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x14 |
| 1 | 1 | power_dbm | TX power (-9 to +22) |

**Total**: 2 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_SET_TX_POWER (0x14)
    int8_t   power_dbm;     // TX power in dBm
} RfMsg_SetTxPower_t;
```

---

## Status Messages (0x20-0x2F)

### HEARTBEAT (0x20)

Periodic keepalive message.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x20 |
| 1 | 4 | uptime_sec | Uptime in seconds |
| 5 | 1 | rssi_last | Last received RSSI |
| 6 | 1 | tx_count_lo | TX count (low byte) |
| 7 | 1 | rx_count_lo | RX count (low byte) |
| 8 | 1 | error_count | Error count |

**Total**: 9 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_HEARTBEAT (0x20)
    uint32_t uptime_sec;    // Uptime in seconds
    int8_t   rssi_last;     // Last received RSSI (dBm)
    uint8_t  tx_count_lo;   // TX count (low byte, wraps)
    uint8_t  rx_count_lo;   // RX count (low byte, wraps)
    uint8_t  error_count;   // Error count since last HB
} RfMsg_Heartbeat_t;
```

---

### ERROR (0x21)

Error report.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x21 |
| 1 | 1 | error_code | Error code |
| 2 | 1 | severity | Severity level |
| 3 | 1 | source | Error source module |

**Total**: 4 bytes

**Severity Levels**:
| Value | Level |
|-------|-------|
| 0 | INFO |
| 1 | WARNING |
| 2 | ERROR |
| 3 | CRITICAL |

**Error Codes**:
| Code | Description |
|------|-------------|
| 0x01 | SPI_ERROR |
| 0x02 | I2C_ERROR |
| 0x03 | SENSOR_TIMEOUT |
| 0x04 | CRYPTO_FAIL |
| 0x05 | EEPROM_ERROR |
| 0x06 | RF_TX_FAIL |
| 0x07 | RF_RX_FAIL |
| 0x08 | LOW_BATTERY |
| 0x09 | WATCHDOG |
| 0xFF | UNKNOWN |

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_ERROR (0x21)
    uint8_t  error_code;    // Application error code
    uint8_t  severity;      // 0=info, 1=warn, 2=error, 3=critical
    uint8_t  source;        // Module ID
} RfMsg_Error_t;

#define ERROR_SEVERITY_INFO     0
#define ERROR_SEVERITY_WARNING  1
#define ERROR_SEVERITY_ERROR    2
#define ERROR_SEVERITY_CRITICAL 3
```

---

### DEVICE_INFO (0x22)

Device information response.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x22 |
| 1 | 1 | hw_type | Hardware type |
| 2 | 1 | fw_major | Firmware version major |
| 3 | 1 | fw_minor | Firmware version minor |
| 4 | 4 | unique_id | Device unique ID |

**Total**: 8 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_DEVICE_INFO (0x22)
    uint8_t  hw_type;       // Hardware type (1=remote, 2=master)
    uint8_t  fw_major;      // Firmware version major
    uint8_t  fw_minor;      // Firmware version minor
    uint32_t unique_id;     // Device unique ID (from flash)
} RfMsg_DeviceInfo_t;
```

---

### STATS (0x23)

Protocol statistics.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x23 |
| 1 | 4 | tx_count | Total TX count |
| 5 | 4 | rx_count | Total RX count |
| 9 | 2 | tx_errors | TX errors |
| 11 | 2 | rx_errors | RX errors |
| 13 | 2 | ack_success | ACK received count |
| 15 | 2 | ack_timeout | ACK timeout count |

**Total**: 17 bytes

```c
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_STATS (0x23)
    uint32_t tx_count;      // Total packets transmitted
    uint32_t rx_count;      // Total packets received
    uint16_t tx_errors;     // TX failures
    uint16_t rx_errors;     // RX errors (CRC, parse)
    uint16_t ack_success;   // ACKs received
    uint16_t ack_timeout;   // ACK timeouts
} RfMsg_Stats_t;
```

---

## Configuration Messages (0x30-0x3F)

### CONFIG_GET (0x30)

Request configuration value.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x30 |
| 1 | 1 | config_id | Configuration item ID |

**Total**: 2 bytes

---

### CONFIG_SET (0x31)

Set configuration value.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x31 |
| 1 | 1 | config_id | Configuration item ID |
| 2 | N | value | Value (variable length) |

**Total**: 2 + N bytes

---

### CONFIG_RESPONSE (0x32)

Configuration value response.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | msg_id | 0x32 |
| 1 | 1 | config_id | Configuration item ID |
| 2 | 1 | status | 0=OK, 1=NOT_FOUND, 2=ERROR |
| 3 | N | value | Value (if status=OK) |

**Total**: 3 + N bytes

---

## Message ID Summary

```c
typedef enum {
    // Sensor Data (0x01-0x0F)
    RF_MSG_ID_TEMPERATURE   = 0x01,
    RF_MSG_ID_TEMP_HUM      = 0x02,
    RF_MSG_ID_BATTERY       = 0x03,
    RF_MSG_ID_ANALOG        = 0x04,

    // Commands (0x10-0x1F)
    RF_MSG_ID_LED_CONTROL   = 0x10,
    RF_MSG_ID_REBOOT        = 0x11,
    RF_MSG_ID_SLEEP         = 0x12,
    RF_MSG_ID_GPIO_CONTROL  = 0x13,
    RF_MSG_ID_SET_TX_POWER  = 0x14,

    // Status (0x20-0x2F)
    RF_MSG_ID_HEARTBEAT     = 0x20,
    RF_MSG_ID_ERROR         = 0x21,
    RF_MSG_ID_DEVICE_INFO   = 0x22,
    RF_MSG_ID_STATS         = 0x23,

    // Configuration (0x30-0x3F)
    RF_MSG_ID_CONFIG_GET    = 0x30,
    RF_MSG_ID_CONFIG_SET    = 0x31,
    RF_MSG_ID_CONFIG_RESP   = 0x32,

    // Reserved
    RF_MSG_ID_RESERVED      = 0xFF
} RfMessageId_t;
```

---

## Helper Functions

### Building Messages

```c
// Build temperature message
void rf_msg_build_temperature(RfMsg_Temperature_t* msg, float temp_c) {
    msg->msg_id = RF_MSG_ID_TEMPERATURE;
    msg->temp_x100 = (int16_t)(temp_c * 100.0f);
}

// Build temperature/humidity message
void rf_msg_build_temp_hum(RfMsg_TempHum_t* msg,
                           float temp_c, float hum_pct,
                           uint32_t timestamp) {
    msg->msg_id = RF_MSG_ID_TEMP_HUM;
    msg->temp_x100 = (int16_t)(temp_c * 100.0f);
    msg->humidity_x100 = (uint16_t)(hum_pct * 100.0f);
    msg->timestamp_ms = timestamp;
}

// Build battery message
void rf_msg_build_battery(RfMsg_Battery_t* msg,
                          uint16_t voltage_mv, uint8_t percent) {
    msg->msg_id = RF_MSG_ID_BATTERY;
    msg->voltage_mv = voltage_mv;
    msg->percent = percent;
}
```

### Parsing Messages

```c
// Get message ID from payload
RfMessageId_t rf_msg_get_id(const uint8_t* payload, uint8_t len) {
    if (payload == NULL || len == 0) {
        return RF_MSG_ID_RESERVED;
    }
    return (RfMessageId_t)payload[0];
}

// Get message name for debug
const char* rf_msg_get_name(RfMessageId_t id) {
    switch (id) {
        case RF_MSG_ID_TEMPERATURE:  return "TEMPERATURE";
        case RF_MSG_ID_TEMP_HUM:     return "TEMP_HUM";
        case RF_MSG_ID_BATTERY:      return "BATTERY";
        case RF_MSG_ID_LED_CONTROL:  return "LED_CTRL";
        case RF_MSG_ID_HEARTBEAT:    return "HEARTBEAT";
        case RF_MSG_ID_ERROR:        return "ERROR";
        default:                     return "UNKNOWN";
    }
}
```

---

## Wire Format Examples

### Temperature Message in Full Packet

```
Complete DATA packet with Temperature message:

Header (10 bytes):
  AA 01 00 02 01 00 2A 07 A3 00
  │  │  │  │  │  └seq─┘ │  │  └─reserved
  │  │  │  │  │         │  └─session=0xA3
  │  │  │  │  │         └─len=7
  │  │  │  │  └─src=0x01
  │  │  │  └─dst=0x02
  │  │  └─flags=0x00
  │  └─type=DATA
  └─magic

Payload (7 bytes):
  UUID: 12 34 56 78
  Msg:  01 F3 09
        │  └─temp_x100 = 2547 (25.47 C)
        └─msg_id = TEMPERATURE

Total: 17 bytes
```

### TEMP_HUM Message in Full Packet

```
Complete DATA packet with TEMP_HUM message (HTU21D sensor):

Header (10 bytes):
  AA 01 00 02 01 00 2B 0D A3 00

Payload (13 bytes):
  UUID: 12 34 56 78
  Msg:  02 2E 09 78 19 87 D6 12 00
        │  └─temp  └─hum  └─timestamp─┘
        └─msg_id = TEMP_HUM

Total: 23 bytes
```

---

## Version History

| Version | Date | Changes |
|---------|------|---------|
| 1.1 | 2024-12 | Updated for v2.1 protocol (Header 10B, UUID 4B) |
| 1.0 | 2024-12 | Initial version |

---

## References

- [RF_PROTOCOL.md](RF_PROTOCOL.md) - Protocol specification
- [RF_SECURITY.md](RF_SECURITY.md) - Encryption details
