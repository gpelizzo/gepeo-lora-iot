/**
 * @file CCryptoSoftware.h
 * @brief Software crypto provider using tiny-AES-c
 *
 * Implements ICryptoProvider for AES-128-CTR and AES-CMAC.
 * Uses RP2350 TRNG for random number generation.
 */

#ifndef CCRYPTOSOFTWARE_H
#define CCRYPTOSOFTWARE_H

#include "ICryptoProvider.h"
#include "aes.h"

class CCryptoSoftware : public ICryptoProvider {
public:
    CCryptoSoftware();
    ~CCryptoSoftware() override = default;

    // ICryptoProvider interface
    bool init(const uint8_t* pPsk, uint8_t len) override;
    bool isInitialized() const override;
    bool aesCtr(const uint8_t* pNonce, const uint8_t* pInput,
                uint8_t* pOutput, uint8_t len) override;
    bool aesCmac(const uint8_t* pData, uint8_t dataLen,
                 uint8_t* pMac, uint8_t macLen) override;
    bool randomBytes(uint8_t* pBuffer, uint8_t len) override;
    uint32_t getDeviceId() override;

private:
    uint8_t m_key[AES_KEYLEN];
    bool m_initialized;

    /**
     * @brief XOR two 16-byte blocks: dst ^= src
     */
    void xorBlock(uint8_t* pDst, const uint8_t* pSrc);

    /**
     * @brief Left shift 16-byte block by 1 bit
     */
    void leftShiftBlock(uint8_t* pBlock);

    /**
     * @brief Generate AES-CMAC subkeys K1 and K2
     */
    void generateSubkeys(uint8_t* pK1, uint8_t* pK2);
};

#endif // CCRYPTOSOFTWARE_H
