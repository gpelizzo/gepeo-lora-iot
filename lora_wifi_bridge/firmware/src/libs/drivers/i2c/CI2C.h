/**
 * @file CI2C.h
 * @brief Generic I2C Master driver for RP2350 (Pico SDK)
 *
 * Simple I2C driver wrapper around Pico SDK hardware_i2c.
 * Provides consistent interface with timeout support.
 * No FreeRTOS dependency - synchronization handled at application level.
 */

#ifndef CI2C_H
#define CI2C_H

#include "hardware/i2c.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// Default I2C timeout in milliseconds
#define I2C_DEFAULT_TIMEOUT_MS  50

/**
 * @class CI2C
 * @brief I2C Master driver using Pico SDK
 */
class CI2C {
public:
    /**
     * @brief Constructor - Initialize I2C Master
     * @param pI2cInst I2C instance (i2c0 or i2c1)
     * @param sdaPin GPIO pin for SDA
     * @param sclPin GPIO pin for SCL
     * @param frequency I2C clock frequency in Hz (default 400kHz)
     */
    CI2C(i2c_inst_t* pI2cInst, uint8_t sdaPin, uint8_t sclPin,
         uint32_t frequency = 400000);

    /**
     * @brief Check if I2C initialized successfully
     * @return true if valid
     */
    bool bIsValid() const { return m_initialized; }

    /**
     * @brief Get actual I2C frequency after initialization
     * @return Actual frequency in Hz
     */
    uint32_t getActualFrequency() const { return m_actualFrequency; }

    /**
     * @brief Get underlying Pico SDK I2C instance
     * @return Pointer to i2c_inst_t
     */
    i2c_inst_t* getInstance() const { return m_pI2c; }

    /**
     * @brief Check if a device is present at given address
     * @param addr 7-bit I2C address
     * @return true if device responds
     */
    bool isDevicePresent(uint8_t addr);

    /**
     * @brief Write data to I2C device
     * @param addr 7-bit I2C address
     * @param pData Data buffer to send
     * @param len Number of bytes to send
     * @param noStop If true, don't send STOP condition (for repeated start)
     * @param timeoutMs Timeout in milliseconds
     * @return Number of bytes written, or negative on error
     */
    int write(uint8_t addr, const uint8_t* pData, size_t len,
              bool noStop = false, uint32_t timeoutMs = I2C_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Read data from I2C device
     * @param addr 7-bit I2C address
     * @param pData Buffer to store received data
     * @param len Number of bytes to read
     * @param noStop If true, don't send STOP condition
     * @param timeoutMs Timeout in milliseconds
     * @return Number of bytes read, or negative on error
     */
    int read(uint8_t addr, uint8_t* pData, size_t len,
             bool noStop = false, uint32_t timeoutMs = I2C_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Write then read (combined transaction with repeated start)
     * @param addr 7-bit I2C address
     * @param pTxData Data to write
     * @param txLen Number of bytes to write
     * @param pRxData Buffer to store read data
     * @param rxLen Number of bytes to read
     * @param timeoutMs Timeout in milliseconds
     * @return true if successful, false on error
     */
    bool writeRead(uint8_t addr, const uint8_t* pTxData, size_t txLen,
                   uint8_t* pRxData, size_t rxLen,
                   uint32_t timeoutMs = I2C_DEFAULT_TIMEOUT_MS);

private:
    i2c_inst_t* m_pI2c;
    uint8_t m_sdaPin;
    uint8_t m_sclPin;
    uint32_t m_frequency;
    uint32_t m_actualFrequency;
    bool m_initialized;
};

#endif // CI2C_H
