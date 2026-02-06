/**
 * @file CAesCipher.h
 * @brief AES-128 CBC cipher wrapper for LoRa packet encryption
 */

#ifndef CAESCIPHER_H
#define CAESCIPHER_H

#include <stdint.h>
#include <stddef.h>

#define AES_KEY_SIZE        16
#define AES_IV_SIZE         16
#define AES_BLOCK_SIZE      16

/**
 * @class CAesCipher
 * @brief AES-128 CBC encryption/decryption with PKCS7 padding
 *
 * Usage:
 * @code
 * uint8_t key[16] = {...};  // PSK key
 * CAesCipher cipher(key);
 *
 * // Encrypt
 * uint8_t buffer[256];
 * size_t len = cipher.encrypt(plaintext, plaintext_len, buffer, sizeof(buffer));
 *
 * // Decrypt
 * size_t decrypted_len = cipher.decrypt(buffer, len, plaintext, sizeof(plaintext));
 * @endcode
 */
class CAesCipher {
public:
    /**
     * @brief Constructor with PSK key
     * @param pKey 16-byte AES key
     */
    CAesCipher(const uint8_t* pKey);

    /**
     * @brief Set new encryption key
     * @param pKey 16-byte AES key
     */
    void setKey(const uint8_t* pKey);

    /**
     * @brief Encrypt data with random IV (prepended to output)
     * @param pInput Input plaintext
     * @param inputLen Input length
     * @param pOutput Output buffer (must be inputLen + 16 + padding)
     * @param outputMaxLen Maximum output buffer size
     * @return Encrypted data length (IV + ciphertext), 0 on error
     *
     * Output format: [IV 16 bytes][Ciphertext with PKCS7 padding]
     */
    size_t encrypt(const uint8_t* pInput, size_t inputLen,
                   uint8_t* pOutput, size_t outputMaxLen);

    /**
     * @brief Decrypt data (IV expected at start of input)
     * @param pInput Input buffer (IV + ciphertext)
     * @param inputLen Input length
     * @param pOutput Output plaintext buffer
     * @param outputMaxLen Maximum output buffer size
     * @return Decrypted plaintext length, 0 on error
     */
    size_t decrypt(const uint8_t* pInput, size_t inputLen,
                   uint8_t* pOutput, size_t outputMaxLen);

    /**
     * @brief Calculate encrypted size for given plaintext length
     * @param plaintextLen Plaintext length
     * @return Required buffer size (IV + padded ciphertext)
     */
    static size_t getEncryptedSize(size_t plaintextLen);

    /**
     * @brief Get maximum plaintext size for given encrypted length
     * @param encryptedLen Encrypted data length
     * @return Maximum possible plaintext length
     */
    static size_t getMaxPlaintextSize(size_t encryptedLen);

private:
    uint8_t m_key[AES_KEY_SIZE];

    /**
     * @brief Generate random IV using hardware RNG
     * @param pIv Output IV buffer (16 bytes)
     */
    void generateIV(uint8_t* pIv);

    /**
     * @brief Add PKCS7 padding
     * @param pData Data buffer (must have space for padding)
     * @param dataLen Current data length
     * @return New length with padding
     */
    size_t addPadding(uint8_t* pData, size_t dataLen);

    /**
     * @brief Remove PKCS7 padding
     * @param pData Padded data
     * @param dataLen Data length with padding
     * @return Length without padding, 0 on invalid padding
     */
    size_t removePadding(uint8_t* pData, size_t dataLen);
};

#endif // CAESCIPHER_H
