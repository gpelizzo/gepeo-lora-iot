/**
 * @file CSPI.cpp
 * @brief Generic SPI Master driver implementation for RP2350
 *
 * Wrapper around Pico SDK hardware_spi for consistent interface.
 * Configuration:
 * - SPI Mode 0 (CPOL=0, CPHA=0)
 * - MSB first
 * - 8-bit data
 */

#include "CSPI.h"
#include "hardware/gpio.h"

//==============================================================================
// Constructor
//==============================================================================

CSPI::CSPI(spi_inst_t* spi_inst, uint8_t sck_pin, uint8_t mosi_pin,
           uint8_t miso_pin, uint32_t frequency)
    : m_spi(spi_inst)
    , m_sck_pin(sck_pin)
    , m_mosi_pin(mosi_pin)
    , m_miso_pin(miso_pin)
    , m_frequency(frequency)
    , m_actual_frequency(0)
    , m_initialized(false)
{
    if (m_spi == nullptr) {
        return;
    }

    // Initialize SPI at requested frequency
    // Returns actual frequency achieved
    m_actual_frequency = spi_init(m_spi, m_frequency);

    // Set SPI format: 8 bits, Mode 0 (CPOL=0, CPHA=0), MSB first
    spi_set_format(m_spi, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    // Configure GPIO pins for SPI function
    gpio_set_function(m_sck_pin, GPIO_FUNC_SPI);
    gpio_set_function(m_mosi_pin, GPIO_FUNC_SPI);
    gpio_set_function(m_miso_pin, GPIO_FUNC_SPI);

    m_initialized = true;
}

//==============================================================================
// Public Methods
//==============================================================================

uint8_t CSPI::u8Transfer(uint8_t tx_data) {
    if (!m_initialized) {
        return 0xFF;
    }

    uint8_t rx_data;
    spi_write_read_blocking(m_spi, &tx_data, &rx_data, 1);
    return rx_data;
}

void CSPI::vTransfer(const uint8_t* tx_buffer, uint8_t* rx_buffer, size_t length) {
    if (!m_initialized || length == 0) {
        return;
    }

    if (tx_buffer != nullptr && rx_buffer != nullptr) {
        // Full duplex transfer
        spi_write_read_blocking(m_spi, tx_buffer, rx_buffer, length);
    } else if (tx_buffer != nullptr) {
        // Write only
        spi_write_blocking(m_spi, tx_buffer, length);
    } else if (rx_buffer != nullptr) {
        // Read only (send 0x00)
        spi_read_blocking(m_spi, 0x00, rx_buffer, length);
    }
}

void CSPI::vWrite(const uint8_t* tx_buffer, size_t length) {
    if (!m_initialized || tx_buffer == nullptr || length == 0) {
        return;
    }
    spi_write_blocking(m_spi, tx_buffer, length);
}

void CSPI::vRead(uint8_t* rx_buffer, size_t length) {
    if (!m_initialized || rx_buffer == nullptr || length == 0) {
        return;
    }
    spi_read_blocking(m_spi, 0x00, rx_buffer, length);
}
