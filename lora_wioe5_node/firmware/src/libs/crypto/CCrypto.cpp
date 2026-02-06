/**
 * @file    CCrypto.cpp
 * @brief   Software AES crypto implementation using tiny-AES-c
 * @note    Uses same library as RP2350 for guaranteed compatibility
 */

#include "CCrypto.hpp"
#include "aes.h"
#include <cstring>

/* CMAC constants */
static const uint8_t CMAC_RB = 0x87;  /* Constant for CMAC subkey generation */

/*===========================================================================*/
/*                          Singleton Instance                               */
/*===========================================================================*/

CCrypto& CCrypto::getInstance()
{
    static CCrypto instance;
    return instance;
}

/*===========================================================================*/
/*                          Initialization                                   */
/*===========================================================================*/

bool CCrypto::init(const uint8_t* pPsk)
{
    if (pPsk == nullptr) {
        return false;
    }

    /* Store key as raw bytes */
    memcpy(m_keyBytes, pPsk, 16);

    m_initialized = true;
    return true;
}

/*===========================================================================*/
/*                          AES-CTR                                          */
/*===========================================================================*/

bool CCrypto::aesCtr(const uint8_t* pNonce, const uint8_t* pInput,
                     uint8_t* pOutput, uint8_t len)
{
    if (!m_initialized || pNonce == nullptr || pInput == nullptr || pOutput == nullptr) {
        return false;
    }

    if (len == 0) {
        return true;
    }

    /* Build IV: [nonce 12B][counter 4B starting at 0] */
    uint8_t iv[16];
    memcpy(iv, pNonce, 12);
    iv[12] = 0;
    iv[13] = 0;
    iv[14] = 0;
    iv[15] = 0;

    /* Initialize AES context */
    struct AES_ctx ctx;
    AES_init_ctx_iv(&ctx, m_keyBytes, iv);

    /* Copy input to output (CTR works in-place) */
    if (pOutput != pInput) {
        memcpy(pOutput, pInput, len);
    }

    /* Encrypt/decrypt (CTR mode is symmetric) */
    AES_CTR_xcrypt_buffer(&ctx, pOutput, len);

    return true;
}

/*===========================================================================*/
/*                          AES-CMAC (RFC 4493)                              */
/*===========================================================================*/

bool CCrypto::aesCmac(const uint8_t* pData, uint8_t dataLen,
                      uint8_t* pMac, uint8_t macLen)
{
    if (!m_initialized || pMac == nullptr) {
        return false;
    }

    if (macLen > AES_BLOCK_SIZE) {
        macLen = AES_BLOCK_SIZE;
    }

    /* Generate subkeys K1 and K2 */
    uint8_t K1[AES_BLOCK_SIZE];
    uint8_t K2[AES_BLOCK_SIZE];
    generateSubkeys(K1, K2);

    /* Determine number of blocks */
    uint8_t n = (dataLen + AES_BLOCK_SIZE - 1) / AES_BLOCK_SIZE;
    bool completeBlock = (dataLen > 0) && ((dataLen % AES_BLOCK_SIZE) == 0);

    if (n == 0) {
        n = 1;
        completeBlock = false;
    }

    /* Prepare last block M_last */
    uint8_t M_last[AES_BLOCK_SIZE];
    uint8_t lastBlockStart = (n - 1) * AES_BLOCK_SIZE;
    uint8_t lastBlockLen = dataLen - lastBlockStart;

    if (completeBlock) {
        /* Complete block: M_last = M_n XOR K1 */
        memcpy(M_last, pData + lastBlockStart, AES_BLOCK_SIZE);
        xorBlock(M_last, K1);
    } else {
        /* Incomplete block: pad and XOR with K2 */
        memset(M_last, 0, AES_BLOCK_SIZE);
        if (lastBlockLen > 0 && pData != nullptr) {
            memcpy(M_last, pData + lastBlockStart, lastBlockLen);
        }
        M_last[lastBlockLen] = 0x80;  /* Padding: 10000... */
        xorBlock(M_last, K2);
    }

    /* CBC-MAC: X = 0, then for each block: X = AES_K(X XOR M_i) */
    uint8_t X[AES_BLOCK_SIZE];
    memset(X, 0, AES_BLOCK_SIZE);

    /* Process blocks 1 to n-1 */
    for (uint8_t i = 0; i < n - 1; i++) {
        xorBlock(X, pData + i * AES_BLOCK_SIZE);
        aesEcbEncrypt(X, X);
    }

    /* Process last block */
    xorBlock(X, M_last);
    aesEcbEncrypt(X, X);

    /* Output truncated MAC */
    memcpy(pMac, X, macLen);
    return true;
}

/*===========================================================================*/
/*                          CMAC Helpers                                     */
/*===========================================================================*/

void CCrypto::generateSubkeys(uint8_t* pK1, uint8_t* pK2)
{
    /* L = AES_K(0^128) */
    uint8_t L[AES_BLOCK_SIZE];
    memset(L, 0, AES_BLOCK_SIZE);
    aesEcbEncrypt(L, L);

    /* K1 = L << 1, XOR with Rb if MSB(L) == 1 */
    leftShiftBlock(L, pK1);
    if (L[0] & 0x80) {
        pK1[AES_BLOCK_SIZE - 1] ^= CMAC_RB;
    }

    /* K2 = K1 << 1, XOR with Rb if MSB(K1) == 1 */
    uint8_t msb = pK1[0] & 0x80;
    leftShiftBlock(pK1, pK2);
    if (msb) {
        pK2[AES_BLOCK_SIZE - 1] ^= CMAC_RB;
    }

}

void CCrypto::leftShiftBlock(const uint8_t* pIn, uint8_t* pOut)
{
    uint8_t carry = 0;
    for (int i = AES_BLOCK_SIZE - 1; i >= 0; i--) {
        uint8_t newCarry = (pIn[i] & 0x80) ? 1 : 0;
        pOut[i] = (pIn[i] << 1) | carry;
        carry = newCarry;
    }
}

void CCrypto::xorBlock(uint8_t* pDst, const uint8_t* pSrc)
{
    for (int i = 0; i < AES_BLOCK_SIZE; i++) {
        pDst[i] ^= pSrc[i];
    }
}

bool CCrypto::aesEcbEncrypt(const uint8_t* pIn, uint8_t* pOut)
{
    /* Initialize AES context */
    struct AES_ctx ctx;
    AES_init_ctx(&ctx, m_keyBytes);

    /* Copy input to output buffer */
    uint8_t tmp[AES_BLOCK_SIZE];
    memcpy(tmp, pIn, AES_BLOCK_SIZE);

    /* Encrypt single block */
    AES_ECB_encrypt(&ctx, tmp);

    /* Copy result */
    memcpy(pOut, tmp, AES_BLOCK_SIZE);
    return true;
}
