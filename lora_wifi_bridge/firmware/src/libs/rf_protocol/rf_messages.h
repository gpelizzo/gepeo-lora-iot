/**
 * @file rf_messages.h
 * @brief RF Message Types - Structures and helpers
 *
 * Message format: [msg_id 1B][data NB]
 * All structures are packed, little-endian.
 *
 * @see docs/RF_MESSAGES.md
 */

#ifndef RF_MESSAGES_H
#define RF_MESSAGES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

//==============================================================================
// Message ID Enumeration
//==============================================================================

typedef enum {
    // Sensor Data (0x01-0x0F)
    RF_MSG_ID_TEMPERATURE   = 0x01,
    RF_MSG_ID_TEMP_HUM      = 0x02,
    RF_MSG_ID_BATTERY       = 0x03,
    RF_MSG_ID_ANALOG        = 0x04,
    RF_MSG_ID_DEVICE_BOOT   = 0x05,
    RF_MSG_ID_SENSOR_EVENT  = 0x06,

    // Commands (0x10-0x1F)
    RF_MSG_ID_LED_CONTROL   = 0x10,
    RF_MSG_ID_REBOOT        = 0x11,
    RF_MSG_ID_SLEEP         = 0x12,
    RF_MSG_ID_GPIO_CONTROL  = 0x13,
    RF_MSG_ID_SET_TX_POWER  = 0x14,
    RF_MSG_ID_RELAY_CONTROL = 0x16,
    // 0x17-0x1F reserved for future commands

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

//==============================================================================
// Sensor Data Messages (0x01-0x0F)
//==============================================================================

/** TEMPERATURE (0x01) - 3 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_TEMPERATURE (0x01)
    int16_t  temp_x100;     // Temperature x 100 (e.g., 2547 = 25.47 C)
} RfMsg_Temperature_t;

/** TEMP_HUM (0x02) - 9 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;            // RF_MSG_ID_TEMP_HUM (0x02)
    int16_t  temp_x100;         // Temperature x 100 (C)
    uint16_t humidity_x100;     // Humidity x 100 (%)
    uint32_t timestamp_ms;      // Timestamp since boot
} RfMsg_TempHum_t;

/** BATTERY (0x03) - 4 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_BATTERY (0x03)
    uint16_t voltage_mv;    // Voltage (mV)
    uint8_t  percent;       // Percentage (0-100)
} RfMsg_Battery_t;

/** ANALOG (0x04) - 6 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_ANALOG (0x04)
    uint8_t  channel;       // ADC channel (0-7)
    uint16_t raw_value;     // Raw ADC (0-4095)
    int16_t  scaled_x100;   // Scaled value x 100
} RfMsg_Analog_t;

//==============================================================================
// Battery Level Codes (for IP5306-based sensors)
//==============================================================================

typedef enum {
    RF_BATTERY_CRITICAL = 0,  // <3% (D1 blinking)
    RF_BATTERY_LOW      = 1,  // 3-25% (D2 off)
    RF_BATTERY_OK       = 2   // >25% (D2 on)
} RfBatteryLevel_t;

/** DEVICE_BOOT (0x05) - 2 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;         // RF_MSG_ID_DEVICE_BOOT (0x05)
    uint8_t  battery_level;  // RfBatteryLevel_t
} RfMsg_DeviceBoot_t;

/** SENSOR_EVENT (0x06) - 3 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;     // RF_MSG_ID_SENSOR_EVENT (0x06)
    uint8_t  sensor_id;  // 0=PC0, 1=PC1
    uint8_t  state;      // 0=inactive/open, 1=active/closed
} RfMsg_SensorEvent_t;

//==============================================================================
// Command Messages (0x10-0x1F)
//==============================================================================

/** LED Action Codes */
#define LED_ACTION_OFF      0x00
#define LED_ACTION_ON       0x01
#define LED_ACTION_TOGGLE   0x02
#define LED_ACTION_BLINK    0x03

/** LED_CONTROL (0x10) - 3 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;    // RF_MSG_ID_LED_CONTROL (0x10)
    uint8_t  led_id;    // LED ID (0=all, 1=LED1, etc.)
    uint8_t  action;    // LED_ACTION_*
} RfMsg_LedControl_t;

/** REBOOT (0x11) - 2 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;            // RF_MSG_ID_REBOOT (0x11)
    uint8_t  delay_seconds;     // Delay (0=immediate)
} RfMsg_Reboot_t;

/** SLEEP (0x12) - 3 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;            // RF_MSG_ID_SLEEP (0x12)
    uint16_t duration_seconds;  // Duration (0=indefinite)
} RfMsg_Sleep_t;

/** GPIO_CONTROL (0x13) - 3 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;    // RF_MSG_ID_GPIO_CONTROL (0x13)
    uint8_t  gpio_num;  // GPIO pin number
    uint8_t  action;    // 0=low, 1=high, 2=toggle
} RfMsg_GpioControl_t;

/** SET_TX_POWER (0x14) - 2 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_SET_TX_POWER (0x14)
    int8_t   power_dbm;     // TX power in dBm (-9 to +22)
} RfMsg_SetTxPower_t;

/** RELAY_CONTROL (0x16) - 4 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_RELAY_CONTROL (0x16)
    uint8_t  relay_id;      // Relay ID (0=all, 1=relay1, etc.)
    uint8_t  action;        // 0=off, 1=on, 2=toggle
    uint8_t  duration_sec;  // Duration in seconds (0 = permanent, 1-255 = seconds)
} RfMsg_RelayControl_t;

//==============================================================================
// Status Messages (0x20-0x2F)
//==============================================================================

/** HEARTBEAT (0x20) - 9 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_HEARTBEAT (0x20)
    uint32_t uptime_sec;    // Uptime in seconds
    int8_t   rssi_last;     // Last received RSSI (dBm)
    uint8_t  tx_count_lo;   // TX count (low byte, wraps)
    uint8_t  rx_count_lo;   // RX count (low byte, wraps)
    uint8_t  error_count;   // Error count since last HB
} RfMsg_Heartbeat_t;

/** Error Severity Levels */
#define ERROR_SEVERITY_INFO     0
#define ERROR_SEVERITY_WARNING  1
#define ERROR_SEVERITY_ERROR    2
#define ERROR_SEVERITY_CRITICAL 3

/** Error Codes */
#define ERROR_CODE_SPI          0x01
#define ERROR_CODE_I2C          0x02
#define ERROR_CODE_SENSOR       0x03
#define ERROR_CODE_CRYPTO       0x04
#define ERROR_CODE_EEPROM       0x05
#define ERROR_CODE_RF_TX        0x06
#define ERROR_CODE_RF_RX        0x07
#define ERROR_CODE_LOW_BATTERY  0x08
#define ERROR_CODE_WATCHDOG     0x09
#define ERROR_CODE_UNKNOWN      0xFF

/** ERROR (0x21) - 4 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_ERROR (0x21)
    uint8_t  error_code;    // ERROR_CODE_*
    uint8_t  severity;      // ERROR_SEVERITY_*
    uint8_t  source;        // Module ID
} RfMsg_Error_t;

/** DEVICE_INFO (0x22) - 8 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_DEVICE_INFO (0x22)
    uint8_t  hw_type;       // Hardware type (1=remote, 2=master)
    uint8_t  fw_major;      // Firmware version major
    uint8_t  fw_minor;      // Firmware version minor
    uint32_t unique_id;     // Device unique ID (from flash)
} RfMsg_DeviceInfo_t;

/** STATS (0x23) - 17 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_STATS (0x23)
    uint32_t tx_count;      // Total packets transmitted
    uint32_t rx_count;      // Total packets received
    uint16_t tx_errors;     // TX failures
    uint16_t rx_errors;     // RX errors (CRC, parse)
    uint16_t ack_success;   // ACKs received
    uint16_t ack_timeout;   // ACK timeouts
} RfMsg_Stats_t;

//==============================================================================
// Configuration Messages (0x30-0x3F)
//==============================================================================

/** CONFIG_GET (0x30) - 2 bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_CONFIG_GET (0x30)
    uint8_t  config_id;     // Configuration item ID
} RfMsg_ConfigGet_t;

/** CONFIG_SET (0x31) - 2+ bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_CONFIG_SET (0x31)
    uint8_t  config_id;     // Configuration item ID
    uint8_t  value[1];      // Variable length value
} RfMsg_ConfigSet_t;

/** CONFIG_RESPONSE (0x32) - 3+ bytes */
typedef struct __attribute__((packed)) {
    uint8_t  msg_id;        // RF_MSG_ID_CONFIG_RESP (0x32)
    uint8_t  config_id;     // Configuration item ID
    uint8_t  status;        // 0=OK, 1=NOT_FOUND, 2=ERROR
    uint8_t  value[1];      // Variable length value (if status=OK)
} RfMsg_ConfigResponse_t;

//==============================================================================
// Helper Functions
//==============================================================================

/**
 * @brief Get message ID from payload
 * @param pPayload Payload data
 * @param len Payload length
 * @return Message ID or RF_MSG_ID_RESERVED if invalid
 */
static inline RfMessageId_t rf_msg_get_id(const uint8_t* pPayload, uint8_t len) {
    if (pPayload == NULL || len == 0) {
        return RF_MSG_ID_RESERVED;
    }
    return (RfMessageId_t)pPayload[0];
}

/**
 * @brief Get message name for debug
 * @param id Message ID
 * @return Name string
 */
static inline const char* rf_msg_get_name(RfMessageId_t id) {
    switch (id) {
        case RF_MSG_ID_TEMPERATURE:  return "TEMPERATURE";
        case RF_MSG_ID_TEMP_HUM:     return "TEMP_HUM";
        case RF_MSG_ID_BATTERY:      return "BATTERY";
        case RF_MSG_ID_ANALOG:       return "ANALOG";
        case RF_MSG_ID_DEVICE_BOOT:  return "DEV_BOOT";
        case RF_MSG_ID_SENSOR_EVENT: return "SENSOR_EVT";
        case RF_MSG_ID_LED_CONTROL:  return "LED_CTRL";
        case RF_MSG_ID_REBOOT:       return "REBOOT";
        case RF_MSG_ID_SLEEP:        return "SLEEP";
        case RF_MSG_ID_GPIO_CONTROL: return "GPIO_CTRL";
        case RF_MSG_ID_SET_TX_POWER: return "SET_POWER";
        case RF_MSG_ID_RELAY_CONTROL: return "RELAY_CTRL";
        case RF_MSG_ID_HEARTBEAT:    return "HEARTBEAT";
        case RF_MSG_ID_ERROR:        return "ERROR";
        case RF_MSG_ID_DEVICE_INFO:  return "DEV_INFO";
        case RF_MSG_ID_STATS:        return "STATS";
        case RF_MSG_ID_CONFIG_GET:   return "CFG_GET";
        case RF_MSG_ID_CONFIG_SET:   return "CFG_SET";
        case RF_MSG_ID_CONFIG_RESP:  return "CFG_RESP";
        default:                     return "UNKNOWN";
    }
}

/**
 * @brief Build temperature message
 */
static inline void rf_msg_build_temperature(RfMsg_Temperature_t* pMsg, float temp_c) {
    pMsg->msg_id = RF_MSG_ID_TEMPERATURE;
    pMsg->temp_x100 = (int16_t)(temp_c * 100.0f);
}

/**
 * @brief Build temperature/humidity message
 */
static inline void rf_msg_build_temp_hum(RfMsg_TempHum_t* pMsg,
                                          float temp_c, float hum_pct,
                                          uint32_t timestamp) {
    pMsg->msg_id = RF_MSG_ID_TEMP_HUM;
    pMsg->temp_x100 = (int16_t)(temp_c * 100.0f);
    pMsg->humidity_x100 = (uint16_t)(hum_pct * 100.0f);
    pMsg->timestamp_ms = timestamp;
}

/**
 * @brief Build battery message
 */
static inline void rf_msg_build_battery(RfMsg_Battery_t* pMsg,
                                         uint16_t voltage_mv, uint8_t percent) {
    pMsg->msg_id = RF_MSG_ID_BATTERY;
    pMsg->voltage_mv = voltage_mv;
    pMsg->percent = percent;
}

/**
 * @brief Parse temperature message
 * @return true if valid
 */
static inline bool rf_msg_parse_temperature(const uint8_t* pData, uint8_t len,
                                             RfMsg_Temperature_t* pMsg) {
    if (pData == NULL || len < sizeof(RfMsg_Temperature_t) || pMsg == NULL) {
        return false;
    }
    if (pData[0] != RF_MSG_ID_TEMPERATURE) {
        return false;
    }
    pMsg->msg_id = pData[0];
    pMsg->temp_x100 = (int16_t)(pData[1] | (pData[2] << 8));
    return true;
}

/**
 * @brief Parse temperature/humidity message
 * @return true if valid
 */
static inline bool rf_msg_parse_temp_hum(const uint8_t* pData, uint8_t len,
                                          RfMsg_TempHum_t* pMsg) {
    if (pData == NULL || len < sizeof(RfMsg_TempHum_t) || pMsg == NULL) {
        return false;
    }
    if (pData[0] != RF_MSG_ID_TEMP_HUM) {
        return false;
    }
    pMsg->msg_id = pData[0];
    pMsg->temp_x100 = (int16_t)(pData[1] | (pData[2] << 8));
    pMsg->humidity_x100 = (uint16_t)(pData[3] | (pData[4] << 8));
    pMsg->timestamp_ms = (uint32_t)(pData[5] | (pData[6] << 8) |
                                     (pData[7] << 16) | (pData[8] << 24));
    return true;
}

/**
 * @brief Build device boot message
 */
static inline void rf_msg_build_device_boot(RfMsg_DeviceBoot_t* pMsg,
                                             RfBatteryLevel_t battery_level) {
    pMsg->msg_id = RF_MSG_ID_DEVICE_BOOT;
    pMsg->battery_level = (uint8_t)battery_level;
}

/**
 * @brief Parse device boot message
 * @return true if valid
 */
static inline bool rf_msg_parse_device_boot(const uint8_t* pData, uint8_t len,
                                             RfMsg_DeviceBoot_t* pMsg) {
    if (pData == NULL || len < sizeof(RfMsg_DeviceBoot_t) || pMsg == NULL) {
        return false;
    }
    if (pData[0] != RF_MSG_ID_DEVICE_BOOT) {
        return false;
    }
    pMsg->msg_id = pData[0];
    pMsg->battery_level = pData[1];
    return true;
}

/**
 * @brief Build sensor event message
 */
static inline void rf_msg_build_sensor_event(RfMsg_SensorEvent_t* pMsg,
                                              uint8_t sensor_id, uint8_t state) {
    pMsg->msg_id = RF_MSG_ID_SENSOR_EVENT;
    pMsg->sensor_id = sensor_id;
    pMsg->state = state;
}

/**
 * @brief Parse sensor event message
 * @return true if valid
 */
static inline bool rf_msg_parse_sensor_event(const uint8_t* pData, uint8_t len,
                                              RfMsg_SensorEvent_t* pMsg) {
    if (pData == NULL || len < sizeof(RfMsg_SensorEvent_t) || pMsg == NULL) {
        return false;
    }
    if (pData[0] != RF_MSG_ID_SENSOR_EVENT) {
        return false;
    }
    pMsg->msg_id = pData[0];
    pMsg->sensor_id = pData[1];
    pMsg->state = pData[2];
    return true;
}

#ifdef __cplusplus
}
#endif

#endif // RF_MESSAGES_H
