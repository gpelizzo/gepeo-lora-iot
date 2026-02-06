/**
 * @file CEeprom.h
 * @brief Generic I2C EEPROM driver
 *
 * Supports:
 * - 24LC16:  2KB  (16 Kbit), page 16, 1-byte addressing with block bits in I2C addr
 * - 24LC32:  4KB  (32 Kbit), page 32, 2-byte addressing
 * - 24LC64:  8KB  (64 Kbit), page 32, 2-byte addressing
 * - 24LC256: 32KB (256 Kbit), page 64, 2-byte addressing
 *
 * Uses CI2C abstraction layer for I2C communication.
 * No FreeRTOS dependency - synchronization handled at application level.
 */

#ifndef CEEPROM_H
#define CEEPROM_H

#include <stdint.h>
#include <stddef.h>

// Forward declaration
class CI2C;

// EEPROM sizes
#define EEPROM_SIZE_24LC16      2048
#define EEPROM_SIZE_24LC32      4096
#define EEPROM_SIZE_24LC64      8192
#define EEPROM_SIZE_24LC256     32768

// Page sizes
#define EEPROM_PAGE_SIZE_24LC16     16
#define EEPROM_PAGE_SIZE_24LC32     32
#define EEPROM_PAGE_SIZE_24LC64     32
#define EEPROM_PAGE_SIZE_24LC256    64

// Default I2C address (A2=A1=A0=0)
#define EEPROM_I2C_ADDR         0x50

// Write cycle time (max 5ms per datasheet)
#define EEPROM_WRITE_CYCLE_MS   5

/**
 * @class CEeprom
 * @brief Generic I2C EEPROM driver with 2-byte addressing
 */
class CEeprom {
public:
    /**
     * @brief Construct EEPROM driver
     * @param pI2c Pointer to CI2C instance (already initialized in main)
     * @param size EEPROM size in bytes (use EEPROM_SIZE_xxx defines)
     * @param pageSize Page size in bytes (use EEPROM_PAGE_SIZE_xxx defines)
     * @param addr I2C address (default 0x50)
     */
    CEeprom(CI2C* pI2c, uint16_t size, uint8_t pageSize,
            uint8_t addr = EEPROM_I2C_ADDR);

    /**
     * @brief Check if EEPROM is present on bus
     * @return true if EEPROM responds to address
     */
    bool isPresent();

    /**
     * @brief Read data from EEPROM
     * @param memAddr Memory address to read from
     * @param pData Buffer to store read data
     * @param len Number of bytes to read
     * @return true if successful, false on error
     */
    bool read(uint16_t memAddr, uint8_t* pData, size_t len);

    /**
     * @brief Write data to EEPROM
     * @param memAddr Memory address to write to
     * @param pData Data to write
     * @param len Number of bytes to write
     * @return true if successful, false on error
     * @note Handles page boundaries automatically
     */
    bool write(uint16_t memAddr, const uint8_t* pData, size_t len);

    /**
     * @brief Read single byte from EEPROM
     * @param memAddr Memory address to read from
     * @param pValue Pointer to store read value
     * @return true if successful, false on error
     */
    bool readByte(uint16_t memAddr, uint8_t* pValue);

    /**
     * @brief Write single byte to EEPROM
     * @param memAddr Memory address to write to
     * @param value Value to write
     * @return true if successful, false on error
     */
    bool writeByte(uint16_t memAddr, uint8_t value);

    /**
     * @brief Get EEPROM size
     * @return Size in bytes
     */
    uint16_t getSize() const { return m_size; }

    /**
     * @brief Get page size
     * @return Page size in bytes
     */
    uint8_t getPageSize() const { return m_pageSize; }

private:
    CI2C* m_pI2c;
    uint8_t m_addr;
    uint16_t m_size;
    uint8_t m_pageSize;

    /**
     * @brief Check if EEPROM uses 1-byte addressing (24LC16 and smaller)
     * @return true for 1-byte addr (24LC16), false for 2-byte addr (24LC32+)
     */
    bool is1ByteAddressing() const;

    /**
     * @brief Get I2C device address for memory address
     * For 24LC16, block bits are encoded in the I2C address
     * @param memAddr Memory address
     * @return I2C device address to use
     */
    uint8_t getDeviceAddr(uint16_t memAddr) const;

    /**
     * @brief Write a single page (or partial page)
     * @param memAddr Memory address (must be within page boundary)
     * @param pData Data to write
     * @param len Number of bytes (must not cross page boundary)
     * @return true if successful, false on error
     */
    bool writePage(uint16_t memAddr, const uint8_t* pData, size_t len);

    /**
     * @brief Wait for write cycle to complete (ACK polling)
     * @param memAddr Memory address (needed for 24LC16 block address)
     * @return true if EEPROM ready, false on timeout
     */
    bool waitWriteComplete(uint16_t memAddr);
};

#endif // CEEPROM_H
