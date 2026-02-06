/**
 * @file CAppSettings.h
 * @brief Application settings manager with EEPROM storage
 *
 * Structure aligned with SAMD51 project for EEPROM compatibility.
 */

#ifndef CAPPSETTINGS_H
#define CAPPSETTINGS_H

#include <stdint.h>
#include <stddef.h>
#include "project_config.h"
#include "CEeprom.h"

/**
 * @brief Application settings structure (aligned with SAMD51)
 *
 * Stored in EEPROM at address 0x0000.
 * CRC-16 MUST be the last field.
 */
struct __attribute__((packed)) AppSettings {
    // ========================================
    // Header (10 bytes)
    // ========================================
    uint32_t magic;             ///< Validation magic: 0x53455454 ("SETT")
    uint16_t version;           ///< Structure version
    uint16_t size;              ///< sizeof(AppSettings) for validation
    uint16_t device_name_size;  ///< Size of device_name field

    // ========================================
    // Device Settings (67 bytes)
    // ========================================
    uint16_t device_id;                         ///< Device ID (0-65535)
    uint8_t reserved_device;                    ///< Reserved for alignment
    char device_name[DEVICE_NAME_MAX_LEN];      ///< Device name (64 chars)

#if HARDWARE_TYPE == 1
    // ========================================
    // WiFi Settings (98 bytes) - Gateway only
    // ========================================
    char wifi_ssid[WIFI_SSID_MAX_LEN];          ///< WiFi SSID (32 chars)
    char wifi_password[WIFI_PASSWORD_MAX_LEN];  ///< WiFi password (64 chars)
    uint16_t wifi_connect_timeout_s;            ///< Connection timeout (seconds)

    // ========================================
    // API Server Settings (162 bytes) - Gateway only
    // ========================================
    char api_host[API_HOST_MAX_LEN];            ///< API host (64 chars)
    uint16_t api_port;                          ///< API port
    char gateway_name[GATEWAY_NAME_MAX_LEN];    ///< Gateway name for JSON (32 chars)
    char api_username[API_USERNAME_MAX_LEN];    ///< API username (32 chars)
    char api_password[API_PASSWORD_MAX_LEN];    ///< API password (32 chars)
#endif

#if USE_SX1262
    // ========================================
    // RF Settings (6 bytes)
    // ========================================
    uint8_t rf_device_address;      ///< This device's RF address (0x01-0xFE)
    uint8_t rf_master_address;      ///< Master/Gateway address (for HARDWARE_TYPE=2 Sensor)
    uint8_t rf_tx_power_level;      ///< TX power level (0-4)
    uint8_t reserved_rf[3];         ///< Reserved for alignment
#endif

    // ========================================
    // Sensor Settings (2 bytes)
    // ========================================
    uint16_t tx_temp_interval_min;  ///< HTU21D read interval in minutes (0 = disabled)

    // ========================================
    // CRC Checksum (2 bytes) - MUST BE LAST
    // ========================================
    uint16_t crc16;                 ///< CRC-16-CCITT checksum
};

/**
 * @class CAppSettings
 * @brief Application settings manager
 */
class CAppSettings {
public:
    CAppSettings(CEeprom* pEeprom);

    bool init();
    bool load();
    bool save();
    void resetToDefaults();
    bool isValid() const;
    void printDebug() const;

    // JSON export/import for CDC settings protocol
    size_t exportJson(char* pBuffer, size_t bufferSize) const;
    bool importJson(const char* pJson);

    // Device Accessors
    uint16_t getDeviceId() const;
    void setDeviceId(uint16_t id);
    const char* getDeviceName() const;
    void setDeviceName(const char* pName);

    // RF Accessors
    uint8_t getRfDeviceAddress() const;
    void setRfDeviceAddress(uint8_t addr);
    uint8_t getRfMasterAddress() const;
    void setRfMasterAddress(uint8_t addr);
    uint8_t getRfTxPowerLevel() const;
    void setRfTxPowerLevel(uint8_t level);

    // Sensor Accessors
    uint16_t getTxTempIntervalMin() const;
    void setTxTempIntervalMin(uint16_t minutes);

#if HARDWARE_TYPE == 1
    // WiFi Accessors (Gateway only)
    const char* getWifiSsid() const;
    void setWifiSsid(const char* pSsid);
    const char* getWifiPassword() const;
    void setWifiPassword(const char* pPassword);
    uint16_t getWifiConnectTimeoutS() const;
    void setWifiConnectTimeoutS(uint16_t timeout);

    // API Server Accessors (Gateway only)
    const char* getApiHost() const;
    void setApiHost(const char* pHost);
    uint16_t getApiPort() const;
    void setApiPort(uint16_t port);
    const char* getGatewayName() const;
    void setGatewayName(const char* pName);
    const char* getApiUsername() const;
    void setApiUsername(const char* pUsername);
    const char* getApiPassword() const;
    void setApiPassword(const char* pPassword);
#endif

    static constexpr uint16_t getStructureSize() {
        return sizeof(AppSettings);
    }

private:
    CEeprom* m_pEeprom;
    AppSettings m_settings;
    bool m_initialized;

    bool validate() const;
    bool validateOldFormat() const;  // For migration from SAMD51
    uint16_t calculateCrc() const;
    uint16_t calculateCrcForSize(uint16_t dataSize) const;
    void updateCrc();
    void migrateFromOldFormat();

    static constexpr uint16_t EEPROM_ADDRESS = 0x0000;

    // Old structure size (SAMD51 format - now identical since PSK removed)
    static constexpr uint16_t OLD_SETTINGS_SIZE = sizeof(AppSettings);
};

#endif // CAPPSETTINGS_H
