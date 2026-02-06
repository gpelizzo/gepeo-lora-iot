/**
 * @file ICryptoProvider.h
 * @brief Abstract interface for cryptographic operations
 *
 * Allows easy swap between software (tiny-AES-c) and hardware (ATECC608) crypto.
 * Used by rf_protocol for centralized encryption/decryption.
 */

#ifndef ICRYPTOPROVIDER_H
#define ICRYPTOPROVIDER_H

#include <stdint.h>
#include <stddef.h>

/**
 * @class ICryptoProvider
 * @brief Abstract interface for AES-128 operations
 *
 * Implementations:
 * - CCryptoSoftware: Uses tiny-AES-c library (software fallback)
 * - CCryptoAtecc608: Uses ATECC608 hardware secure element
 */
class ICryptoProvider {
public:
    virtual ~ICryptoProvider() = default;

    /**
     * @brief Initialize provider with Pre-Shared Key
     * @param pPsk 16-byte AES-128 key
     * @param len Key length (must be 16)
     * @return true on success
     */
    virtual bool init(const uint8_t* pPsk, uint8_t len) = 0;

    /**
     * @brief Check if provider is initialized
     * @return true if ready for operations
     */
    virtual bool isInitialized() const = 0;

    /**
     * @brief AES-128-CTR encryption (same as decryption)
     * @param pNonce 12-byte nonce (counter is 4 bytes, starts at 0)
     * @param pInput Input data
     * @param pOutput Output buffer (can be same as input)
     * @param len Data length
     * @return true on success
     */
    virtual bool aesCtr(const uint8_t* pNonce, const uint8_t* pInput,
                        uint8_t* pOutput, uint8_t len) = 0;

    /**
     * @brief Calculate AES-CMAC (RFC 4493)
     * @param pData Data to authenticate
     * @param dataLen Data length
     * @param pMac Output MAC buffer
     * @param macLen Desired MAC length (1-16, typically 4 for v2.1)
     * @return true on success
     */
    virtual bool aesCmac(const uint8_t* pData, uint8_t dataLen,
                         uint8_t* pMac, uint8_t macLen) = 0;

    /**
     * @brief Generate random bytes using hardware RNG
     * @param pBuffer Output buffer
     * @param len Number of bytes to generate
     * @return true on success
     */
    virtual bool randomBytes(uint8_t* pBuffer, uint8_t len) = 0;

    /**
     * @brief Get unique device ID (for nonce generation)
     * @return 32-bit unique device ID
     */
    virtual uint32_t getDeviceId() = 0;
};

#endif // ICRYPTOPROVIDER_H
