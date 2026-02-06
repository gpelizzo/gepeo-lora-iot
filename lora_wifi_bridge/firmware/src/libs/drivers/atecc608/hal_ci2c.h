/**
 * @file hal_ci2c.h
 * @brief CryptoAuthLib HAL for CI2C abstraction layer
 *
 * This HAL allows CryptoAuthLib to use the CI2C driver.
 * No FreeRTOS dependency - uses CI2C which is OS-agnostic.
 */

#ifndef HAL_CI2C_H
#define HAL_CI2C_H

#ifdef __cplusplus
extern "C" {
#endif

#include "cryptoauthlib.h"

// Forward declaration (C++ class, declared as opaque pointer in C)
#ifndef __cplusplus
typedef struct CI2C CI2C;
#endif

/**
 * @brief Set the CI2C instance to be used by the HAL
 * @param pI2c Pointer to CI2C instance
 * @note Must be called before any ATECC operations
 */
void hal_ci2c_set_instance(void* pI2c);

/**
 * @brief Get the CI2C instance used by the HAL
 * @return Pointer to CI2C instance
 */
void* hal_ci2c_get_instance(void);

/**
 * @brief Set the I2C pins for wake sequence
 * @param sdaPin GPIO pin for SDA
 * @param sclPin GPIO pin for SCL
 */
void hal_ci2c_set_pins(uint8_t sdaPin, uint8_t sclPin);

#ifdef __cplusplus
}
#endif

#endif // HAL_CI2C_H
