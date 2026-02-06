/**
 * @file    rf_messages.h
 * @brief   RF Protocol message types and structures
 *
 * Message IDs are placed in the first byte of user data (after UUID).
 * Format: [UUID 4B][MSG_ID 1B][MSG_DATA NB]
 */

#ifndef RF_MESSAGES_H
#define RF_MESSAGES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*===========================================================================*/
/*                          Message IDs                                      */
/*===========================================================================*/

/**
 * @brief Sensor Data Messages (0x01-0x0F)
 */
typedef enum {
    RF_MSG_TEMPERATURE      = 0x01, /* Temperature reading (3B) */
    RF_MSG_HTU21D           = 0x02, /* HTU21D sensor data (9B) */
    RF_MSG_BATTERY          = 0x03, /* Battery status (4B) */
    RF_MSG_ANALOG           = 0x04, /* Analog reading (6B) */
    RF_MSG_DEVICE_BOOT      = 0x05, /* Device boot notification (2B) */
    RF_MSG_SENSOR_EVENT     = 0x06, /* GPIO/sensor event (3B) */
} RfMsgSensor_t;

/**
 * @brief Command Messages (0x10-0x1F)
 */
typedef enum {
    RF_MSG_LED_CONTROL      = 0x10, /* LED control (3B) */
    RF_MSG_REBOOT           = 0x11, /* Reboot device (2B) */
    RF_MSG_SLEEP            = 0x12, /* Enter sleep mode (3B) */
    RF_MSG_GPIO_CONTROL     = 0x13, /* GPIO control (3B) */
    RF_MSG_SET_TX_POWER     = 0x14, /* Set TX power (2B) */
    RF_MSG_COMMAND          = 0x15, /* Generic command from Bridge */
    RF_MSG_RELAY_CONTROL    = 0x16, /* Relay control (4B) */
} RfMsgCommandId_t;

/**
 * @brief Status Messages (0x20-0x2F)
 */
typedef enum {
    RF_MSG_HEARTBEAT        = 0x20, /* Heartbeat status (9B) */
    RF_MSG_ERROR            = 0x21, /* Error report (4B) */
    RF_MSG_DEVICE_INFO      = 0x22, /* Device info (8B) */
    RF_MSG_STATS            = 0x23, /* Statistics (17B) */
} RfMsgStatus_t;

/**
 * @brief Configuration Messages (0x30-0x3F) - Reserved for settings
 */
typedef enum {
    RF_MSG_CONFIG_GET       = 0x30, /* Request config value (2B) */
    RF_MSG_CONFIG_SET       = 0x31, /* Set config value (2+NB) */
    RF_MSG_CONFIG_RESP      = 0x32, /* Config response (3+NB) */
} RfMsgConfig_t;

/*===========================================================================*/
/*                          Message Structures                               */
/*===========================================================================*/

/**
 * @brief Temperature message (3 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_TEMPERATURE (0x01) */
    int16_t  tempX100;      /* Temperature * 100 (e.g., 2350 = 23.50°C) */
} RfMsgTemperature_t;

/**
 * @brief HTU21D sensor message (9 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_HTU21D (0x02) */
    int16_t  tempX100;      /* Temperature * 100 (e.g., 2370 = 23.70C) */
    uint16_t humidityX100;  /* Humidity * 100 (e.g., 6500 = 65.00%) */
    uint32_t timestamp_ms;  /* Timestamp in ms since boot */
} RfMsgHtu21d_t;

/**
 * @brief Battery status message (4 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_BATTERY (0x03) */
    uint16_t voltageX100;   /* Voltage * 100 (e.g., 330 = 3.30V) */
    uint8_t  percentage;    /* Battery percentage (0-100) */
} RfMsgBattery_t;

/**
 * @brief Battery level from IP5306 LED thresholds
 */
typedef enum {
    RF_BATTERY_CRITICAL = 0,  /* <3% (D1 blinking) */
    RF_BATTERY_LOW      = 1,  /* 3-25% (D2 off) */
    RF_BATTERY_OK       = 2,  /* >25% (D2 on) */
} RfBatteryLevel_t;

/**
 * @brief Device boot notification message (2 bytes)
 * @note  Sent at boot to inform bridge the device has started
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_DEVICE_BOOT (0x05) */
    uint8_t  batteryLevel;  /* RfBatteryLevel_t */
} RfMsgDeviceBoot_t;

/**
 * @brief Sensor/GPIO event message (3 bytes)
 * @note  Sent when a sensor input changes state (e.g., door/window sensor)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_SENSOR_EVENT (0x06) */
    uint8_t  sensorId;      /* Sensor ID (0=PC0, 1=PC1, etc.) */
    uint8_t  state;         /* 0=inactive/open, 1=active/closed */
} RfMsgSensorEvent_t;

/**
 * @brief Heartbeat message (9 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_HEARTBEAT (0x20) */
    uint32_t uptime;        /* Uptime in seconds */
    int8_t   rssi;          /* Last RSSI (dBm) */
    uint8_t  txCount;       /* TX packet count (wraps at 255) */
    uint8_t  rxCount;       /* RX packet count (wraps at 255) */
    uint8_t  errorCount;    /* Error count since last HB */
} RfMsgHeartbeat_t;

/**
 * @brief Error message (4 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_ERROR (0x21) */
    uint8_t  errorCode;     /* Error code */
    uint8_t  severity;      /* Severity (0=info, 1=warn, 2=error, 3=fatal) */
    uint8_t  source;        /* Error source module */
} RfMsgError_t;

/**
 * @brief Device info message (8 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_DEVICE_INFO (0x22) */
    uint8_t  hwType;        /* Hardware type (1=Node, 2=Gateway) */
    uint8_t  fwVersionMajor;
    uint8_t  fwVersionMinor;
    uint32_t deviceId;      /* Unique device ID */
} RfMsgDeviceInfo_t;

/**
 * @brief LED control message (3 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_LED_CONTROL (0x10) */
    uint8_t  ledId;         /* LED identifier */
    uint8_t  action;        /* 0=OFF, 1=ON, 2=TOGGLE, 3=BLINK */
} RfMsgLedControl_t;

/**
 * @brief Relay control message (4 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_RELAY_CONTROL (0x16) */
    uint8_t  relayId;       /* Relay ID (0=all, 1=relay1, etc.) */
    uint8_t  action;        /* 0=OFF, 1=ON, 2=TOGGLE */
    int8_t   durationSec;   /* Duration in seconds (-1 = permanent, max 127s) */
} RfMsgRelayControl_t;

/**
 * @brief Generic command from Bridge
 *
 * Format: [msgId][cmd 16B][paramsLen][params...]
 * cmd is null-terminated in a fixed 16-byte field
 * Example: "relay_on" -> [0x15]["relay_on\0\0\0\0\0\0\0\0"][0]
 */
#define RF_MSG_CMD_NAME_SIZE    16  /* Fixed command name field size */
#define RF_MSG_CMD_PARAMS_MAX   16  /* Max params length */

typedef struct __attribute__((packed)) {
    uint8_t  msgId;                         /* RF_MSG_COMMAND (0x15) */
    char     cmd[RF_MSG_CMD_NAME_SIZE];     /* Command name (null-terminated) */
    uint8_t  paramsLen;                     /* Parameters length (0-16) */
    uint8_t  params[RF_MSG_CMD_PARAMS_MAX]; /* Binary parameters */
} RfMsgCommand_t;

/**
 * @brief Statistics message (17 bytes)
 */
typedef struct __attribute__((packed)) {
    uint8_t  msgId;         /* RF_MSG_STATS (0x23) */
    uint32_t txCount;       /* Total TX packets */
    uint32_t rxCount;       /* Total RX packets */
    uint32_t txErrors;      /* TX errors (timeouts, etc.) */
    uint16_t ackSuccess;    /* Successful ACKs */
    uint16_t ackFailed;     /* Failed ACKs (timeout) */
} RfMsgStats_t;

/*===========================================================================*/
/*                          LED Actions                                      */
/*===========================================================================*/

typedef enum {
    RF_LED_OFF      = 0,
    RF_LED_ON       = 1,
    RF_LED_TOGGLE   = 2,
    RF_LED_BLINK    = 3,
} RfLedAction_t;

/*===========================================================================*/
/*                          Relay Actions                                    */
/*===========================================================================*/

typedef enum {
    RF_RELAY_OFF    = 0,
    RF_RELAY_ON     = 1,
    RF_RELAY_TOGGLE = 2,
} RfRelayAction_t;

#define RF_RELAY_DURATION_PERMANENT  (-1)  /* Keep state permanently */

/*===========================================================================*/
/*                          Error Severity                                   */
/*===========================================================================*/

typedef enum {
    RF_SEVERITY_INFO    = 0,
    RF_SEVERITY_WARN    = 1,
    RF_SEVERITY_ERROR   = 2,
    RF_SEVERITY_FATAL   = 3,
} RfErrorSeverity_t;

/*===========================================================================*/
/*                          Helper Functions                                 */
/*===========================================================================*/

/** Get message ID from payload */
static inline uint8_t rf_msg_get_id(const uint8_t* pData, uint8_t len)
{
    if (pData == NULL || len == 0) {
        return 0xFF;
    }
    return pData[0];
}

/** Get message name string */
static inline const char* rf_msg_get_name(uint8_t msgId)
{
    switch (msgId) {
        case RF_MSG_TEMPERATURE:    return "TEMP";
        case RF_MSG_HTU21D:         return "HTU21D";
        case RF_MSG_BATTERY:        return "BATTERY";
        case RF_MSG_ANALOG:         return "ANALOG";
        case RF_MSG_DEVICE_BOOT:    return "BOOT";
        case RF_MSG_SENSOR_EVENT:   return "SENSOR";
        case RF_MSG_LED_CONTROL:    return "LED";
        case RF_MSG_REBOOT:         return "REBOOT";
        case RF_MSG_SLEEP:          return "SLEEP";
        case RF_MSG_GPIO_CONTROL:   return "GPIO";
        case RF_MSG_SET_TX_POWER:   return "TXPWR";
        case RF_MSG_COMMAND:        return "CMD";
        case RF_MSG_RELAY_CONTROL:  return "RELAY";
        case RF_MSG_HEARTBEAT:      return "HB";
        case RF_MSG_ERROR:          return "ERR";
        case RF_MSG_DEVICE_INFO:    return "DEVINFO";
        case RF_MSG_STATS:          return "STATS";
        case RF_MSG_CONFIG_GET:     return "CFG_GET";
        case RF_MSG_CONFIG_SET:     return "CFG_SET";
        case RF_MSG_CONFIG_RESP:    return "CFG_RSP";
        default:                    return "?";
    }
}

#ifdef __cplusplus
}
#endif

#endif /* RF_MESSAGES_H */
