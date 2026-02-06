/**
 * @file CCryptoAtecc608.cpp
 * @brief Hardware crypto provider using ATECC608
 *
 * AES-CTR and AES-CMAC built on top of ATECC608's AES-ECB.
 * PSK stored in slot 10, never exposed outside secure element.
 */

#include "CCryptoAtecc608.h"
#include "config.h"
#include "libs/drivers/atecc608/CATECC608.h"
#include "libs/utils/debug/debug_config.h"
#include <string.h>

// AES-CMAC constant Rb (for 128-bit block)
static const uint8_t CMAC_RB = 0x87;

CCryptoAtecc608::CCryptoAtecc608(CATECC608* pAtecc, SemaphoreHandle_t mutexI2c)
    : m_pAtecc(pAtecc)
    , m_mutexI2c(mutexI2c)
    , m_initialized(false)
    , m_deviceId(0)
{
}

bool CCryptoAtecc608::init(const uint8_t* pPsk, uint8_t len) {
    (void)pPsk;  // PSK already in ATECC608 slot 10, don't overwrite
    (void)len;

    if (m_pAtecc == nullptr || !m_pAtecc->isInitialized()) {
        return false;
    }

    // PSK is already stored in ATECC608 slot 10 (provisioned via settings tool)
    // We don't write it here to avoid overwriting with defaults on every boot

    // Cache device ID from serial number
    uint8_t l_serial[9];
    if (m_pAtecc->getSerialNumber(l_serial) == ATECC_OK) {
        m_deviceId = ((uint32_t)l_serial[0] << 24) |
                     ((uint32_t)l_serial[1] << 16) |
                     ((uint32_t)l_serial[2] << 8) |
                     ((uint32_t)l_serial[3]);
    }

    m_initialized = true;
    return true;
}

bool CCryptoAtecc608::isInitialized() const {
    return m_initialized;
}

bool CCryptoAtecc608::storePsk(const uint8_t* pPsk, uint8_t len) {
    if (m_pAtecc == nullptr || pPsk == nullptr || len != 16) {
        return false;
    }

    // Write PSK to slot as AES key
    ATECC608_Status l_status = m_pAtecc->writeAesKey(ATECC_PSK_SLOT, pPsk);
    return (l_status == ATECC_OK);
}

bool CCryptoAtecc608::aesCtr(const uint8_t* pNonce, const uint8_t* pInput,
                              uint8_t* pOutput, uint8_t len) {
    if (!m_initialized || pNonce == nullptr || pInput == nullptr || pOutput == nullptr) {
        return false;
    }

    if (len == 0) {
        return true;
    }

    // CTR mode: encrypt counter blocks and XOR with plaintext
    uint8_t l_counter[AES_BLOCK_SIZE];
    uint8_t l_keystream[AES_BLOCK_SIZE];

    // Build initial counter: [nonce 12B][counter 4B]
    memcpy(l_counter, pNonce, 12);
    l_counter[12] = 0;
    l_counter[13] = 0;
    l_counter[14] = 0;
    l_counter[15] = 0;

    uint8_t l_offset = 0;
    while (l_offset < len) {
        // Encrypt counter block
        if (!aesEcbEncrypt(l_counter, l_keystream)) {
            return false;
        }

        // XOR with input
        uint8_t l_blockLen = (len - l_offset > AES_BLOCK_SIZE) ? AES_BLOCK_SIZE : (len - l_offset);
        for (uint8_t i = 0; i < l_blockLen; i++) {
            pOutput[l_offset + i] = pInput[l_offset + i] ^ l_keystream[i];
        }

        l_offset += l_blockLen;

        // Increment counter (big-endian, last 4 bytes)
        for (int i = AES_BLOCK_SIZE - 1; i >= 12; i--) {
            if (++l_counter[i] != 0) break;
        }
    }

    return true;
}

bool CCryptoAtecc608::aesCmac(const uint8_t* pData, uint8_t dataLen,
                               uint8_t* pMac, uint8_t macLen) {
    if (!m_initialized || pMac == nullptr || macLen == 0 || macLen > AES_BLOCK_SIZE) {
        return false;
    }

    // Generate subkeys K1 and K2
    uint8_t l_K1[AES_BLOCK_SIZE];
    uint8_t l_K2[AES_BLOCK_SIZE];
    if (!generateSubkeys(l_K1, l_K2)) {
        return false;
    }

    // Number of blocks
    uint8_t l_n = (dataLen == 0) ? 1 : ((dataLen + AES_BLOCK_SIZE - 1) / AES_BLOCK_SIZE);
    bool l_complete = (dataLen > 0) && ((dataLen % AES_BLOCK_SIZE) == 0);

    // Prepare last block
    uint8_t l_Mlast[AES_BLOCK_SIZE];
    memset(l_Mlast, 0, AES_BLOCK_SIZE);

    if (l_complete) {
        // Complete block: XOR with K1
        memcpy(l_Mlast, pData + (l_n - 1) * AES_BLOCK_SIZE, AES_BLOCK_SIZE);
        xorBlock(l_Mlast, l_K1);
    } else {
        // Incomplete block: pad and XOR with K2
        uint8_t l_remaining = dataLen % AES_BLOCK_SIZE;
        if (dataLen > 0) {
            memcpy(l_Mlast, pData + (l_n - 1) * AES_BLOCK_SIZE, l_remaining);
        }
        l_Mlast[l_remaining] = 0x80;  // Padding: 10*
        xorBlock(l_Mlast, l_K2);
    }

    // CBC-MAC calculation
    uint8_t l_X[AES_BLOCK_SIZE];
    memset(l_X, 0, AES_BLOCK_SIZE);

    // Process all blocks except last
    for (uint8_t i = 0; i < l_n - 1; i++) {
        xorBlock(l_X, pData + i * AES_BLOCK_SIZE);
        if (!aesEcbEncrypt(l_X, l_X)) {
            return false;
        }
    }

    // Process last block
    xorBlock(l_X, l_Mlast);
    if (!aesEcbEncrypt(l_X, l_X)) {
        return false;
    }

    // Truncate to requested MAC length
    memcpy(pMac, l_X, macLen);
    return true;
}

bool CCryptoAtecc608::randomBytes(uint8_t* pBuffer, uint8_t len) {
    if (m_pAtecc == nullptr || pBuffer == nullptr || m_mutexI2c == nullptr) {
        return false;
    }

    bool l_result = false;
    if (xSemaphoreTake(m_mutexI2c, pdMS_TO_TICKS(CRYPTO_I2C_MUTEX_TIMEOUT_MS)) == pdTRUE) {
        ATECC608_Status l_status = m_pAtecc->generateRandom(pBuffer, len);
        xSemaphoreGive(m_mutexI2c);
        l_result = (l_status == ATECC_OK);
    }
    return l_result;
}

uint32_t CCryptoAtecc608::getDeviceId() {
    return m_deviceId;
}

void CCryptoAtecc608::xorBlock(uint8_t* pDst, const uint8_t* pSrc) {
    for (int i = 0; i < AES_BLOCK_SIZE; i++) {
        pDst[i] ^= pSrc[i];
    }
}

void CCryptoAtecc608::leftShiftBlock(uint8_t* pBlock) {
    uint8_t l_overflow = 0;
    for (int i = AES_BLOCK_SIZE - 1; i >= 0; i--) {
        uint8_t l_nextOverflow = (pBlock[i] & 0x80) ? 1 : 0;
        pBlock[i] = (pBlock[i] << 1) | l_overflow;
        l_overflow = l_nextOverflow;
    }
}

bool CCryptoAtecc608::aesEcbEncrypt(const uint8_t* pInput, uint8_t* pOutput) {
    if (m_pAtecc == nullptr || m_mutexI2c == nullptr) {
        return false;
    }

    bool l_result = false;
    if (xSemaphoreTake(m_mutexI2c, pdMS_TO_TICKS(CRYPTO_I2C_MUTEX_TIMEOUT_MS)) == pdTRUE) {
        // Wake the chip before AES operation
        m_pAtecc->wake();
        ATECC608_Status l_status = m_pAtecc->aesEncrypt(ATECC_PSK_SLOT, pInput, pOutput);
        xSemaphoreGive(m_mutexI2c);
        if (l_status != ATECC_OK) {
            DEBUG_PRINTF("[CRYPTO] aesEcbEncrypt FAILED: %d\r\n", l_status);
        }
        l_result = (l_status == ATECC_OK);
    } else {
        DEBUG_PRINTF("[CRYPTO] aesEcbEncrypt mutex timeout\r\n");
    }
    return l_result;
}

bool CCryptoAtecc608::generateSubkeys(uint8_t* pK1, uint8_t* pK2) {
    // L = AES_K(0^128)
    uint8_t l_L[AES_BLOCK_SIZE];
    memset(l_L, 0, AES_BLOCK_SIZE);
    if (!aesEcbEncrypt(l_L, l_L)) {
        return false;
    }

    // K1 = L << 1
    memcpy(pK1, l_L, AES_BLOCK_SIZE);
    bool l_msb = (l_L[0] & 0x80) != 0;
    leftShiftBlock(pK1);
    if (l_msb) {
        pK1[AES_BLOCK_SIZE - 1] ^= CMAC_RB;
    }

    // K2 = K1 << 1
    memcpy(pK2, pK1, AES_BLOCK_SIZE);
    l_msb = (pK1[0] & 0x80) != 0;
    leftShiftBlock(pK2);
    if (l_msb) {
        pK2[AES_BLOCK_SIZE - 1] ^= CMAC_RB;
    }

    return true;
}
