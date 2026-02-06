/**
 * @file atca_config.h
 * @brief CryptoAuthLib configuration for RP2350 + CI2C HAL
 *
 * This file configures CryptoAuthLib for use with ATECC608 via CI2C.
 */

#ifndef ATCA_CONFIG_H
#define ATCA_CONFIG_H

//==============================================================================
// Device Support
//==============================================================================

// Enable ATECC608 support
#define ATCA_ATECC608_SUPPORT       1

// Disable other devices we don't use
#define ATCA_ATSHA204A_SUPPORT      0
#define ATCA_ATSHA206A_SUPPORT      0
#define ATCA_ATECC108A_SUPPORT      0
#define ATCA_ATECC508A_SUPPORT      0
#define ATCA_ECC204_SUPPORT         0
#define ATCA_TA010_SUPPORT          0
#define ATCA_SHA104_SUPPORT         0
#define ATCA_SHA105_SUPPORT         0
#define ATCA_SHA106_SUPPORT         0

//==============================================================================
// Interface Support
//==============================================================================

// Enable I2C HAL
#define ATCA_HAL_I2C                1

// Disable other HALs
#define ATCA_HAL_SPI                0
#define ATCA_HAL_KIT_HID            0
#define ATCA_HAL_KIT_CDC            0
#define ATCA_HAL_KIT_UART           0
#define ATCA_HAL_SWI_UART           0
#define ATCA_HAL_SWI_GPIO           0
#define ATCA_HAL_SWI_BB             0

//==============================================================================
// Feature Configuration
//==============================================================================

// Use polling instead of kernel mode (no OS dependency)
#define ATCA_POLLING_INIT_TIME_MSEC     2
#define ATCA_POLLING_FREQUENCY_TIME_MSEC 2
#define ATCA_POLLING_MAX_TIME_MSEC      2500

// Post wake delay
#define ATCA_POST_DELAY_MSEC            25

// No platform malloc - use static allocation
#define ATCA_NO_HEAP                0  // We have malloc

// Enable printf for debugging (optional)
#define ATCA_PRINTF                 0

// Max packet size
#define ATCA_MAX_PKT_SIZE               1072

//==============================================================================
// Crypto Features
//==============================================================================

// AES support
#define ATCAB_AES_EN                1
#define ATCAB_AES_GCM_EN            1

// SHA support
#define ATCAB_SHA_EN                1
#define ATCAB_SHA_HMAC_EN           1

// ECC support
#define ATCAB_ECC_EN                1
#define ATCAB_ECDSA_EN              1
#define ATCAB_ECDH_EN               1

// Random number generation
#define ATCAB_RANDOM_EN             1

// Key operations
#define ATCAB_READ_EN               1
#define ATCAB_WRITE_EN              1
#define ATCAB_GENKEY_EN             1
#define ATCAB_SIGN_EN               1
#define ATCAB_VERIFY_EN             1
#define ATCAB_NONCE_EN              1
#define ATCAB_INFO_EN               1
#define ATCAB_LOCK_EN               1

// Certificate support
#define ATCACERT_EN                 0  // Disable for now to reduce footprint

//==============================================================================
// Buffer Sizes
//==============================================================================

// Maximum packet size
#define ATCA_MAX_PACKET_SIZE        1072

#endif // ATCA_CONFIG_H
