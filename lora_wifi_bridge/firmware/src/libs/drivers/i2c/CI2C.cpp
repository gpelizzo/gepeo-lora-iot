/**
 * @file CI2C.cpp
 * @brief Generic I2C Master driver implementation for RP2350
 *
 * Wrapper around Pico SDK hardware_i2c for consistent interface.
 */

#include "CI2C.h"
#include "hardware/gpio.h"

//==============================================================================
// Constructor
//==============================================================================

CI2C::CI2C(i2c_inst_t* pI2cInst, uint8_t sdaPin, uint8_t sclPin, uint32_t frequency)
    : m_pI2c(pI2cInst)
    , m_sdaPin(sdaPin)
    , m_sclPin(sclPin)
    , m_frequency(frequency)
    , m_actualFrequency(0)
    , m_initialized(false)
{
    if (m_pI2c == nullptr) {
        return;
    }

    // Initialize I2C at requested frequency
    // Returns actual frequency achieved
    m_actualFrequency = i2c_init(m_pI2c, m_frequency);

    // Configure GPIO pins for I2C function
    gpio_set_function(m_sdaPin, GPIO_FUNC_I2C);
    gpio_set_function(m_sclPin, GPIO_FUNC_I2C);

    // Note: External pull-ups assumed on PCB
    // If internal pull-ups needed:
    // gpio_pull_up(m_sdaPin);
    // gpio_pull_up(m_sclPin);

    m_initialized = true;
}

//==============================================================================
// Public Methods
//==============================================================================

bool CI2C::isDevicePresent(uint8_t addr) {
    if (!m_initialized) {
        return false;
    }

    // Try a zero-length write to check for ACK
    absolute_time_t l_timeout = make_timeout_time_ms(I2C_DEFAULT_TIMEOUT_MS);
    int l_ret = i2c_write_blocking_until(m_pI2c, addr, nullptr, 0, false, l_timeout);

    // ret >= 0 means we got an ACK
    return (l_ret >= 0);
}

int CI2C::write(uint8_t addr, const uint8_t* pData, size_t len,
                bool noStop, uint32_t timeoutMs) {
    if (!m_initialized) {
        return -1;
    }

    absolute_time_t l_timeout = make_timeout_time_ms(timeoutMs);
    return i2c_write_blocking_until(m_pI2c, addr, pData, len, noStop, l_timeout);
}

int CI2C::read(uint8_t addr, uint8_t* pData, size_t len,
               bool noStop, uint32_t timeoutMs) {
    if (!m_initialized) {
        return -1;
    }

    absolute_time_t l_timeout = make_timeout_time_ms(timeoutMs);
    return i2c_read_blocking_until(m_pI2c, addr, pData, len, noStop, l_timeout);
}

bool CI2C::writeRead(uint8_t addr, const uint8_t* pTxData, size_t txLen,
                     uint8_t* pRxData, size_t rxLen, uint32_t timeoutMs) {
    if (!m_initialized) {
        return false;
    }

    // Write phase (with repeated start - noStop = true)
    absolute_time_t l_timeout = make_timeout_time_ms(timeoutMs);
    int l_ret = i2c_write_blocking_until(m_pI2c, addr, pTxData, txLen, true, l_timeout);
    if (l_ret != (int)txLen) {
        return false;
    }

    // Read phase
    l_timeout = make_timeout_time_ms(timeoutMs);
    l_ret = i2c_read_blocking_until(m_pI2c, addr, pRxData, rxLen, false, l_timeout);
    return (l_ret == (int)rxLen);
}
