/**
 * @file sx1262_hal.cpp
 * @brief SX1262 HAL implementation for RP2350
 *
 * Uses Pico SDK GPIO and CTimeout for FreeRTOS-independent operation.
 */

#include "sx1262_hal.h"
#include "sx1262_hal_config.h"
#include "../../utils/timeout/CTimeout.h"
#include "hardware/gpio.h"

//==============================================================================
// Constructor
//==============================================================================

CSX1262HAL::CSX1262HAL(CSPI* spi, uint32_t cs_pin, uint32_t busy_pin,
                       uint32_t rst_pin, uint32_t dio1_pin)
    : m_spi(spi)
    , m_cs_pin(cs_pin)
    , m_busy_pin(busy_pin)
    , m_rst_pin(rst_pin)
    , m_dio1_pin(dio1_pin)
{
}

//==============================================================================
// Public Methods
//==============================================================================

bool CSX1262HAL::init() {
    // Configure CS pin (output, HIGH)
    gpio_init(m_cs_pin);
    gpio_set_dir(m_cs_pin, GPIO_OUT);
    gpio_put(m_cs_pin, 1);

    // Configure BUSY pin (input, no pull)
    gpio_init(m_busy_pin);
    gpio_set_dir(m_busy_pin, GPIO_IN);
    gpio_disable_pulls(m_busy_pin);

    // Configure RESET pin (output, HIGH initially)
    if (m_rst_pin != SX1262_HAL_PIN_INVALID) {
        gpio_init(m_rst_pin);
        gpio_set_dir(m_rst_pin, GPIO_OUT);
        gpio_put(m_rst_pin, 1);
    }

    // Configure DIO1 pin (input)
    gpio_init(m_dio1_pin);
    gpio_set_dir(m_dio1_pin, GPIO_IN);
    gpio_disable_pulls(m_dio1_pin);

    return true;
}

bool CSX1262HAL::hardwareReset() {
    if (m_rst_pin == SX1262_HAL_PIN_INVALID) return false;

    rstLow();
    CTimeout::delay_ms(SX1262_HAL_RESET_PULSE_MS);
    rstHigh();
    CTimeout::delay_ms(SX1262_HAL_RESET_STABILIZATION_MS);

    return waitNotBusy(SX1262_HAL_RESET_BUSY_TIMEOUT_MS);
}

bool CSX1262HAL::waitNotBusy(uint32_t timeout_ms) {
    CTimeout timeout(timeout_ms);

    while (getBusyPin()) {
        if (timeout.isExpired()) {
            return false;  // Timeout
        }
        CTimeout::delay_us(SX1262_HAL_BUSY_POLL_DELAY_US);
    }

    return true;
}

bool CSX1262HAL::writeCommand(uint8_t opcode) {
    return writeCommand(opcode, nullptr, 0);
}

bool CSX1262HAL::writeCommand(uint8_t opcode, const uint8_t* params, uint8_t length) {
    if (!waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS)) return false;

    csLow();
    m_spi->u8Transfer(opcode);

    for (uint8_t i = 0; i < length; i++) {
        m_spi->u8Transfer(params[i]);
    }

    csHigh();

    // Wait for BUSY to go HIGH first (command accepted)
    CTimeout busy_high_timeout(SX1262_HAL_BUSY_HIGH_TIMEOUT_MS);
    while (!getBusyPin()) {
        if (busy_high_timeout.isExpired()) break;
        CTimeout::delay_us(SX1262_HAL_BUSY_HIGH_POLL_US);
    }

    // Now wait for BUSY to go LOW (command complete)
    return waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS);
}

bool CSX1262HAL::readCommand(uint8_t opcode, uint8_t* data, uint8_t length) {
    if (!waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS)) return false;

    csLow();
    m_spi->u8Transfer(opcode);
    m_spi->u8Transfer(0x00);  // NOP byte (status)

    for (uint8_t i = 0; i < length; i++) {
        data[i] = m_spi->u8Transfer(0x00);
    }

    csHigh();
    return true;
}

bool CSX1262HAL::writeRegister(uint16_t address, const uint8_t* data, uint8_t length) {
    if (!waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS)) return false;

    csLow();
    m_spi->u8Transfer(SX1262_CMD_WRITE_REGISTER);
    m_spi->u8Transfer((address >> 8) & 0xFF);  // Address MSB
    m_spi->u8Transfer(address & 0xFF);         // Address LSB

    for (uint8_t i = 0; i < length; i++) {
        m_spi->u8Transfer(data[i]);
    }

    csHigh();

    // Wait for BUSY to go HIGH then LOW
    CTimeout busy_high_timeout(SX1262_HAL_BUSY_HIGH_TIMEOUT_MS);
    while (!getBusyPin()) {
        if (busy_high_timeout.isExpired()) break;
        CTimeout::delay_us(SX1262_HAL_BUSY_HIGH_POLL_US);
    }
    return waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS);
}

bool CSX1262HAL::readRegister(uint16_t address, uint8_t* data, uint8_t length) {
    if (!waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS)) return false;

    csLow();
    m_spi->u8Transfer(SX1262_CMD_READ_REGISTER);
    m_spi->u8Transfer((address >> 8) & 0xFF);
    m_spi->u8Transfer(address & 0xFF);
    m_spi->u8Transfer(0x00);  // NOP byte

    for (uint8_t i = 0; i < length; i++) {
        data[i] = m_spi->u8Transfer(0x00);
    }

    csHigh();
    return true;
}

bool CSX1262HAL::writeBuffer(uint8_t offset, const uint8_t* data, uint8_t length) {
    if (!waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS)) return false;

    csLow();
    m_spi->u8Transfer(SX1262_CMD_WRITE_BUFFER);
    m_spi->u8Transfer(offset);

    for (uint8_t i = 0; i < length; i++) {
        m_spi->u8Transfer(data[i]);
    }

    csHigh();

    // Wait for BUSY to go HIGH then LOW
    CTimeout busy_high_timeout(SX1262_HAL_BUSY_HIGH_TIMEOUT_MS);
    while (!getBusyPin()) {
        if (busy_high_timeout.isExpired()) break;
        CTimeout::delay_us(SX1262_HAL_BUSY_HIGH_POLL_US);
    }
    return waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS);
}

bool CSX1262HAL::readBuffer(uint8_t offset, uint8_t* data, uint8_t length) {
    if (!waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS)) return false;

    csLow();
    m_spi->u8Transfer(SX1262_CMD_READ_BUFFER);
    m_spi->u8Transfer(offset);
    m_spi->u8Transfer(0x00);  // NOP byte

    for (uint8_t i = 0; i < length; i++) {
        data[i] = m_spi->u8Transfer(0x00);
    }

    csHigh();
    return true;
}

uint8_t CSX1262HAL::getStatus() {
    if (!waitNotBusy(SX1262_HAL_SPI_BUSY_TIMEOUT_MS)) return 0xFF;

    csLow();
    m_spi->u8Transfer(SX1262_CMD_GET_STATUS);
    uint8_t status = m_spi->u8Transfer(0x00);
    csHigh();

    return status;
}

bool CSX1262HAL::isBusy() {
    return getBusyPin();
}

//==============================================================================
// Private Helpers
//==============================================================================

void CSX1262HAL::csLow() {
    gpio_put(m_cs_pin, 0);
}

void CSX1262HAL::csHigh() {
    gpio_put(m_cs_pin, 1);
}

void CSX1262HAL::rstLow() {
    if (m_rst_pin != SX1262_HAL_PIN_INVALID) {
        gpio_put(m_rst_pin, 0);
    }
}

void CSX1262HAL::rstHigh() {
    if (m_rst_pin != SX1262_HAL_PIN_INVALID) {
        gpio_put(m_rst_pin, 1);
    }
}

bool CSX1262HAL::getBusyPin() {
    return gpio_get(m_busy_pin);
}
