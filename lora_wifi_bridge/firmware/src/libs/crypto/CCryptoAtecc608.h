/**
 * @file CCryptoAtecc608.h
 * @brief Hardware crypto provider using ATECC608 secure element
 *
 * Implements ICryptoProvider using ATECC608 for secure key storage
 * and hardware AES operations. PSK never leaves the secure element.
 */

#ifndef CCRYPTOATECC608_H
#define CCRYPTOATECC608_H

#include "ICryptoProvider.h"
#include "FreeRTOS.h"
#include "semphr.h"

// Forward declaration
class CATECC608;

// AES block size
#define AES_BLOCK_SIZE  16

// Slot for PSK storage
#define ATECC_PSK_SLOT  10

class CCryptoAtecc608 : public ICryptoProvider {
public:
    /**
     * @brief Constructor
     * @param pAtecc Pointer to initialized CATECC608 instance
     * @param mutexI2c I2C mutex for thread-safe access
     */
    CCryptoAtecc608(CATECC608* pAtecc, SemaphoreHandle_t mutexI2c);
    ~CCryptoAtecc608() override = default;

    // ICryptoProvider interface
    bool init(const uint8_t* pPsk, uint8_t len) override;
    bool isInitialized() const override;
    bool aesCtr(const uint8_t* pNonce, const uint8_t* pInput,
                uint8_t* pOutput, uint8_t len) override;
    bool aesCmac(const uint8_t* pData, uint8_t dataLen,
                 uint8_t* pMac, uint8_t macLen) override;
    bool randomBytes(uint8_t* pBuffer, uint8_t len) override;
    uint32_t getDeviceId() override;

    /**
     * @brief Store new PSK in ATECC608 (called by settings)
     * @param pPsk 16-byte PSK
     * @param len Key length (must be 16)
     * @return true on success
     */
    bool storePsk(const uint8_t* pPsk, uint8_t len);

private:
    CATECC608* m_pAtecc;
    SemaphoreHandle_t m_mutexI2c;
    bool m_initialized;
    uint32_t m_deviceId;

    /**
     * @brief XOR two 16-byte blocks: dst ^= src
     */
    void xorBlock(uint8_t* pDst, const uint8_t* pSrc);

    /**
     * @brief Left shift 16-byte block by 1 bit
     */
    void leftShiftBlock(uint8_t* pBlock);

    /**
     * @brief AES-ECB encrypt single block using ATECC608
     */
    bool aesEcbEncrypt(const uint8_t* pInput, uint8_t* pOutput);

    /**
     * @brief Generate AES-CMAC subkeys K1 and K2
     */
    bool generateSubkeys(uint8_t* pK1, uint8_t* pK2);
};

#endif // CCRYPTOATECC608_H
