/**
 * @file project_config.h
 * @brief Project configuration - Hardware type and feature flags
 */

#ifndef PROJECT_CONFIG_H
#define PROJECT_CONFIG_H

// =============================================================================
// Firmware Version
// =============================================================================
#define FIRMWARE_VERSION        "0.1.0"

// =============================================================================
// Hardware Type Configuration
// =============================================================================
// HARDWARE_TYPE determines which features are compiled into the firmware
// Type 1: Gateway (SX1262 LoRa + WiFi) - bridge to network/cloud
// Type 2: Sensor (SX1262 LoRa only) - sensor nodes, remotes
#define HARDWARE_TYPE           1

// =============================================================================
// Feature Flags
// =============================================================================
#define USE_SX1262              1       // SX1262 LoRa transceiver
#define USE_EEPROM              1       // I2C EEPROM for settings
#define USE_AES_CRYPTO          1       // AES-128 encryption

#if HARDWARE_TYPE == 1
#define USE_WIFI                1       // WiFi module (ESP32 on Gateway)
#else
#define USE_WIFI                0
#endif

// =============================================================================
// RF Configuration (SX1262)
// =============================================================================
#define SX1262_DEFAULT_FREQ_HZ         868000000   // 868 MHz ISM band
#define SX1262_DEFAULT_SF     9           // SF9
#define SX1262_DEFAULT_BW         125000      // 125 kHz
#define SX1262_DEFAULT_CR          1           // CR 4/5
#define SX1262_DEFAULT_PREAMBLE      12          // 12 symbols
#define SX1262_DEFAULT_TX_POWER_DBM     14          // +14 dBm default
#define SX1262_DEFAULT_SYNC_WORD            0x1442      // Private network

// =============================================================================
// Settings Configuration (aligned with SAMD51)
// =============================================================================
#define SETTINGS_MAGIC          0x53455454  // "SETT" (same as SAMD51)
#define SETTINGS_VERSION        5           // Structure version (same as SAMD51)

// Device name max length (including null terminator)
#define DEVICE_NAME_MAX_LEN     64

// WiFi credentials max length
#define WIFI_SSID_MAX_LEN       32
#define WIFI_PASSWORD_MAX_LEN   64

// API server max length
#define API_HOST_MAX_LEN        64
#define API_USERNAME_MAX_LEN    32
#define API_PASSWORD_MAX_LEN    32
#define GATEWAY_NAME_MAX_LEN    32

// AES key size
#define PSK_KEY_SIZE            16          // AES-128 = 16 bytes

// =============================================================================
// Default Values
// =============================================================================
#define DEFAULT_DEVICE_ID       1
#define DEFAULT_DEVICE_NAME     "LoRa-Node"
#define DEFAULT_RF_ADDRESS      0x01
#define DEFAULT_RF_GATEWAY_ADDR 0x10
#define DEFAULT_RF_TX_POWER     14
#define DEFAULT_TX_TEMP_INTERVAL_MIN  5   // HTU21D read interval in minutes (0 = disabled)

// Default PSK key (CHANGE IN PRODUCTION!)
#define DEFAULT_PSK_KEY         { \
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, \
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F  \
}

#if HARDWARE_TYPE == 1
#define DEFAULT_WIFI_SSID       ""
#define DEFAULT_WIFI_PASSWORD   ""
#define DEFAULT_WIFI_TIMEOUT_S  30
#define DEFAULT_API_HOST        ""
#define DEFAULT_API_PORT        443
#define DEFAULT_GATEWAY_NAME    ""
#define DEFAULT_API_USERNAME    ""
#define DEFAULT_API_PASSWORD    ""
#endif

#endif // PROJECT_CONFIG_H
