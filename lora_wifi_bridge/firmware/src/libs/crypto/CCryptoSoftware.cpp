/**
 * @file CCryptoSoftware.cpp
 * @brief Software crypto provider implementation
 *
 * AES-CMAC implementation per RFC 4493.
 */

#include "CCryptoSoftware.h"
#include <string.h>
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "hardware/structs/rosc.h"

// AES-CMAC constant Rb (for 128-bit block)
static const uint8_t CMAC_RB = 0x87;

CCryptoSoftware::CCryptoSoftware()
    : m_initialized(false) {
    memset(m_key, 0, sizeof(m_key));
}

bool CCryptoSoftware::init(const uint8_t* pPsk, uint8_t len) {
    // If already initialized, return success (allows re-init from rf_protocol)
    if (m_initialized) {
        return true;
    }

    if (pPsk == nullptr || len != AES_KEYLEN) {
        return false;
    }

    memcpy(m_key, pPsk, AES_KEYLEN);
    m_initialized = true;
    return true;
}

bool CCryptoSoftware::isInitialized() const {
    return m_initialized;
}

bool CCryptoSoftware::aesCtr(const uint8_t* pNonce, const uint8_t* pInput,
                             uint8_t* pOutput, uint8_t len) {
    if (!m_initialized || pNonce == nullptr || pInput == nullptr || pOutput == nullptr) {
        return false;
    }

    if (len == 0) {
        return true;
    }

    // Build IV: [nonce 12B][counter 4B starting at 0]
    struct AES_ctx ctx;
    uint8_t iv[AES_BLOCKLEN];
    memcpy(iv, pNonce, 12);
    iv[12] = 0;
    iv[13] = 0;
    iv[14] = 0;
    iv[15] = 0;

    AES_init_ctx_iv(&ctx, m_key, iv);

    // Copy input to output (CTR works in-place)
    if (pOutput != pInput) {
        memcpy(pOutput, pInput, len);
    }

    AES_CTR_xcrypt_buffer(&ctx, pOutput, len);
    return true;
}

bool CCryptoSoftware::aesCmac(const uint8_t* pData, uint8_t dataLen,
                              uint8_t* pMac, uint8_t macLen) {
    if (!m_initialized || pMac == nullptr || macLen == 0 || macLen > AES_BLOCKLEN) {
        return false;
    }

    // Generate subkeys K1 and K2
    uint8_t K1[AES_BLOCKLEN];
    uint8_t K2[AES_BLOCKLEN];
    generateSubkeys(K1, K2);

    // Number of blocks
    uint8_t n = (dataLen == 0) ? 1 : ((dataLen + AES_BLOCKLEN - 1) / AES_BLOCKLEN);
    bool complete = (dataLen > 0) && ((dataLen % AES_BLOCKLEN) == 0);

    // Prepare last block
    uint8_t M_last[AES_BLOCKLEN];
    memset(M_last, 0, AES_BLOCKLEN);

    if (complete) {
        // Complete block: XOR with K1
        memcpy(M_last, pData + (n - 1) * AES_BLOCKLEN, AES_BLOCKLEN);
        xorBlock(M_last, K1);
    } else {
        // Incomplete block: pad and XOR with K2
        uint8_t remaining = dataLen % AES_BLOCKLEN;
        if (dataLen > 0) {
            memcpy(M_last, pData + (n - 1) * AES_BLOCKLEN, remaining);
        }
        M_last[remaining] = 0x80;  // Padding: 10*
        xorBlock(M_last, K2);
    }

    // CBC-MAC calculation
    struct AES_ctx ctx;
    AES_init_ctx(&ctx, m_key);

    uint8_t X[AES_BLOCKLEN];
    memset(X, 0, AES_BLOCKLEN);

    // Process all blocks except last
    for (uint8_t i = 0; i < n - 1; i++) {
        xorBlock(X, pData + i * AES_BLOCKLEN);
        AES_ECB_encrypt(&ctx, X);
    }

    // Process last block
    xorBlock(X, M_last);
    AES_ECB_encrypt(&ctx, X);

    // Truncate to requested MAC length
    memcpy(pMac, X, macLen);
    return true;
}

bool CCryptoSoftware::randomBytes(uint8_t* pBuffer, uint8_t len) {
    if (pBuffer == nullptr) {
        return false;
    }

    // Use ROSC as entropy source (RP2350)
    for (uint8_t i = 0; i < len; i++) {
        uint8_t byte = 0;
        for (int bit = 0; bit < 8; bit++) {
            // Wait for ROSC random bit
            while ((rosc_hw->randombit & 1) == 0) {
                tight_loop_contents();
            }
            byte = (byte << 1) | (rosc_hw->randombit & 1);
        }
        pBuffer[i] = byte;
    }

    return true;
}

uint32_t CCryptoSoftware::getDeviceId() {
    pico_unique_board_id_t id;
    pico_get_unique_board_id(&id);

    // Use first 4 bytes of 8-byte unique ID
    return ((uint32_t)id.id[0] << 24) |
           ((uint32_t)id.id[1] << 16) |
           ((uint32_t)id.id[2] << 8) |
           ((uint32_t)id.id[3]);
}

void CCryptoSoftware::xorBlock(uint8_t* pDst, const uint8_t* pSrc) {
    for (int i = 0; i < AES_BLOCKLEN; i++) {
        pDst[i] ^= pSrc[i];
    }
}

void CCryptoSoftware::leftShiftBlock(uint8_t* pBlock) {
    uint8_t overflow = 0;
    for (int i = AES_BLOCKLEN - 1; i >= 0; i--) {
        uint8_t next_overflow = (pBlock[i] & 0x80) ? 1 : 0;
        pBlock[i] = (pBlock[i] << 1) | overflow;
        overflow = next_overflow;
    }
}

void CCryptoSoftware::generateSubkeys(uint8_t* pK1, uint8_t* pK2) {
    // L = AES_K(0^128)
    struct AES_ctx ctx;
    AES_init_ctx(&ctx, m_key);

    uint8_t L[AES_BLOCKLEN];
    memset(L, 0, AES_BLOCKLEN);
    AES_ECB_encrypt(&ctx, L);

    // K1 = L << 1
    memcpy(pK1, L, AES_BLOCKLEN);
    bool msb = (L[0] & 0x80) != 0;
    leftShiftBlock(pK1);
    if (msb) {
        pK1[AES_BLOCKLEN - 1] ^= CMAC_RB;
    }

    // K2 = K1 << 1
    memcpy(pK2, pK1, AES_BLOCKLEN);
    msb = (pK1[0] & 0x80) != 0;
    leftShiftBlock(pK2);
    if (msb) {
        pK2[AES_BLOCKLEN - 1] ^= CMAC_RB;
    }
}
