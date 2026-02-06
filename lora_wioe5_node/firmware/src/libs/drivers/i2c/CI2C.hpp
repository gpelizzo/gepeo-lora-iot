/**
 * @file    CI2C.hpp
 * @brief   I2C Master driver for STM32WL (HAL-based)
 */

#ifndef CI2C_HPP
#define CI2C_HPP

#include "stm32wlxx_hal.h"
#include <cstdint>
#include <cstddef>

/* Default I2C timeout in milliseconds */
#define I2C_DEFAULT_TIMEOUT_MS  50

/**
 * @brief I2C configuration structure
 */
struct I2CConfig_t {
    I2C_TypeDef*    instance;       /* I2C1, I2C2, or I2C3 */
    uint32_t        frequency;      /* Clock frequency in Hz */
    GPIO_TypeDef*   sclPort;        /* SCL GPIO port */
    uint16_t        sclPin;         /* SCL GPIO pin */
    GPIO_TypeDef*   sdaPort;        /* SDA GPIO port */
    uint16_t        sdaPin;         /* SDA GPIO pin */
    uint8_t         alternateFunc;  /* GPIO alternate function */
};

/**
 * @class CI2C
 * @brief I2C Master driver using STM32 HAL
 */
class CI2C {
public:
    /**
     * @brief Constructor
     * @param config I2C configuration
     */
    explicit CI2C(const I2CConfig_t& config);

    /**
     * @brief Initialize I2C peripheral
     * @return true if successful
     */
    bool init();

    /**
     * @brief Check if I2C initialized successfully
     */
    bool isValid() const { return m_initialized; }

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
     * @param timeoutMs Timeout in milliseconds
     * @return Number of bytes written, or negative on error
     */
    int write(uint8_t addr, const uint8_t* pData, size_t len,
              uint32_t timeoutMs = I2C_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Read data from I2C device
     * @param addr 7-bit I2C address
     * @param pData Buffer to store received data
     * @param len Number of bytes to read
     * @param timeoutMs Timeout in milliseconds
     * @return Number of bytes read, or negative on error
     */
    int read(uint8_t addr, uint8_t* pData, size_t len,
             uint32_t timeoutMs = I2C_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Write then read (combined transaction with repeated start)
     * @param addr 7-bit I2C address
     * @param pTxData Data to write
     * @param txLen Number of bytes to write
     * @param pRxData Buffer to store read data
     * @param rxLen Number of bytes to read
     * @param timeoutMs Timeout in milliseconds
     * @return true if successful
     */
    bool writeRead(uint8_t addr, const uint8_t* pTxData, size_t txLen,
                   uint8_t* pRxData, size_t rxLen,
                   uint32_t timeoutMs = I2C_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Get HAL I2C handle (for advanced use)
     */
    I2C_HandleTypeDef* getHandle() { return &m_hi2c; }

private:
    I2CConfig_t         m_config;
    I2C_HandleTypeDef   m_hi2c;
    bool                m_initialized;

    void initGpio();
    void initI2c();
};

#endif /* CI2C_HPP */
