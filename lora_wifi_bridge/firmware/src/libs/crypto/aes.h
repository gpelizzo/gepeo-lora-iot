/**
 * @file aes.h
 * @brief Tiny AES implementation for embedded systems
 *
 * Based on tiny-AES-c (public domain)
 * https://github.com/kokke/tiny-AES-c
 */

#ifndef AES_H
#define AES_H

#include <stdint.h>
#include <stddef.h>

// Configuration: AES-128 with CBC mode
#define AES128          1
#define AES_BLOCKLEN    16
#define AES_KEYLEN      16
#define AES_keyExpSize  176

#ifdef __cplusplus
extern "C" {
#endif

struct AES_ctx {
    uint8_t RoundKey[AES_keyExpSize];
    uint8_t Iv[AES_BLOCKLEN];
};

/**
 * @brief Initialize AES context with key
 */
void AES_init_ctx(struct AES_ctx* ctx, const uint8_t* key);

/**
 * @brief Initialize AES context with key and IV
 */
void AES_init_ctx_iv(struct AES_ctx* ctx, const uint8_t* key, const uint8_t* iv);

/**
 * @brief Set IV (call after AES_init_ctx)
 */
void AES_ctx_set_iv(struct AES_ctx* ctx, const uint8_t* iv);

/**
 * @brief CBC encrypt buffer (in-place)
 * @param ctx AES context
 * @param buf Buffer to encrypt (must be multiple of 16 bytes)
 * @param length Buffer length
 */
void AES_CBC_encrypt_buffer(struct AES_ctx* ctx, uint8_t* buf, size_t length);

/**
 * @brief CBC decrypt buffer (in-place)
 * @param ctx AES context
 * @param buf Buffer to decrypt (must be multiple of 16 bytes)
 * @param length Buffer length
 */
void AES_CBC_decrypt_buffer(struct AES_ctx* ctx, uint8_t* buf, size_t length);

/**
 * @brief ECB encrypt single block (in-place)
 * @param ctx AES context
 * @param buf 16-byte block to encrypt
 */
void AES_ECB_encrypt(struct AES_ctx* ctx, uint8_t* buf);

/**
 * @brief CTR encrypt/decrypt buffer (same operation)
 * @param ctx AES context (IV = 12-byte nonce + 4-byte counter starting at 0)
 * @param buf Buffer to encrypt/decrypt (in-place)
 * @param length Buffer length
 *
 * Note: IV format is [nonce 12 bytes][counter 4 bytes BE]
 * Counter is auto-incremented per block.
 */
void AES_CTR_xcrypt_buffer(struct AES_ctx* ctx, uint8_t* buf, size_t length);

#ifdef __cplusplus
}
#endif

#endif // AES_H
