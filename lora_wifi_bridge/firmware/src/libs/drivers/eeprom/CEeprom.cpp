/**
 * @file CEeprom.cpp
 * @brief Generic I2C EEPROM driver implementation
 *
 * Supports:
 * - 24LC16: 1-byte addressing with block bits in I2C address
 * - 24LC32/64/256: 2-byte addressing
 */

#include "CEeprom.h"
#include "CI2C.h"
#include "CTimeout.h"
#include <string.h>

#define EEPROM_I2C_TIMEOUT_MS  50

// 24LC16 and smaller use 1-byte addressing
#define EEPROM_1BYTE_ADDR_MAX_SIZE  2048

CEeprom::CEeprom(CI2C* pI2c, uint16_t size, uint8_t pageSize, uint8_t addr)
    : m_pI2c(pI2c)
    , m_addr(addr)
    , m_size(size)
    , m_pageSize(pageSize)
{
}

// Helper: check if this is a small EEPROM with 1-byte addressing
bool CEeprom::is1ByteAddressing() const {
    return (m_size <= EEPROM_1BYTE_ADDR_MAX_SIZE);
}

// Helper: get I2C device address for given memory address (24LC16 has block bits)
uint8_t CEeprom::getDeviceAddr(uint16_t memAddr) const {
    if (is1ByteAddressing()) {
        // 24LC16: Block bits (A10-A8) encoded in I2C address bits 2:0
        return m_addr | ((memAddr >> 8) & 0x07);
    }
    return m_addr;
}

bool CEeprom::isPresent() {
    if (m_pI2c == nullptr) {
        return false;
    }

    // Try to read a single byte from address 0
    uint8_t l_dummy;
    uint8_t l_byteAddr = 0;

    if (is1ByteAddressing()) {
        // 24LC16: send 1 address byte
        return m_pI2c->writeRead(m_addr, &l_byteAddr, 1, &l_dummy, 1, EEPROM_I2C_TIMEOUT_MS);
    } else {
        // 24LC32+: send 2 address bytes
        uint8_t l_addrBuf[2] = {0, 0};
        return m_pI2c->writeRead(m_addr, l_addrBuf, 2, &l_dummy, 1, EEPROM_I2C_TIMEOUT_MS);
    }
}

bool CEeprom::read(uint16_t memAddr, uint8_t* pData, size_t len) {
    if (m_pI2c == nullptr || pData == nullptr || len == 0) {
        return false;
    }

    // Check bounds
    if (memAddr + len > m_size) {
        return false;
    }

    if (is1ByteAddressing()) {
        // 24LC16: May need to read across block boundaries (256 bytes each)
        size_t l_bytesRead = 0;

        while (l_bytesRead < len) {
            uint16_t l_currentAddr = memAddr + l_bytesRead;
            uint8_t l_deviceAddr = getDeviceAddr(l_currentAddr);
            uint8_t l_byteAddr = l_currentAddr & 0xFF;

            // Calculate bytes remaining in this block
            size_t l_bytesInBlock = 256 - l_byteAddr;
            size_t l_bytesToRead = len - l_bytesRead;
            if (l_bytesToRead > l_bytesInBlock) {
                l_bytesToRead = l_bytesInBlock;
            }

            // Read from this block
            if (!m_pI2c->writeRead(l_deviceAddr, &l_byteAddr, 1,
                                   pData + l_bytesRead, l_bytesToRead,
                                   EEPROM_I2C_TIMEOUT_MS)) {
                return false;
            }

            l_bytesRead += l_bytesToRead;
        }
        return true;
    } else {
        // 24LC32+: 2-byte addressing, single transaction
        uint8_t l_addrBuf[2];
        l_addrBuf[0] = (memAddr >> 8) & 0xFF;
        l_addrBuf[1] = memAddr & 0xFF;
        return m_pI2c->writeRead(m_addr, l_addrBuf, 2, pData, len, EEPROM_I2C_TIMEOUT_MS);
    }
}

bool CEeprom::write(uint16_t memAddr, const uint8_t* pData, size_t len) {
    if (m_pI2c == nullptr || pData == nullptr || len == 0) {
        return false;
    }

    // Check bounds
    if (memAddr + len > m_size) {
        return false;
    }

    size_t l_bytesWritten = 0;

    while (l_bytesWritten < len) {
        // Calculate bytes until end of current page
        uint16_t l_currentAddr = memAddr + l_bytesWritten;
        uint8_t l_pageOffset = l_currentAddr % m_pageSize;
        uint8_t l_bytesInPage = m_pageSize - l_pageOffset;

        // Don't write more than remaining data
        size_t l_bytesToWrite = len - l_bytesWritten;
        if (l_bytesToWrite > l_bytesInPage) {
            l_bytesToWrite = l_bytesInPage;
        }

        // Write this chunk
        if (!writePage(l_currentAddr, pData + l_bytesWritten, l_bytesToWrite)) {
            return false;
        }

        l_bytesWritten += l_bytesToWrite;
    }

    return true;
}

bool CEeprom::writePage(uint16_t memAddr, const uint8_t* pData, size_t len) {
    if (len == 0 || len > m_pageSize) {
        return false;
    }

    int l_ret;

    if (is1ByteAddressing()) {
        // 24LC16: 1 address byte + data
        uint8_t l_deviceAddr = getDeviceAddr(memAddr);
        uint8_t l_buffer[1 + 16];  // Max page size is 16 for 24LC16
        l_buffer[0] = memAddr & 0xFF;  // Lower 8 bits only
        memcpy(l_buffer + 1, pData, len);

        l_ret = m_pI2c->write(l_deviceAddr, l_buffer, 1 + len, false, EEPROM_I2C_TIMEOUT_MS);
        if (l_ret != (int)(1 + len)) {
            return false;
        }
    } else {
        // 24LC32+: 2 address bytes + data
        uint8_t l_buffer[2 + 64];  // Max page size is 64 for 24LC256
        l_buffer[0] = (memAddr >> 8) & 0xFF;
        l_buffer[1] = memAddr & 0xFF;
        memcpy(l_buffer + 2, pData, len);

        l_ret = m_pI2c->write(m_addr, l_buffer, 2 + len, false, EEPROM_I2C_TIMEOUT_MS);
        if (l_ret != (int)(2 + len)) {
            return false;
        }
    }

    // Wait for write cycle to complete
    return waitWriteComplete(memAddr);
}

bool CEeprom::waitWriteComplete(uint16_t memAddr) {
    // ACK polling: EEPROM will NACK until write cycle completes
    CTimeout l_timeout(EEPROM_WRITE_CYCLE_MS * 2);  // 2x safety margin

    uint8_t l_dummy;

    while (!l_timeout.isExpired()) {
        bool l_ready;

        if (is1ByteAddressing()) {
            // 24LC16: use correct device address for block
            uint8_t l_deviceAddr = getDeviceAddr(memAddr);
            uint8_t l_byteAddr = 0;
            l_ready = m_pI2c->writeRead(l_deviceAddr, &l_byteAddr, 1, &l_dummy, 1, EEPROM_I2C_TIMEOUT_MS);
        } else {
            // 24LC32+: 2-byte address
            uint8_t l_addrBuf[2] = {0, 0};
            l_ready = m_pI2c->writeRead(m_addr, l_addrBuf, 2, &l_dummy, 1, EEPROM_I2C_TIMEOUT_MS);
        }

        if (l_ready) {
            return true;
        }

        // Small delay before retry
        CTimeout::delay_us(100);
    }

    return false;
}

bool CEeprom::readByte(uint16_t memAddr, uint8_t* pValue) {
    return read(memAddr, pValue, 1);
}

bool CEeprom::writeByte(uint16_t memAddr, uint8_t value) {
    return write(memAddr, &value, 1);
}
