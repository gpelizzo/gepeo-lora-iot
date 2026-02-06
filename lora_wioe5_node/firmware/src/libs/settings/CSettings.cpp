/**
 * @file    CSettings.cpp
 * @brief   Application settings manager implementation
 */

#include "CSettings.hpp"
#include "CDebug.hpp"
#include "stm32wlxx_hal.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>

/*===========================================================================*/
/*                          TX Power Conversion                              */
/*===========================================================================*/

static const int8_t s_txPowerTable[] = { 10, 14, 17, 20, 22 };

int8_t CSettings::getRfTxPowerDbm() const
{
    uint8_t level = m_settings.rf_tx_power_level;
    if (level > 4) level = 1;  /* Default to 14 dBm */
    return s_txPowerTable[level];
}

/*===========================================================================*/
/*                          Singleton Instance                               */
/*===========================================================================*/

CSettings& CSettings::getInstance()
{
    static CSettings instance;
    return instance;
}

/*===========================================================================*/
/*                          Initialization                                   */
/*===========================================================================*/

bool CSettings::init()
{
    /* Read settings from flash */
    const Settings_t* pFlash = reinterpret_cast<const Settings_t*>(SETTINGS_FLASH_ADDR);
    memcpy(&m_settings, pFlash, sizeof(Settings_t));

    /* Validate */
    if (validate()) {
        m_valid = true;
        DBG_PRINTF("Settings: loaded (v%d, addr=0x%02X)\r\n",
                   m_settings.version, m_settings.rf_device_address);
        return true;
    }

    /* Invalid - do NOT load defaults, application must handle this */
    DBG_PRINT("Settings: INVALID (no valid config in flash)\r\n");
    m_valid = false;
    return false;
}

bool CSettings::validate() const
{
    if (m_settings.magic != SETTINGS_MAGIC) {
        DBG_PRINTF("Settings: bad magic (0x%08lX)\r\n", m_settings.magic);
        return false;
    }
    if (m_settings.version > SETTINGS_VERSION) {
        DBG_PRINTF("Settings: bad version (%d > %d)\r\n", m_settings.version, SETTINGS_VERSION);
        return false;
    }
    if (m_settings.size != sizeof(Settings_t)) {
        DBG_PRINTF("Settings: bad size (%d != %d)\r\n", m_settings.size, (int)sizeof(Settings_t));
        return false;
    }
    if (m_settings.crc16 != calculateCrc()) {
        DBG_PRINTF("Settings: CRC mismatch (0x%04X != 0x%04X)\r\n", m_settings.crc16, calculateCrc());
        return false;
    }
    return true;
}

void CSettings::resetToDefaults()
{
    memset(&m_settings, 0, sizeof(Settings_t));

    m_settings.magic = SETTINGS_MAGIC;
    m_settings.version = SETTINGS_VERSION;
    m_settings.size = sizeof(Settings_t);
    m_settings.device_name_size = DEVICE_NAME_MAX_LEN;

    m_settings.device_id = DEFAULT_DEVICE_ID;
    strncpy(m_settings.device_name, DEFAULT_DEVICE_NAME, DEVICE_NAME_MAX_LEN - 1);

    m_settings.rf_device_address = DEFAULT_RF_ADDRESS;
    m_settings.rf_master_address = DEFAULT_RF_GATEWAY_ADDR;
    m_settings.rf_tx_power_level = DEFAULT_RF_TX_POWER;

    /* Default PSK */
    static const uint8_t defaultPsk[16] = DEFAULT_PSK_KEY;
    memcpy(m_settings.psk, defaultPsk, 16);

    /* Timing - 0 = disabled (must be configured) */
    m_settings.tx_temp_interval_min = 0;

    updateCrc();
}

/*===========================================================================*/
/*                          CRC Calculation                                  */
/*===========================================================================*/

uint16_t CSettings::calculateCrc() const
{
    /* CRC-16-CCITT (same as Bridge) */
    uint16_t crc = 0xFFFF;
    const uint8_t* pData = reinterpret_cast<const uint8_t*>(&m_settings);
    size_t dataSize = sizeof(Settings_t) - sizeof(m_settings.crc16);

    for (size_t i = 0; i < dataSize; i++) {
        crc ^= (static_cast<uint16_t>(pData[i]) << 8);
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (crc & 0x8000) {
                crc = (crc << 1) ^ 0x1021;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

void CSettings::updateCrc()
{
    m_settings.crc16 = calculateCrc();
}

/*===========================================================================*/
/*                          Setters                                          */
/*===========================================================================*/

void CSettings::setDeviceName(const char* pName)
{
    if (pName != nullptr) {
        strncpy(m_settings.device_name, pName, DEVICE_NAME_MAX_LEN - 1);
        m_settings.device_name[DEVICE_NAME_MAX_LEN - 1] = '\0';
    }
}

void CSettings::setPsk(const uint8_t* pPsk)
{
    if (pPsk != nullptr) {
        memcpy(m_settings.psk, pPsk, 16);
    }
}

/*===========================================================================*/
/*                          Flash Operations                                 */
/*===========================================================================*/

bool CSettings::flashErasePage()
{
    FLASH_EraseInitTypeDef eraseInit;
    uint32_t pageError = 0;

    eraseInit.TypeErase = FLASH_TYPEERASE_PAGES;
    eraseInit.Page = SETTINGS_FLASH_PAGE;
    eraseInit.NbPages = 1;

    return (HAL_FLASHEx_Erase(&eraseInit, &pageError) == HAL_OK);
}

bool CSettings::flashWrite()
{
    uint32_t addr = SETTINGS_FLASH_ADDR;
    const uint64_t* pData = reinterpret_cast<const uint64_t*>(&m_settings);
    size_t doubleWords = (sizeof(Settings_t) + 7) / 8;  /* Round up */

    for (size_t i = 0; i < doubleWords; i++) {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr, pData[i]) != HAL_OK) {
            return false;
        }
        addr += 8;
    }

    return true;
}

bool CSettings::save()
{
    /* Update header fields */
    m_settings.magic = SETTINGS_MAGIC;
    m_settings.version = SETTINGS_VERSION;
    m_settings.size = sizeof(Settings_t);
    m_settings.device_name_size = DEVICE_NAME_MAX_LEN;

    /* Calculate CRC */
    updateCrc();

    /* Unlock flash */
    if (HAL_FLASH_Unlock() != HAL_OK) {
        return false;
    }

    /* Clear pending flags */
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

    /* Erase page */
    if (!flashErasePage()) {
        HAL_FLASH_Lock();
        return false;
    }

    /* Write data */
    if (!flashWrite()) {
        HAL_FLASH_Lock();
        return false;
    }

    /* Lock flash */
    HAL_FLASH_Lock();

    /* Verify */
    const Settings_t* pFlash = reinterpret_cast<const Settings_t*>(SETTINGS_FLASH_ADDR);
    if (memcmp(&m_settings, pFlash, sizeof(Settings_t)) != 0) {
        return false;
    }

    m_valid = true;
    return true;
}

/*===========================================================================*/
/*                          Debug                                            */
/*===========================================================================*/

void CSettings::printDebug() const
{
    DBG_PRINT("=== Settings ===\r\n");
    DBG_PRINTF("  Valid: %s\r\n", m_valid ? "YES" : "NO");
    DBG_PRINTF("  Magic: 0x%08lX\r\n", m_settings.magic);
    DBG_PRINTF("  Version: %d\r\n", m_settings.version);
    DBG_PRINTF("  Size: %d bytes\r\n", m_settings.size);
    DBG_PRINTF("  Device ID: %d\r\n", m_settings.device_id);
    DBG_PRINTF("  Device Name: %s\r\n", m_settings.device_name);
    DBG_PRINTF("  RF Address: 0x%02X\r\n", m_settings.rf_device_address);
    DBG_PRINTF("  RF Master: 0x%02X\r\n", m_settings.rf_master_address);
    DBG_PRINTF("  RF TX Power: %d dBm\r\n", getRfTxPowerDbm());
    DBG_PRINTF("  PSK: %02X%02X...%02X%02X\r\n",
               m_settings.psk[0], m_settings.psk[1],
               m_settings.psk[14], m_settings.psk[15]);
    DBG_PRINTF("  TX Temp Interval: %u min\r\n", m_settings.tx_temp_interval_min);
    DBG_PRINTF("  CRC: 0x%04X\r\n", m_settings.crc16);
}

/*===========================================================================*/
/*                          JSON Export                                      */
/*===========================================================================*/

size_t CSettings::exportJson(char* pBuffer, size_t bufferSize) const
{
    if (pBuffer == nullptr || bufferSize < 128) {
        return 0;
    }

    /* Sanitize device name - only printable ASCII */
    char safeName[DEVICE_NAME_MAX_LEN];
    size_t j = 0;
    for (size_t i = 0; i < DEVICE_NAME_MAX_LEN - 1 && m_settings.device_name[i] != '\0'; i++) {
        char c = m_settings.device_name[i];
        if (c >= 0x20 && c < 0x7F && c != '"' && c != '\\') {
            safeName[j++] = c;
        }
    }
    safeName[j] = '\0';

    /* If name is empty or garbage, use placeholder */
    if (j == 0) {
        strncpy(safeName, "unnamed", sizeof(safeName));
    }

    /* Format JSON */
    /* Note: PSK not exported (will be in ATECC608 on Bridge) */
    int len = snprintf(pBuffer, bufferSize,
        "{"
        "\"hardware_type\":3,"
        "\"id\":%u,"
        "\"name\":\"%s\","
        "\"rf_device_address\":%u,"
        "\"rf_master_address\":%u,"
        "\"rf_tx_power_dbm\":%d,"
        "\"tx_temp_interval_min\":%u"
        "}",
        m_settings.device_id,
        safeName,
        m_settings.rf_device_address,
        m_settings.rf_master_address,
        getRfTxPowerDbm(),
        m_settings.tx_temp_interval_min);

    if (len < 0 || (size_t)len >= bufferSize) {
        return 0;
    }

    return (size_t)len;
}

/*===========================================================================*/
/*                          JSON Import                                      */
/*===========================================================================*/

bool CSettings::parseJsonString(const char* pJson, const char* pKey, char* pOut, size_t maxLen)
{
    /* Find key in JSON: "key":" */
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "\"%s\":\"", pKey);

    const char* pStart = strstr(pJson, pattern);
    if (pStart == nullptr) {
        return false;
    }

    pStart += strlen(pattern);

    /* Find closing quote */
    const char* pEnd = strchr(pStart, '"');
    if (pEnd == nullptr) {
        return false;
    }

    size_t len = pEnd - pStart;
    if (len >= maxLen) {
        len = maxLen - 1;
    }

    strncpy(pOut, pStart, len);
    pOut[len] = '\0';

    return true;
}

bool CSettings::parseJsonInt(const char* pJson, const char* pKey, int* pOut)
{
    /* Find key in JSON: "key": */
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "\"%s\":", pKey);

    const char* pStart = strstr(pJson, pattern);
    if (pStart == nullptr) {
        return false;
    }

    pStart += strlen(pattern);

    /* Skip whitespace */
    while (*pStart == ' ' || *pStart == '\t') {
        pStart++;
    }

    /* Parse number */
    char* pEnd;
    long val = strtol(pStart, &pEnd, 10);
    if (pEnd == pStart) {
        return false;  /* No digits found */
    }

    *pOut = (int)val;
    return true;
}

bool CSettings::parseJsonHex(const char* pJson, const char* pKey, uint8_t* pOut, size_t len)
{
    /* Find key in JSON: "key":"HEXSTRING" */
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "\"%s\":\"", pKey);

    const char* pStart = strstr(pJson, pattern);
    if (pStart == nullptr) {
        return false;
    }

    pStart += strlen(pattern);

    /* Parse hex pairs */
    for (size_t i = 0; i < len; i++) {
        char hexByte[3] = { pStart[i * 2], pStart[i * 2 + 1], '\0' };

        /* Validate hex chars */
        if (!((hexByte[0] >= '0' && hexByte[0] <= '9') ||
              (hexByte[0] >= 'A' && hexByte[0] <= 'F') ||
              (hexByte[0] >= 'a' && hexByte[0] <= 'f'))) {
            return false;
        }
        if (!((hexByte[1] >= '0' && hexByte[1] <= '9') ||
              (hexByte[1] >= 'A' && hexByte[1] <= 'F') ||
              (hexByte[1] >= 'a' && hexByte[1] <= 'f'))) {
            return false;
        }

        pOut[i] = (uint8_t)strtol(hexByte, nullptr, 16);
    }

    return true;
}

/* Convert dBm to power level (0-4) */
static uint8_t dbmToTxPowerLevel(int8_t power_dbm)
{
    if (power_dbm < 14) return 0;  /* 10 dBm */
    if (power_dbm < 17) return 1;  /* 14 dBm */
    if (power_dbm < 20) return 2;  /* 17 dBm */
    if (power_dbm < 22) return 3;  /* 20 dBm */
    return 4;                       /* 22 dBm */
}

bool CSettings::importJson(const char* pJson)
{
    if (pJson == nullptr) {
        return false;
    }

    bool updated = false;
    int intVal;
    char strVal[DEVICE_NAME_MAX_LEN];

    /* Parse device_id */
    if (parseJsonInt(pJson, "id", &intVal)) {
        m_settings.device_id = (uint16_t)intVal;
        updated = true;
    }

    /* Parse device_name */
    if (parseJsonString(pJson, "name", strVal, sizeof(strVal))) {
        strncpy(m_settings.device_name, strVal, DEVICE_NAME_MAX_LEN - 1);
        m_settings.device_name[DEVICE_NAME_MAX_LEN - 1] = '\0';
        updated = true;
    }

    /* Parse rf_device_address (Bridge format) */
    if (parseJsonInt(pJson, "rf_device_address", &intVal)) {
        m_settings.rf_device_address = (uint8_t)intVal;
        updated = true;
    }

    /* Parse rf_master_address (Bridge format) */
    if (parseJsonInt(pJson, "rf_master_address", &intVal)) {
        m_settings.rf_master_address = (uint8_t)intVal;
        updated = true;
    }

    /* Parse rf_tx_power_dbm (Bridge format - convert to level) */
    if (parseJsonInt(pJson, "rf_tx_power_dbm", &intVal)) {
        m_settings.rf_tx_power_level = dbmToTxPowerLevel((int8_t)intVal);
        updated = true;
    }

    /* Parse PSK (32-char hex string for this device - not in Bridge) */
    uint8_t pskBuf[16];
    if (parseJsonHex(pJson, "psk", pskBuf, 16)) {
        memcpy(m_settings.psk, pskBuf, 16);
        updated = true;
    }

    /* Parse tx_temp_interval_min (0-1440) */
    if (parseJsonInt(pJson, "tx_temp_interval_min", &intVal)) {
        if (intVal >= 0 && intVal <= 1440) {
            m_settings.tx_temp_interval_min = (uint16_t)intVal;
            updated = true;
        }
    }

    return updated;
}
