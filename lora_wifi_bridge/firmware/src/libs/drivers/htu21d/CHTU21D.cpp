/**
 * @file CHTU21D.cpp
 * @brief HTU21D driver implementation for RP2350
 */

#include "CHTU21D.h"
#include "CI2C.h"
#include "CTimeout.h"
#include "config.h"

//==============================================================================
// Constructor
//==============================================================================

CHTU21D::CHTU21D(CI2C* pI2c, uint8_t i2cAddr)
    : m_pI2c(pI2c)
    , m_i2cAddr(i2cAddr)
    , m_initialized(false)
{
}

//==============================================================================
// Public Methods
//==============================================================================

bool CHTU21D::init() {
    if (m_pI2c == nullptr || !m_pI2c->bIsValid()) {
        return false;
    }

    // Soft reset
    if (!reset()) {
        return false;
    }

    // Wait for reset to complete
    CTimeout::delay_ms(HTU21D_RESET_DELAY_MS);

    // Verify communication by reading user register
    uint8_t l_userReg;
    if (!readUserRegister(&l_userReg)) {
        return false;
    }

    m_initialized = true;
    return true;
}

bool CHTU21D::reset() {
    return sendCommand(HTU21D_CMD_SOFT_RESET);
}

bool CHTU21D::configure(const Settings* pSettings) {
    if (!m_initialized || pSettings == nullptr) {
        return false;
    }

    // Read current user register
    uint8_t l_userReg;
    if (!readUserRegister(&l_userReg)) {
        return false;
    }

    // Clear resolution and heater bits, keep other bits
    l_userReg &= ~(HTU21D_USER_REG_RESOLUTION_MASK | HTU21D_USER_REG_HEATER_EN);

    // Set resolution
    l_userReg |= (pSettings->resolution & HTU21D_USER_REG_RESOLUTION_MASK);

    // Set heater
    if (pSettings->heater_enabled) {
        l_userReg |= HTU21D_USER_REG_HEATER_EN;
    }

    // Write user register
    uint8_t l_buffer[2] = { HTU21D_CMD_WRITE_USER_REG, l_userReg };
    return (m_pI2c->write(m_i2cAddr, l_buffer, 2) == 2);
}

bool CHTU21D::readAll(Measurements* pData) {
    if (!m_initialized || pData == nullptr) {
        return false;
    }

    // Read temperature
    if (!readTemperature(&pData->temperature)) {
        return false;
    }

    // Read humidity
    if (!readHumidity(&pData->humidity)) {
        return false;
    }

    // Pressure not supported
    pData->pressure = 0.0f;

    return true;
}

bool CHTU21D::readTemperature(float* pTemperature) {
    if (!m_initialized || pTemperature == nullptr) {
        return false;
    }

    uint16_t l_rawValue;
    if (!readMeasurement(HTU21D_CMD_TEMP_HOLD, &l_rawValue)) {
        return false;
    }

    *pTemperature = convertTemperature(l_rawValue);
    return true;
}

bool CHTU21D::readHumidity(float* pHumidity) {
    if (!m_initialized || pHumidity == nullptr) {
        return false;
    }

    uint16_t l_rawValue;
    if (!readMeasurement(HTU21D_CMD_HUM_HOLD, &l_rawValue)) {
        return false;
    }

    *pHumidity = convertHumidity(l_rawValue);
    return true;
}

bool CHTU21D::readUserRegister(uint8_t* pValue) {
    if (m_pI2c == nullptr || pValue == nullptr) {
        return false;
    }

    uint8_t l_cmd = HTU21D_CMD_READ_USER_REG;
    return m_pI2c->writeRead(m_i2cAddr, &l_cmd, 1, pValue, 1);
}

void CHTU21D::getDefaultSettings(Settings* pSettings) {
    if (pSettings == nullptr) return;

    pSettings->resolution = HTU21D_USER_REG_RES_12_14;  // Best resolution
    pSettings->heater_enabled = false;
}

//==============================================================================
// Private Methods
//==============================================================================

bool CHTU21D::sendCommand(uint8_t cmd) {
    if (m_pI2c == nullptr) {
        return false;
    }
    return (m_pI2c->write(m_i2cAddr, &cmd, 1) == 1);
}

bool CHTU21D::readMeasurement(uint8_t cmd, uint16_t* pRawValue) {
    if (m_pI2c == nullptr || pRawValue == nullptr) {
        return false;
    }

    // Send measurement command
    if (!sendCommand(cmd)) {
        return false;
    }

    // Wait for measurement (Hold Master mode: sensor holds SCL low)
    // Add small delay for safety
    CTimeout::delay_ms(HTU21D_MEASURE_DELAY_MS);

    // Read 3 bytes: MSB, LSB, CRC
    uint8_t l_buffer[3];
    CTimeout l_timeout(HTU21D_MEASURE_TIMEOUT_MS);

    while (!l_timeout.isExpired()) {
        if (m_pI2c->read(m_i2cAddr, l_buffer, 3) == 3) {
            // Verify CRC on raw data (including status bits)
            if (verifyCrc(l_buffer[0], l_buffer[1], l_buffer[2])) {
                // Extract raw value (clear status bits in LSB)
                *pRawValue = ((uint16_t)l_buffer[0] << 8) | (l_buffer[1] & 0xFC);
                return true;
            }
            return false;  // CRC error
        }
        CTimeout::delay_ms(HTU21D_POLL_DELAY_MS);
    }

    return false;  // Timeout
}

bool CHTU21D::verifyCrc(uint8_t msb, uint8_t lsb, uint8_t crc) {
    // CRC-8 polynomial: x^8 + x^5 + x^4 + 1 (0x131, divisor 0x31)
    uint8_t l_crc = 0;

    // Process MSB
    l_crc ^= msb;
    for (int i = 0; i < 8; i++) {
        if (l_crc & 0x80) {
            l_crc = (l_crc << 1) ^ 0x31;
        } else {
            l_crc <<= 1;
        }
    }

    // Process LSB
    l_crc ^= lsb;
    for (int i = 0; i < 8; i++) {
        if (l_crc & 0x80) {
            l_crc = (l_crc << 1) ^ 0x31;
        } else {
            l_crc <<= 1;
        }
    }

    return (l_crc == crc);
}

float CHTU21D::convertTemperature(uint16_t rawT) {
    // Formula: T = -46.85 + 175.72 * (rawT / 65536)
    return -46.85f + 175.72f * ((float)rawT / 65536.0f);
}

float CHTU21D::convertHumidity(uint16_t rawH) {
    // Formula: RH = -6 + 125 * (rawH / 65536)
    float l_humidity = -6.0f + 125.0f * ((float)rawH / 65536.0f);

    // Clamp to valid range
    if (l_humidity < 0.0f) l_humidity = 0.0f;
    if (l_humidity > 100.0f) l_humidity = 100.0f;

    return l_humidity;
}
