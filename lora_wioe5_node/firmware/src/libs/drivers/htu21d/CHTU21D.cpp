/**
 * @file    CHTU21D.cpp
 * @brief   HTU21D Temperature and Humidity sensor driver implementation
 */

#include "CHTU21D.hpp"
#include "CI2C.hpp"
#include "define.h"
#include "stm32wlxx_hal.h"
#include "FreeRTOS.h"
#include "task.h"

/*===========================================================================*/
/*                          Constructor                                      */
/*===========================================================================*/

CHTU21D::CHTU21D(CI2C* pI2c)
    : m_pI2c(pI2c)
    , m_initialized(false)
{
}

/*===========================================================================*/
/*                          Public Methods                                   */
/*===========================================================================*/

bool CHTU21D::init()
{
    if (m_pI2c == nullptr) {
        return false;
    }

    /* Soft reset */
    if (!reset()) {
        return false;
    }

    /* Set default resolution (12-bit RH, 14-bit temp) */
    if (!setResolution(HTU21D_RES_12_14)) {
        return false;
    }

    m_initialized = true;
    return true;
}

bool CHTU21D::reset()
{
    if (!sendCommand(HTU21D_CMD_SOFT_RESET)) {
        return false;
    }

    /* Use HAL_Delay here - called during init before scheduler starts */
    HAL_Delay(HTU21D_RESET_DELAY_MS);
    return true;
}

bool CHTU21D::readTemperature(float* pTemp)
{
    if (!m_initialized || pTemp == nullptr) {
        return false;
    }

    uint16_t rawValue;
    if (!readMeasurement(HTU21D_CMD_TRIG_TEMP_NOHOLD, &rawValue, HTU21D_TEMP_MEASURE_MS)) {
        return false;
    }

    /* Convert to temperature: T = -46.85 + 175.72 * (rawValue / 65536) */
    *pTemp = -46.85f + 175.72f * ((float)rawValue / 65536.0f);
    return true;
}

bool CHTU21D::readHumidity(float* pHum)
{
    if (!m_initialized || pHum == nullptr) {
        return false;
    }

    uint16_t rawValue;
    if (!readMeasurement(HTU21D_CMD_TRIG_HUM_NOHOLD, &rawValue, HTU21D_HUM_MEASURE_MS)) {
        return false;
    }

    /* Convert to humidity: RH = -6 + 125 * (rawValue / 65536) */
    float humidity = -6.0f + 125.0f * ((float)rawValue / 65536.0f);

    /* Clamp to valid range */
    if (humidity < 0.0f) humidity = 0.0f;
    if (humidity > 100.0f) humidity = 100.0f;

    *pHum = humidity;
    return true;
}

bool CHTU21D::readAll(Measurements* pData)
{
    if (pData == nullptr) {
        return false;
    }

    if (!readTemperature(&pData->temperature)) {
        return false;
    }

    if (!readHumidity(&pData->humidity)) {
        return false;
    }

    return true;
}

bool CHTU21D::setResolution(uint8_t resolution)
{
    /* Read current user register */
    uint8_t cmd = HTU21D_CMD_READ_USER_REG;
    uint8_t userReg;
    if (!m_pI2c->writeRead(HTU21D_SENSOR_ADDRESS, &cmd, 1, &userReg, 1)) {
        return false;
    }

    /* Modify resolution bits (bit 7 and bit 0) */
    userReg &= 0x7E;  /* Clear bits 7 and 0 */
    userReg |= (resolution & 0x81);  /* Set new resolution */

    /* Write back */
    uint8_t writeData[2] = { HTU21D_CMD_WRITE_USER_REG, userReg };
    return m_pI2c->write(HTU21D_SENSOR_ADDRESS, writeData, 2);
}

/*===========================================================================*/
/*                          Private Methods                                  */
/*===========================================================================*/

bool CHTU21D::sendCommand(uint8_t cmd)
{
    return (m_pI2c->write(HTU21D_SENSOR_ADDRESS, &cmd, 1) > 0);
}

bool CHTU21D::readMeasurement(uint8_t cmd, uint16_t* pRawValue, uint8_t delayMs)
{
    /* Send measurement command */
    if (!sendCommand(cmd)) {
        return false;
    }

    /* Wait for measurement */
    vTaskDelay(pdMS_TO_TICKS(delayMs));

    /* Read 3 bytes: MSB, LSB, CRC */
    uint8_t data[3];
    if (m_pI2c->read(HTU21D_SENSOR_ADDRESS, data, 3) != 3) {
        return false;
    }

    /* CRC is calculated on raw data including status bits */
    uint16_t rawWithStatus = ((uint16_t)data[0] << 8) | data[1];

    /* Verify CRC */
    if (!checkCrc(rawWithStatus, data[2])) {
        return false;
    }

    /* Clear status bits in LSB for measurement value */
    *pRawValue = rawWithStatus & 0xFFFC;
    return true;
}

bool CHTU21D::checkCrc(uint16_t value, uint8_t crc)
{
    /* CRC-8 polynomial: x^8 + x^5 + x^4 + 1 (0x131, divisor 0x31) */
    uint8_t msb = (uint8_t)(value >> 8);
    uint8_t lsb = (uint8_t)(value & 0xFF);
    uint8_t calcCrc = 0;

    /* Process MSB */
    calcCrc ^= msb;
    for (int i = 0; i < 8; i++) {
        if (calcCrc & 0x80) {
            calcCrc = (calcCrc << 1) ^ 0x31;
        } else {
            calcCrc <<= 1;
        }
    }

    /* Process LSB */
    calcCrc ^= lsb;
    for (int i = 0; i < 8; i++) {
        if (calcCrc & 0x80) {
            calcCrc = (calcCrc << 1) ^ 0x31;
        } else {
            calcCrc <<= 1;
        }
    }

    return (calcCrc == crc);
}
