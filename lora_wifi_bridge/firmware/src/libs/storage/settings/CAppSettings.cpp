/**
 * @file CAppSettings.cpp
 * @brief Application settings manager implementation
 *
 * PSK is NOT stored in EEPROM - will be stored in ATECC608 later.
 * For now, use DEFAULT_PSK_KEY from project_config.h.
 */

#include "CAppSettings.h"
#include "libs/utils/debug/debug_config.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// =============================================================================
// TX Power Level Conversion (aligned with SAMD51 rf_types.h)
// =============================================================================
// Level 0 = 10 dBm (TX_POWER_LOW)
// Level 1 = 14 dBm (TX_POWER_14)
// Level 2 = 17 dBm (TX_POWER_17)
// Level 3 = 20 dBm (TX_POWER_20)
// Level 4 = 22 dBm (TX_POWER_22)

static inline int8_t txPowerLevelToDbm(uint8_t level) {
    switch (level) {
        case 0:  return 10;
        case 1:  return 14;
        case 2:  return 17;
        case 3:  return 20;
        case 4:  return 22;
        default: return 14;
    }
}

static inline uint8_t dbmToTxPowerLevel(int8_t power_dbm) {
    if (power_dbm < 14)  return 0;
    if (power_dbm < 17)  return 1;
    if (power_dbm < 20)  return 2;
    if (power_dbm < 22)  return 3;
    return 4;
}

CAppSettings::CAppSettings(CEeprom* pEeprom)
    : m_pEeprom(pEeprom)
    , m_initialized(false)
{
    memset(&m_settings, 0, sizeof(m_settings));
}

bool CAppSettings::init() {
    if (m_pEeprom == nullptr) {
        return false;
    }

    if (load()) {
        m_initialized = true;
        return true;
    }

    resetToDefaults();
    m_initialized = true;
    return false;
}

bool CAppSettings::load() {
    if (m_pEeprom == nullptr) {
        return false;
    }

    if (!m_pEeprom->read(EEPROM_ADDRESS, (uint8_t*)&m_settings, sizeof(m_settings))) {
        return false;
    }

    if (validate()) {
        return true;
    }

    // Try old format (SAMD51 without PSK)
    if (validateOldFormat()) {
        migrateFromOldFormat();
        return true;
    }

    return false;
}

bool CAppSettings::save() {
    if (m_pEeprom == nullptr) {
        return false;
    }

    m_settings.magic = SETTINGS_MAGIC;
    m_settings.version = SETTINGS_VERSION;
    m_settings.size = sizeof(AppSettings);
    m_settings.device_name_size = DEVICE_NAME_MAX_LEN;

    updateCrc();

    return m_pEeprom->write(EEPROM_ADDRESS, (const uint8_t*)&m_settings, sizeof(m_settings));
}

void CAppSettings::resetToDefaults() {
    memset(&m_settings, 0, sizeof(m_settings));

    m_settings.magic = SETTINGS_MAGIC;
    m_settings.version = SETTINGS_VERSION;
    m_settings.size = sizeof(AppSettings);
    m_settings.device_name_size = DEVICE_NAME_MAX_LEN;

    m_settings.device_id = DEFAULT_DEVICE_ID;
    strncpy(m_settings.device_name, DEFAULT_DEVICE_NAME, DEVICE_NAME_MAX_LEN - 1);

#if USE_SX1262
    m_settings.rf_device_address = DEFAULT_RF_ADDRESS;
#if HARDWARE_TYPE == 2
    m_settings.rf_master_address = DEFAULT_RF_GATEWAY_ADDR;  // Sensor needs gateway address
#else
    m_settings.rf_master_address = 0;  // Not used for Gateway
#endif
    m_settings.rf_tx_power_level = 1;  // Level 1 = 14 dBm
#endif

#if HARDWARE_TYPE == 1
    m_settings.wifi_connect_timeout_s = DEFAULT_WIFI_TIMEOUT_S;
    m_settings.api_port = DEFAULT_API_PORT;
#endif

    m_settings.tx_temp_interval_min = DEFAULT_TX_TEMP_INTERVAL_MIN;

    updateCrc();
}

bool CAppSettings::isValid() const {
    return validate();
}

bool CAppSettings::validate() const {
    if (m_settings.magic != SETTINGS_MAGIC) return false;
    if (m_settings.version > SETTINGS_VERSION) return false;
    if (m_settings.size != sizeof(AppSettings)) return false;
    if (m_settings.crc16 != calculateCrc()) return false;
    return true;
}

bool CAppSettings::validateOldFormat() const {
    // Check for SAMD51 format (without PSK)
    if (m_settings.magic != SETTINGS_MAGIC) return false;
    if (m_settings.version > SETTINGS_VERSION) return false;
    if (m_settings.size != OLD_SETTINGS_SIZE) return false;

    // Calculate CRC for old format size
    uint16_t l_oldCrc = calculateCrcForSize(OLD_SETTINGS_SIZE - sizeof(uint16_t));

    // Get CRC from old position (right after RF section, before where PSK would be)
    const uint8_t* l_pData = (const uint8_t*)&m_settings;
    uint16_t l_storedCrc = *(uint16_t*)(l_pData + OLD_SETTINGS_SIZE - sizeof(uint16_t));

    return l_storedCrc == l_oldCrc;
}

void CAppSettings::migrateFromOldFormat() {
    // Old data is already in m_settings, just update size and CRC
    m_settings.size = sizeof(AppSettings);
    updateCrc();
}

uint16_t CAppSettings::calculateCrc() const {
    return calculateCrcForSize(sizeof(AppSettings) - sizeof(m_settings.crc16));
}

uint16_t CAppSettings::calculateCrcForSize(uint16_t dataSize) const {
    uint16_t l_crc = 0xFFFF;
    const uint8_t* l_pData = (const uint8_t*)&m_settings;

    for (uint16_t l_i = 0; l_i < dataSize; l_i++) {
        l_crc ^= ((uint16_t)l_pData[l_i] << 8);
        for (uint8_t l_bit = 0; l_bit < 8; l_bit++) {
            if (l_crc & 0x8000) {
                l_crc = (l_crc << 1) ^ 0x1021;
            } else {
                l_crc <<= 1;
            }
        }
    }
    return l_crc;
}

void CAppSettings::updateCrc() {
    m_settings.crc16 = calculateCrc();
}

void CAppSettings::printDebug() const {
    DEBUG_PRINTF("[EEPROM CONTENT]\r\n");
    DEBUG_PRINTF("  Valid: %s\r\n", validate() ? "YES" : "NO");
    DEBUG_PRINTF("  Device ID: %d\r\n", m_settings.device_id);
    DEBUG_PRINTF("  Device Name: %s\r\n", m_settings.device_name);

#if USE_SX1262
    DEBUG_PRINTF("  RF Address: 0x%02X\r\n", m_settings.rf_device_address);
#if HARDWARE_TYPE == 2
    DEBUG_PRINTF("  RF Master: 0x%02X\r\n", m_settings.rf_master_address);
#endif
    DEBUG_PRINTF("  RF TX Power: %d dBm\r\n", txPowerLevelToDbm(m_settings.rf_tx_power_level));
#endif

#if HARDWARE_TYPE == 1
    DEBUG_PRINTF("  WiFi SSID: %s\r\n", m_settings.wifi_ssid);
    DEBUG_PRINTF("  WiFi Password: (%d chars)\r\n", (int)strlen(m_settings.wifi_password));
    DEBUG_PRINTF("  WiFi Timeout: %ds\r\n", m_settings.wifi_connect_timeout_s);
    DEBUG_PRINTF("  API Host: %s\r\n", m_settings.api_host);
    DEBUG_PRINTF("  API Port: %d\r\n", m_settings.api_port);
    DEBUG_PRINTF("  Gateway Name: %s\r\n", m_settings.gateway_name);
    DEBUG_PRINTF("  API Username: %s\r\n", m_settings.api_username);
    DEBUG_PRINTF("  API Password: (%d chars)\r\n", (int)strlen(m_settings.api_password));
#endif

    DEBUG_PRINTF("  TX Temp Interval: %d min\r\n", m_settings.tx_temp_interval_min);
}

// ============================================================================
// Device Accessors
// ============================================================================
uint16_t CAppSettings::getDeviceId() const { return m_settings.device_id; }
void CAppSettings::setDeviceId(uint16_t id) { m_settings.device_id = id; }

const char* CAppSettings::getDeviceName() const { return m_settings.device_name; }
void CAppSettings::setDeviceName(const char* pName) {
    if (pName) {
        strncpy(m_settings.device_name, pName, DEVICE_NAME_MAX_LEN - 1);
        m_settings.device_name[DEVICE_NAME_MAX_LEN - 1] = '\0';
    }
}

// ============================================================================
// RF Accessors
// ============================================================================
uint8_t CAppSettings::getRfDeviceAddress() const {
#if USE_SX1262
    return m_settings.rf_device_address;
#else
    return 0;
#endif
}
void CAppSettings::setRfDeviceAddress(uint8_t addr) {
#if USE_SX1262
    m_settings.rf_device_address = addr;
#endif
}

uint8_t CAppSettings::getRfMasterAddress() const {
#if USE_SX1262
    return m_settings.rf_master_address;
#else
    return 0;
#endif
}
void CAppSettings::setRfMasterAddress(uint8_t addr) {
#if USE_SX1262
    m_settings.rf_master_address = addr;
#endif
}

uint8_t CAppSettings::getRfTxPowerLevel() const {
#if USE_SX1262
    return m_settings.rf_tx_power_level;
#else
    return 0;
#endif
}
void CAppSettings::setRfTxPowerLevel(uint8_t level) {
#if USE_SX1262
    m_settings.rf_tx_power_level = level;
#endif
}

// ============================================================================
// WiFi Accessors (HARDWARE_TYPE == 1 Gateway)
// ============================================================================
#if HARDWARE_TYPE == 1
const char* CAppSettings::getWifiSsid() const { return m_settings.wifi_ssid; }
void CAppSettings::setWifiSsid(const char* pSsid) {
    if (pSsid) {
        strncpy(m_settings.wifi_ssid, pSsid, WIFI_SSID_MAX_LEN - 1);
        m_settings.wifi_ssid[WIFI_SSID_MAX_LEN - 1] = '\0';
    }
}

const char* CAppSettings::getWifiPassword() const { return m_settings.wifi_password; }
void CAppSettings::setWifiPassword(const char* pPassword) {
    if (pPassword) {
        strncpy(m_settings.wifi_password, pPassword, WIFI_PASSWORD_MAX_LEN - 1);
        m_settings.wifi_password[WIFI_PASSWORD_MAX_LEN - 1] = '\0';
    }
}

uint16_t CAppSettings::getWifiConnectTimeoutS() const { return m_settings.wifi_connect_timeout_s; }
void CAppSettings::setWifiConnectTimeoutS(uint16_t timeout) { m_settings.wifi_connect_timeout_s = timeout; }

// ============================================================================
// API Server Accessors (HARDWARE_TYPE == 1 Gateway)
// ============================================================================
const char* CAppSettings::getApiHost() const { return m_settings.api_host; }
void CAppSettings::setApiHost(const char* pHost) {
    if (pHost) {
        strncpy(m_settings.api_host, pHost, API_HOST_MAX_LEN - 1);
        m_settings.api_host[API_HOST_MAX_LEN - 1] = '\0';
    }
}

uint16_t CAppSettings::getApiPort() const { return m_settings.api_port; }
void CAppSettings::setApiPort(uint16_t port) { m_settings.api_port = port; }

const char* CAppSettings::getGatewayName() const { return m_settings.gateway_name; }
void CAppSettings::setGatewayName(const char* pName) {
    if (pName) {
        strncpy(m_settings.gateway_name, pName, GATEWAY_NAME_MAX_LEN - 1);
        m_settings.gateway_name[GATEWAY_NAME_MAX_LEN - 1] = '\0';
    }
}

const char* CAppSettings::getApiUsername() const { return m_settings.api_username; }
void CAppSettings::setApiUsername(const char* pUsername) {
    if (pUsername) {
        strncpy(m_settings.api_username, pUsername, API_USERNAME_MAX_LEN - 1);
        m_settings.api_username[API_USERNAME_MAX_LEN - 1] = '\0';
    }
}

const char* CAppSettings::getApiPassword() const { return m_settings.api_password; }
void CAppSettings::setApiPassword(const char* pPassword) {
    if (pPassword) {
        strncpy(m_settings.api_password, pPassword, API_PASSWORD_MAX_LEN - 1);
        m_settings.api_password[API_PASSWORD_MAX_LEN - 1] = '\0';
    }
}
#endif

// ============================================================================
// Sensor Accessors
// ============================================================================
uint16_t CAppSettings::getTxTempIntervalMin() const {
    return m_settings.tx_temp_interval_min;
}

void CAppSettings::setTxTempIntervalMin(uint16_t minutes) {
    m_settings.tx_temp_interval_min = minutes;
}

// ============================================================================
// JSON Export/Import
// ============================================================================

size_t CAppSettings::exportJson(char* pBuffer, size_t bufferSize) const {
    if (pBuffer == nullptr || bufferSize == 0) {
        return 0;
    }

    int l_written = 0;

#if HARDWARE_TYPE == 2
    // Sensor: Device + RF settings (with rf_master_address)
    l_written = snprintf(pBuffer, bufferSize,
        "{"
        "\"hardware_type\":%d,"
        "\"id\":%u,"
        "\"name\":\"%s\","
        "\"rf_device_address\":%u,"
        "\"rf_master_address\":%u,"
        "\"rf_tx_power_dbm\":%d,"
        "\"tx_temp_interval_min\":%u"
        "}",
        HARDWARE_TYPE,
        m_settings.device_id,
        m_settings.device_name,
        m_settings.rf_device_address,
        m_settings.rf_master_address,
        txPowerLevelToDbm(m_settings.rf_tx_power_level),
        m_settings.tx_temp_interval_min
    );
#elif HARDWARE_TYPE == 1
    // Gateway: Device + WiFi + API + RF settings (NO passwords, NO rf_master_address)
    l_written = snprintf(pBuffer, bufferSize,
        "{"
        "\"hardware_type\":%d,"
        "\"id\":%u,"
        "\"name\":\"%s\","
        "\"wifi_ssid\":\"%s\","
        "\"wifi_connect_timeout_s\":%u,"
        "\"api_host\":\"%s\","
        "\"api_port\":%u,"
        "\"gateway_name\":\"%s\","
        "\"api_username\":\"%s\","
        "\"rf_device_address\":%u,"
        "\"rf_tx_power_dbm\":%d,"
        "\"tx_temp_interval_min\":%u"
        "}",
        HARDWARE_TYPE,
        m_settings.device_id,
        m_settings.device_name,
        m_settings.wifi_ssid,
        m_settings.wifi_connect_timeout_s,
        m_settings.api_host,
        m_settings.api_port,
        m_settings.gateway_name,
        m_settings.api_username,
        m_settings.rf_device_address,
        txPowerLevelToDbm(m_settings.rf_tx_power_level),
        m_settings.tx_temp_interval_min
    );
#endif

    if (l_written < 0 || (size_t)l_written >= bufferSize) {
        return 0;
    }

    return (size_t)l_written;
}

// Helper: Extract string value from JSON (returns pointer to start, sets length)
static const char* jsonFindString(const char* pJson, const char* pKey, size_t* pLen) {
    char l_searchKey[64];
    snprintf(l_searchKey, sizeof(l_searchKey), "\"%s\":\"", pKey);

    const char* l_pStart = strstr(pJson, l_searchKey);
    if (l_pStart == nullptr) {
        return nullptr;
    }

    l_pStart += strlen(l_searchKey);
    const char* l_pEnd = strchr(l_pStart, '"');
    if (l_pEnd == nullptr) {
        return nullptr;
    }

    *pLen = l_pEnd - l_pStart;
    return l_pStart;
}

// Helper: Extract integer value from JSON
static bool jsonFindInt(const char* pJson, const char* pKey, int* pValue) {
    char l_searchKey[64];
    snprintf(l_searchKey, sizeof(l_searchKey), "\"%s\":", pKey);

    const char* l_pStart = strstr(pJson, l_searchKey);
    if (l_pStart == nullptr) {
        return false;
    }

    l_pStart += strlen(l_searchKey);

    // Skip whitespace
    while (*l_pStart == ' ' || *l_pStart == '\t') {
        l_pStart++;
    }

    *pValue = atoi(l_pStart);
    return true;
}

bool CAppSettings::importJson(const char* pJson) {
    if (pJson == nullptr) {
        return false;
    }

    bool l_updated = false;
    const char* l_pValue;
    size_t l_len;
    int l_intVal;

    // Device ID
    if (jsonFindInt(pJson, "id", &l_intVal)) {
        m_settings.device_id = (uint16_t)l_intVal;
        l_updated = true;
    }

    // Device Name
    l_pValue = jsonFindString(pJson, "name", &l_len);
    if (l_pValue != nullptr && l_len < DEVICE_NAME_MAX_LEN) {
        strncpy(m_settings.device_name, l_pValue, l_len);
        m_settings.device_name[l_len] = '\0';
        l_updated = true;
    }

#if USE_SX1262
    // RF Device Address
    if (jsonFindInt(pJson, "rf_device_address", &l_intVal)) {
        m_settings.rf_device_address = (uint8_t)l_intVal;
        l_updated = true;
    }

#if HARDWARE_TYPE == 2
    // RF Master Address (Sensor only)
    if (jsonFindInt(pJson, "rf_master_address", &l_intVal)) {
        m_settings.rf_master_address = (uint8_t)l_intVal;
        l_updated = true;
    }
#endif

    // RF TX Power (in dBm, converted to level)
    if (jsonFindInt(pJson, "rf_tx_power_dbm", &l_intVal)) {
        m_settings.rf_tx_power_level = dbmToTxPowerLevel((int8_t)l_intVal);
        l_updated = true;
    }
#endif

    // TX Temp Interval (all hardware types)
    if (jsonFindInt(pJson, "tx_temp_interval_min", &l_intVal)) {
        m_settings.tx_temp_interval_min = (uint16_t)l_intVal;
        l_updated = true;
    }

#if HARDWARE_TYPE == 1
    // WiFi SSID
    l_pValue = jsonFindString(pJson, "wifi_ssid", &l_len);
    if (l_pValue != nullptr && l_len < WIFI_SSID_MAX_LEN) {
        strncpy(m_settings.wifi_ssid, l_pValue, l_len);
        m_settings.wifi_ssid[l_len] = '\0';
        l_updated = true;
    }

    // WiFi Password
    l_pValue = jsonFindString(pJson, "wifi_password", &l_len);
    if (l_pValue != nullptr && l_len < WIFI_PASSWORD_MAX_LEN) {
        strncpy(m_settings.wifi_password, l_pValue, l_len);
        m_settings.wifi_password[l_len] = '\0';
        l_updated = true;
    }

    // WiFi Connect Timeout
    if (jsonFindInt(pJson, "wifi_connect_timeout_s", &l_intVal)) {
        m_settings.wifi_connect_timeout_s = (uint16_t)l_intVal;
        l_updated = true;
    }

    // API Host
    l_pValue = jsonFindString(pJson, "api_host", &l_len);
    if (l_pValue != nullptr && l_len < API_HOST_MAX_LEN) {
        strncpy(m_settings.api_host, l_pValue, l_len);
        m_settings.api_host[l_len] = '\0';
        l_updated = true;
    }

    // API Port
    if (jsonFindInt(pJson, "api_port", &l_intVal)) {
        m_settings.api_port = (uint16_t)l_intVal;
        l_updated = true;
    }

    // Gateway Name
    l_pValue = jsonFindString(pJson, "gateway_name", &l_len);
    if (l_pValue != nullptr && l_len < GATEWAY_NAME_MAX_LEN) {
        strncpy(m_settings.gateway_name, l_pValue, l_len);
        m_settings.gateway_name[l_len] = '\0';
        l_updated = true;
    }

    // API Username
    l_pValue = jsonFindString(pJson, "api_username", &l_len);
    if (l_pValue != nullptr && l_len < API_USERNAME_MAX_LEN) {
        strncpy(m_settings.api_username, l_pValue, l_len);
        m_settings.api_username[l_len] = '\0';
        l_updated = true;
    }

    // API Password
    l_pValue = jsonFindString(pJson, "api_password", &l_len);
    if (l_pValue != nullptr && l_len < API_PASSWORD_MAX_LEN) {
        strncpy(m_settings.api_password, l_pValue, l_len);
        m_settings.api_password[l_len] = '\0';
        l_updated = true;
    }
#endif

    // PSK (debug only - stored in ATECC608 via vtask_settings)
    l_pValue = jsonFindString(pJson, "psk", &l_len);
    if (l_pValue != nullptr && l_len == 32) {
        DEBUG_PRINTF("PSK received (%d chars)\r\n", (int)l_len);
        l_updated = true;
    } else if (l_pValue != nullptr) {
        DEBUG_PRINTF("PSK invalid length: %d (expected 32)\r\n", (int)l_len);
    }

    return l_updated;
}
