/**
 * @file CSPI.h
 * @brief Generic SPI Master driver for RP2350 (Pico SDK)
 *
 * Simple SPI driver wrapper around Pico SDK hardware_spi.
 * Provides consistent interface with timeout support.
 */

#ifndef CSPI_H
#define CSPI_H

#include "hardware/spi.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/**
 * @class CSPI
 * @brief SPI Master driver using Pico SDK
 */
class CSPI {
public:
    /**
     * @brief Constructor - Initialize SPI Master
     * @param spi_inst SPI instance (spi0 or spi1)
     * @param sck_pin GPIO pin for SCK
     * @param mosi_pin GPIO pin for MOSI (TX)
     * @param miso_pin GPIO pin for MISO (RX)
     * @param frequency SPI clock frequency in Hz (default 1MHz)
     */
    CSPI(spi_inst_t* spi_inst, uint8_t sck_pin, uint8_t mosi_pin,
         uint8_t miso_pin, uint32_t frequency = 1000000);

    /**
     * @brief Check if SPI initialized successfully
     * @return true if valid
     */
    bool bIsValid() const { return m_initialized; }

    /**
     * @brief Get actual SPI frequency after initialization
     * @return Actual frequency in Hz
     */
    uint32_t getActualFrequency() const { return m_actual_frequency; }

    /**
     * @brief Transfer one byte (send and receive simultaneously)
     * @param tx_data Byte to transmit
     * @return Received byte
     */
    uint8_t u8Transfer(uint8_t tx_data);

    /**
     * @brief Transfer multiple bytes
     * @param tx_buffer Transmit buffer (NULL to send 0x00)
     * @param rx_buffer Receive buffer (NULL to discard)
     * @param length Number of bytes
     */
    void vTransfer(const uint8_t* tx_buffer, uint8_t* rx_buffer, size_t length);

    /**
     * @brief Write multiple bytes (ignore received data)
     * @param tx_buffer Transmit buffer
     * @param length Number of bytes
     */
    void vWrite(const uint8_t* tx_buffer, size_t length);

    /**
     * @brief Read multiple bytes (send 0x00)
     * @param rx_buffer Receive buffer
     * @param length Number of bytes
     */
    void vRead(uint8_t* rx_buffer, size_t length);

private:
    spi_inst_t* m_spi;
    uint8_t m_sck_pin;
    uint8_t m_mosi_pin;
    uint8_t m_miso_pin;
    uint32_t m_frequency;
    uint32_t m_actual_frequency;
    bool m_initialized;
};

#endif // CSPI_H
