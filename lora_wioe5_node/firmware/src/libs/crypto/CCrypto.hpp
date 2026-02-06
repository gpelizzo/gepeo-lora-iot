/**
 * @file    CCrypto.hpp
 * @brief   Software AES crypto class using tiny-AES-c
 *          Provides AES-128-CTR encryption and AES-CMAC authentication
 */

#ifndef CCRYPTO_HPP
#define CCRYPTO_HPP

#include <cstdint>

/* AES constants */
#define AES_BLOCK_SIZE      16
#define AES_KEY_SIZE        16
#define RF_NONCE_SIZE       12
#define RF_MAC_SIZE         8       /* v2.2: 64-bit MAC for improved security */

/**
 * @brief Software AES crypto singleton class
 */
class CCrypto {
public:
    /**
     * @brief Get singleton instance
     */
    static CCrypto& getInstance();

    /**
     * @brief Initialize crypto with PSK
     * @param pPsk Pointer to 16-byte PSK
     * @return true on success
     */
    bool init(const uint8_t* pPsk);

    /**
     * @brief Check if initialized
     */
    bool isInitialized() const { return m_initialized; }

    /**
     * @brief AES-128-CTR encrypt/decrypt (same operation)
     * @param pNonce 12-byte nonce
     * @param pInput Input data
     * @param pOutput Output data (can be same as input)
     * @param len Data length
     * @return true on success
     */
    bool aesCtr(const uint8_t* pNonce, const uint8_t* pInput,
                uint8_t* pOutput, uint8_t len);

    /**
     * @brief AES-CMAC authentication (RFC 4493)
     * @param pData Input data
     * @param dataLen Data length
     * @param pMac Output MAC (truncated to macLen)
     * @param macLen Output MAC length (v2.2: 8 bytes)
     * @return true on success
     */
    bool aesCmac(const uint8_t* pData, uint8_t dataLen,
                 uint8_t* pMac, uint8_t macLen);

    /* Delete copy constructor and assignment */
    CCrypto(const CCrypto&) = delete;
    CCrypto& operator=(const CCrypto&) = delete;

private:
    CCrypto() = default;

    /* Internal helpers for CMAC */
    void generateSubkeys(uint8_t* pK1, uint8_t* pK2);
    void leftShiftBlock(const uint8_t* pIn, uint8_t* pOut);
    void xorBlock(uint8_t* pDst, const uint8_t* pSrc);
    bool aesEcbEncrypt(const uint8_t* pIn, uint8_t* pOut);

    /* State */
    bool m_initialized = false;
    uint8_t m_keyBytes[16];     /* Key in raw bytes */
};

#endif /* CCRYPTO_HPP */
