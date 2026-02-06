/**
 * @file CAesCipher.cpp
 * @brief AES-128 CBC cipher implementation
 */

#include "CAesCipher.h"
#include "aes.h"
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/structs/rosc.h"

CAesCipher::CAesCipher(const uint8_t* pKey) {
    setKey(pKey);
}

void CAesCipher::setKey(const uint8_t* pKey) {
    memcpy(m_key, pKey, AES_KEY_SIZE);
}

void CAesCipher::generateIV(uint8_t* pIv) {
    // Use ROSC (Ring Oscillator) as entropy source
    for (uint8_t i = 0; i < AES_IV_SIZE; i++) {
        uint8_t random = 0;
        for (uint8_t bit = 0; bit < 8; bit++) {
            // Read random bit from ROSC
            random = (random << 1) | (rosc_hw->randombit & 1);
        }
        pIv[i] = random;
    }
}

size_t CAesCipher::addPadding(uint8_t* pData, size_t dataLen) {
    // PKCS7 padding: pad with N bytes of value N
    uint8_t padLen = AES_BLOCK_SIZE - (dataLen % AES_BLOCK_SIZE);
    for (uint8_t i = 0; i < padLen; i++) {
        pData[dataLen + i] = padLen;
    }
    return dataLen + padLen;
}

size_t CAesCipher::removePadding(uint8_t* pData, size_t dataLen) {
    if (dataLen == 0 || dataLen % AES_BLOCK_SIZE != 0) {
        return 0;  // Invalid length
    }

    uint8_t padLen = pData[dataLen - 1];

    // Validate padding
    if (padLen == 0 || padLen > AES_BLOCK_SIZE) {
        return 0;  // Invalid padding value
    }

    // Verify all padding bytes
    for (uint8_t i = 0; i < padLen; i++) {
        if (pData[dataLen - 1 - i] != padLen) {
            return 0;  // Invalid padding
        }
    }

    return dataLen - padLen;
}

size_t CAesCipher::getEncryptedSize(size_t plaintextLen) {
    // IV + padded ciphertext
    size_t paddedLen = plaintextLen + (AES_BLOCK_SIZE - (plaintextLen % AES_BLOCK_SIZE));
    return AES_IV_SIZE + paddedLen;
}

size_t CAesCipher::getMaxPlaintextSize(size_t encryptedLen) {
    if (encryptedLen <= AES_IV_SIZE) {
        return 0;
    }
    return encryptedLen - AES_IV_SIZE;
}

size_t CAesCipher::encrypt(const uint8_t* pInput, size_t inputLen,
                           uint8_t* pOutput, size_t outputMaxLen) {
    // Check output buffer size
    size_t requiredSize = getEncryptedSize(inputLen);
    if (outputMaxLen < requiredSize) {
        return 0;
    }

    // Generate random IV and place at start of output
    generateIV(pOutput);

    // Copy plaintext after IV
    memcpy(pOutput + AES_IV_SIZE, pInput, inputLen);

    // Add PKCS7 padding
    size_t paddedLen = addPadding(pOutput + AES_IV_SIZE, inputLen);

    // Initialize AES context
    struct AES_ctx ctx;
    AES_init_ctx_iv(&ctx, m_key, pOutput);  // Use IV from output buffer

    // Encrypt in place (after IV)
    AES_CBC_encrypt_buffer(&ctx, pOutput + AES_IV_SIZE, paddedLen);

    return AES_IV_SIZE + paddedLen;
}

size_t CAesCipher::decrypt(const uint8_t* pInput, size_t inputLen,
                           uint8_t* pOutput, size_t outputMaxLen) {
    // Minimum size: IV + 1 block
    if (inputLen < AES_IV_SIZE + AES_BLOCK_SIZE) {
        return 0;
    }

    size_t ciphertextLen = inputLen - AES_IV_SIZE;

    // Must be multiple of block size
    if (ciphertextLen % AES_BLOCK_SIZE != 0) {
        return 0;
    }

    // Check output buffer
    if (outputMaxLen < ciphertextLen) {
        return 0;
    }

    // Copy ciphertext to output buffer
    memcpy(pOutput, pInput + AES_IV_SIZE, ciphertextLen);

    // Initialize AES context with IV from input
    struct AES_ctx ctx;
    AES_init_ctx_iv(&ctx, m_key, pInput);

    // Decrypt in place
    AES_CBC_decrypt_buffer(&ctx, pOutput, ciphertextLen);

    // Remove and validate padding
    return removePadding(pOutput, ciphertextLen);
}
