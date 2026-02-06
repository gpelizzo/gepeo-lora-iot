/**
 * @file    CSettings.hpp
 * @brief   Application settings manager with internal flash storage
 * @note    Compatible with LORA_WIFI_Bridge HARDWARE_TYPE=1 structure
 */

#ifndef CSETTINGS_HPP
#define CSETTINGS_HPP

#include <stdint.h>
#include <stdbool.h>
#include <cstddef>
#include "settings_defaults.h"

/*===========================================================================*/
/*                          Settings Structure                               */
/*===========================================================================*/

/**
 * @brief Application settings structure
 * @note  Compatible with LORA_WIFI_Bridge AppSettings for HARDWARE_TYPE=1
 *        Stored in last flash page (0x0803F800)
 *        CRC-16 MUST be the last field
 */
struct __attribute__((packed)) Settings_t {
    /* Header (10 bytes) - identical to Bridge */
    uint32_t magic;             /* 0x53455454 "SETT" */
    uint16_t version;           /* Structure version */
    uint16_t size;              /* sizeof(Settings_t) for validation */
    uint16_t device_name_size;  /* Size of device_name field */

    /* Device Settings (67 bytes) - identical to Bridge */
    uint16_t device_id;
    uint8_t  reserved_device;
    char     device_name[DEVICE_NAME_MAX_LEN];

    /* RF Settings (6 bytes) - identical to Bridge */
    uint8_t  rf_device_address;     /* This device's RF address */
    uint8_t  rf_master_address;     /* Gateway/master address */
    uint8_t  rf_tx_power_level;     /* TX power level (0-4) */
    uint8_t  reserved_rf[3];

    /* PSK (16 bytes) - NEW: not in Bridge (uses ATECC608) */
    uint8_t  psk[16];               /* AES-128 Pre-Shared Key */

    /* Timing Settings (2 bytes) */
    uint16_t tx_temp_interval_min;  /* TX interval for temp data (1-1440, 0=disabled) */

    /* CRC Checksum (2 bytes) - MUST BE LAST */
    uint16_t crc16;
};
/* Total: 10 + 67 + 6 + 16 + 2 + 2 = 103 bytes */

/*===========================================================================*/
/*                          CSettings Class                                  */
/*===========================================================================*/

/**
 * @class CSettings
 * @brief Singleton settings manager
 */
class CSettings {
public:
    /**
     * @brief Get singleton instance
     */
    static CSettings& getInstance();

    /**
     * @brief Initialize settings (read from flash)
     * @return true if valid settings loaded, false if defaults used
     */
    bool init();

    /**
     * @brief Save settings to flash
     * @return true on success
     */
    bool save();

    /**
     * @brief Reset to default values (doesn't save)
     */
    void resetToDefaults();

    /**
     * @brief Check if loaded settings were valid
     */
    bool isValid() const { return m_valid; }

    /**
     * @brief Get full settings structure (read-only)
     */
    const Settings_t* get() const { return &m_settings; }

    /**
     * @brief Print settings to debug output
     */
    void printDebug() const;

    /**
     * @brief Export settings as JSON string
     * @param pBuffer Output buffer
     * @param bufferSize Buffer size
     * @return Number of bytes written (0 on error)
     * @note PSK is exported as hex string
     */
    size_t exportJson(char* pBuffer, size_t bufferSize) const;

    /**
     * @brief Import settings from JSON string
     * @param pJson JSON string (partial updates supported)
     * @return true on success
     * @note Only updates fields present in JSON
     */
    bool importJson(const char* pJson);

    /* Device Accessors */
    uint16_t getDeviceId() const { return m_settings.device_id; }
    void setDeviceId(uint16_t id) { m_settings.device_id = id; }

    const char* getDeviceName() const { return m_settings.device_name; }
    void setDeviceName(const char* pName);

    /* RF Accessors */
    uint8_t getRfDeviceAddress() const { return m_settings.rf_device_address; }
    void setRfDeviceAddress(uint8_t addr) { m_settings.rf_device_address = addr; }

    uint8_t getRfMasterAddress() const { return m_settings.rf_master_address; }
    void setRfMasterAddress(uint8_t addr) { m_settings.rf_master_address = addr; }

    uint8_t getRfTxPowerLevel() const { return m_settings.rf_tx_power_level; }
    void setRfTxPowerLevel(uint8_t level) { m_settings.rf_tx_power_level = level; }

    int8_t getRfTxPowerDbm() const;

    /* PSK Accessors */
    const uint8_t* getPsk() const { return m_settings.psk; }
    void setPsk(const uint8_t* pPsk);

    /* Timing Accessors */
    uint16_t getTxTempIntervalMin() const { return m_settings.tx_temp_interval_min; }
    void setTxTempIntervalMin(uint16_t minutes) { m_settings.tx_temp_interval_min = minutes; }

private:
    CSettings() : m_valid(false) {}
    CSettings(const CSettings&) = delete;
    CSettings& operator=(const CSettings&) = delete;

    Settings_t m_settings;
    bool m_valid;

    bool validate() const;
    uint16_t calculateCrc() const;
    void updateCrc();

    bool flashErasePage();
    bool flashWrite();

    /* JSON helpers */
    static bool parseJsonString(const char* pJson, const char* pKey, char* pOut, size_t maxLen);
    static bool parseJsonInt(const char* pJson, const char* pKey, int* pOut);
    static bool parseJsonHex(const char* pJson, const char* pKey, uint8_t* pOut, size_t len);
};

#endif /* CSETTINGS_HPP */
