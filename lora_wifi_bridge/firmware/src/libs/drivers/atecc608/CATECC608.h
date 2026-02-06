/**
 * @file CATECC608.h
 * @brief ATECC608 Secure Element driver wrapper
 *
 * High-level C++ wrapper around CryptoAuthLib for ATECC608.
 * Provides easy-to-use interface for cryptographic operations.
 *
 * Features:
 * - Serial number reading
 * - Random number generation (TRNG)
 * - ECDSA sign/verify
 * - ECDH key agreement
 * - AES-128 encrypt/decrypt
 * - Secure key storage
 *
 * No FreeRTOS dependency - synchronization handled at application level.
 */

#ifndef CATECC608_H
#define CATECC608_H

#include <stdint.h>
#include <stddef.h>

// Forward declarations
class CI2C;

// ATECC608 constants
#define ATECC608_SERIAL_SIZE        9
#define ATECC608_RANDOM_SIZE        32
#define ATECC608_KEY_SIZE           32
#define ATECC608_SIGNATURE_SIZE     64
#define ATECC608_PUBKEY_SIZE        64
#define ATECC608_AES_BLOCK_SIZE     16
#define ATECC608_AES_KEY_SIZE       16

// Default I2C address (7-bit)
#define ATECC608_I2C_ADDR           0x60

// Key slots (0-15 available)
#define ATECC608_SLOT_PRIVATE_KEY   0
#define ATECC608_SLOT_AES_KEY       9

/**
 * @brief ATECC608 operation result codes
 */
enum ATECC608_Status {
    ATECC_OK = 0,
    ATECC_ERR_INIT,
    ATECC_ERR_COMM,
    ATECC_ERR_WAKE,
    ATECC_ERR_PARAM,
    ATECC_ERR_VERIFY,
    ATECC_ERR_LOCKED,
    ATECC_ERR_UNKNOWN
};

/**
 * @class CATECC608
 * @brief ATECC608 Secure Element driver
 */
class CATECC608 {
public:
    /**
     * @brief Constructor
     * @param pI2c Pointer to CI2C instance (already initialized)
     * @param sdaPin GPIO pin for SDA (for wake sequence)
     * @param sclPin GPIO pin for SCL (for wake sequence)
     * @param addr 7-bit I2C address (default 0x60)
     */
    CATECC608(CI2C* pI2c, uint8_t sdaPin, uint8_t sclPin, uint8_t addr = ATECC608_I2C_ADDR);

    /**
     * @brief Destructor
     */
    ~CATECC608();

    /**
     * @brief Initialize the ATECC608
     * @return true if successful
     */
    bool init();

    /**
     * @brief Check if device is present and responding
     * @return true if device responds
     */
    bool isPresent();

    /**
     * @brief Check if initialization was successful
     * @return true if initialized
     */
    bool isInitialized() const { return m_initialized; }

    //==========================================================================
    // Device Information
    //==========================================================================

    /**
     * @brief Read device serial number (9 bytes)
     * @param pSerial Buffer to store serial number (min 9 bytes)
     * @return ATECC_OK on success
     */
    ATECC608_Status getSerialNumber(uint8_t* pSerial);

    /**
     * @brief Read device revision
     * @param pRevision Buffer to store revision (4 bytes)
     * @return ATECC_OK on success
     */
    ATECC608_Status getRevision(uint8_t* pRevision);

    //==========================================================================
    // Random Number Generation
    //==========================================================================

    /**
     * @brief Generate random bytes using hardware TRNG
     * @param pRandom Buffer to store random data
     * @param size Number of bytes (will generate in 32-byte chunks)
     * @return ATECC_OK on success
     */
    ATECC608_Status generateRandom(uint8_t* pRandom, size_t size);

    //==========================================================================
    // ECC Operations (ECDSA P-256)
    //==========================================================================

    /**
     * @brief Generate new ECC key pair in specified slot
     * @param slot Key slot (0-15)
     * @param pPubKey Buffer for public key (64 bytes: X || Y)
     * @return ATECC_OK on success
     * @note Private key stays in secure element, never exposed
     */
    ATECC608_Status generateKeyPair(uint8_t slot, uint8_t* pPubKey);

    /**
     * @brief Get public key from slot
     * @param slot Key slot (0-15)
     * @param pPubKey Buffer for public key (64 bytes)
     * @return ATECC_OK on success
     */
    ATECC608_Status getPublicKey(uint8_t slot, uint8_t* pPubKey);

    /**
     * @brief Sign a 32-byte digest using private key in slot
     * @param slot Key slot containing private key
     * @param pDigest 32-byte hash to sign
     * @param pSignature Buffer for signature (64 bytes: R || S)
     * @return ATECC_OK on success
     */
    ATECC608_Status sign(uint8_t slot, const uint8_t* pDigest, uint8_t* pSignature);

    /**
     * @brief Verify signature using public key
     * @param pDigest 32-byte hash that was signed
     * @param pSignature 64-byte signature to verify
     * @param pPubKey 64-byte public key (external)
     * @return ATECC_OK if signature valid, ATECC_ERR_VERIFY if invalid
     */
    ATECC608_Status verify(const uint8_t* pDigest, const uint8_t* pSignature,
                          const uint8_t* pPubKey);

    /**
     * @brief Verify signature using public key from slot
     * @param slot Key slot containing public key
     * @param pDigest 32-byte hash that was signed
     * @param pSignature 64-byte signature to verify
     * @return ATECC_OK if signature valid, ATECC_ERR_VERIFY if invalid
     */
    ATECC608_Status verifyWithSlot(uint8_t slot, const uint8_t* pDigest,
                                   const uint8_t* pSignature);

    //==========================================================================
    // ECDH Key Agreement
    //==========================================================================

    /**
     * @brief Perform ECDH to compute shared secret
     * @param slot Key slot containing private key
     * @param pOtherPubKey Other party's public key (64 bytes)
     * @param pSharedSecret Buffer for shared secret (32 bytes)
     * @return ATECC_OK on success
     */
    ATECC608_Status ecdh(uint8_t slot, const uint8_t* pOtherPubKey,
                         uint8_t* pSharedSecret);

    //==========================================================================
    // AES-128 Operations
    //==========================================================================

    /**
     * @brief Write AES key to slot
     * @param slot Key slot for AES key
     * @param pKey 16-byte AES key
     * @return ATECC_OK on success
     */
    ATECC608_Status writeAesKey(uint8_t slot, const uint8_t* pKey);

    /**
     * @brief AES-128 ECB encrypt (single block)
     * @param slot Key slot containing AES key
     * @param pPlaintext 16-byte plaintext
     * @param pCiphertext 16-byte ciphertext output
     * @return ATECC_OK on success
     */
    ATECC608_Status aesEncrypt(uint8_t slot, const uint8_t* pPlaintext,
                               uint8_t* pCiphertext);

    /**
     * @brief AES-128 ECB decrypt (single block)
     * @param slot Key slot containing AES key
     * @param pCiphertext 16-byte ciphertext
     * @param pPlaintext 16-byte plaintext output
     * @return ATECC_OK on success
     */
    ATECC608_Status aesDecrypt(uint8_t slot, const uint8_t* pCiphertext,
                               uint8_t* pPlaintext);

    //==========================================================================
    // SHA-256
    //==========================================================================

    /**
     * @brief Compute SHA-256 hash using hardware accelerator
     * @param pData Data to hash
     * @param dataLen Length of data
     * @param pHash Buffer for hash (32 bytes)
     * @return ATECC_OK on success
     */
    ATECC608_Status sha256(const uint8_t* pData, size_t dataLen, uint8_t* pHash);

    /**
     * @brief Compute HMAC-SHA256
     * @param slot Key slot containing HMAC key
     * @param pData Data to authenticate
     * @param dataLen Length of data
     * @param pHmac Buffer for HMAC (32 bytes)
     * @return ATECC_OK on success
     */
    ATECC608_Status hmacSha256(uint8_t slot, const uint8_t* pData, size_t dataLen,
                               uint8_t* pHmac);

    //==========================================================================
    // Secure Storage
    //==========================================================================

    /**
     * @brief Write data to slot (for data storage slots)
     * @param slot Slot number
     * @param pData Data to write
     * @param len Length (slot dependent, typically 32 or 72 bytes)
     * @return ATECC_OK on success
     */
    ATECC608_Status writeSlot(uint8_t slot, const uint8_t* pData, size_t len);

    /**
     * @brief Read data from slot
     * @param slot Slot number
     * @param pData Buffer for data
     * @param len Length to read
     * @return ATECC_OK on success
     */
    ATECC608_Status readSlot(uint8_t slot, uint8_t* pData, size_t len);

    //==========================================================================
    // Device State
    //==========================================================================

    /**
     * @brief Put device to sleep (low power)
     * @return ATECC_OK on success
     */
    ATECC608_Status sleep();

    /**
     * @brief Wake device from sleep
     * @return ATECC_OK on success
     */
    ATECC608_Status wake();

    /**
     * @brief Put device to idle state
     * @return ATECC_OK on success
     */
    ATECC608_Status idle();

    //==========================================================================
    // Diagnostic
    //==========================================================================

    /**
     * @brief Print device diagnostic info (lock status, slot config)
     * Shows Config Zone lock, Data Zone lock, and slot 10 configuration
     */
    void printDiagnostic();

    /**
     * @brief Check if config zone is locked
     * @return true if config zone is locked
     */
    bool isConfigLocked();

    /**
     * @brief Provision slots 9,10,11 for AES key storage
     * Configures slots 9,10,11 for AES keys with:
     *   - IsSecret=1 (key cannot be read)
     *   - Lockable=0 (slot CANNOT be individually locked - safety!)
     * Then locks the config zone. This is a ONE-TIME operation.
     * @return ATECC_OK on success, error code otherwise
     */
    ATECC608_Status provisionSlot10ForAes();

    /**
     * @brief Check if a slot is locked
     * @param slot Slot number (0-15)
     * @return true if slot is locked
     */
    bool isSlotLocked(uint8_t slot);

    /**
     * @brief Check if data zone is locked
     * @return true if data zone is locked
     */
    bool isDataLocked();

    /**
     * @brief Lock the entire data zone (PERMANENT - cannot be unlocked!)
     * Required for AES operations on ATECC608.
     * All slots must have valid data before calling this!
     * @return ATECC_OK on success, error code otherwise
     */
    ATECC608_Status lockDataZone();

private:
    CI2C* m_pI2c;
    uint8_t m_sdaPin;
    uint8_t m_sclPin;
    uint8_t m_addr;
    bool m_initialized;

    /**
     * @brief Convert CryptoAuthLib status to ATECC608_Status
     */
    ATECC608_Status convertStatus(int atcaStatus);
};

#endif // CATECC608_H
