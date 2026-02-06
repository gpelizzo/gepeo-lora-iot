/**
 * @file sx1262_hal.h
 * @brief SX1262 Hardware Abstraction Layer for RP2350
 *
 * Low-level SPI and GPIO operations with BUSY pin handling.
 * All public methods wait for BUSY before SPI operations.
 */

#ifndef SX1262_HAL_H
#define SX1262_HAL_H

#include <stdint.h>
#include <stdbool.h>
#include "../spi/CSPI.h"
#include "sx1262_defs.h"

/**
 * @brief SX1262 Hardware Abstraction Layer
 *
 * Handles SPI communication with BUSY pin synchronization.
 */
class CSX1262HAL {
public:
    /**
     * @brief Constructor
     * @param spi SPI driver instance
     * @param cs_pin Chip select pin (GPIO number)
     * @param busy_pin BUSY status pin (GPIO number)
     * @param rst_pin Reset pin (GPIO number, 0xFF = not used)
     * @param dio1_pin DIO1 interrupt pin (GPIO number)
     */
    CSX1262HAL(CSPI* spi, uint32_t cs_pin, uint32_t busy_pin,
               uint32_t rst_pin, uint32_t dio1_pin);

    /**
     * @brief Initialize HAL (configure pins)
     * @return true if successful
     */
    bool init();

    /**
     * @brief Hardware reset using NRST pin
     * @return true if successful
     */
    bool hardwareReset();

    /**
     * @brief Wait for BUSY pin to go LOW
     * @param timeout_ms Maximum wait time
     * @return true if BUSY=LOW, false if timeout
     *
     * CRITICAL: Must be called before every SPI command!
     */
    bool waitNotBusy(uint32_t timeout_ms = 100);

    /**
     * @brief Write command (no parameters)
     * @param opcode Command opcode
     * @return true if successful
     */
    bool writeCommand(uint8_t opcode);

    /**
     * @brief Write command with parameters
     * @param opcode Command opcode
     * @param params Parameter buffer
     * @param length Parameter count
     * @return true if successful
     */
    bool writeCommand(uint8_t opcode, const uint8_t* params, uint8_t length);

    /**
     * @brief Read command response
     * @param opcode Command opcode
     * @param data Output buffer
     * @param length Bytes to read
     * @return true if successful
     */
    bool readCommand(uint8_t opcode, uint8_t* data, uint8_t length);

    /**
     * @brief Write register(s)
     * @param address Register address (16-bit)
     * @param data Data to write
     * @param length Data length
     * @return true if successful
     */
    bool writeRegister(uint16_t address, const uint8_t* data, uint8_t length);

    /**
     * @brief Read register(s)
     * @param address Register address (16-bit)
     * @param data Output buffer
     * @param length Bytes to read
     * @return true if successful
     */
    bool readRegister(uint16_t address, uint8_t* data, uint8_t length);

    /**
     * @brief Write to TX/RX buffer
     * @param offset Buffer offset (0-255)
     * @param data Data to write
     * @param length Data length
     * @return true if successful
     */
    bool writeBuffer(uint8_t offset, const uint8_t* data, uint8_t length);

    /**
     * @brief Read from TX/RX buffer
     * @param offset Buffer offset (0-255)
     * @param data Output buffer
     * @param length Bytes to read
     * @return true if successful
     */
    bool readBuffer(uint8_t offset, uint8_t* data, uint8_t length);

    /**
     * @brief Get status byte
     * @return Status byte (mode + command status)
     */
    uint8_t getStatus();

    /**
     * @brief Check if BUSY pin is HIGH
     * @return true if busy
     */
    bool isBusy();

private:
    CSPI* m_spi;
    uint32_t m_cs_pin;
    uint32_t m_busy_pin;
    uint32_t m_rst_pin;
    uint32_t m_dio1_pin;

    void csLow();
    void csHigh();
    void rstLow();
    void rstHigh();
    bool getBusyPin();
};

#endif // SX1262_HAL_H
