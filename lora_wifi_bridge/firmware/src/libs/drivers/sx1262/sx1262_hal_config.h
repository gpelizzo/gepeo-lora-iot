/**
 * @file sx1262_hal_config.h
 * @brief SX1262 HAL Configuration - Timing and Timeout Constants
 *
 * Centralizes all magic numbers from sx1262_hal.cpp for maintainability.
 * All values are based on SX1262 datasheet Rev. 2.1.
 */

#ifndef SX1262_HAL_CONFIG_H
#define SX1262_HAL_CONFIG_H

#include <stdint.h>

//==============================================================================
// Hardware Reset Timing (Datasheet Section 8.1 - Reset)
//==============================================================================

/**
 * @brief Duration of RESET pulse LOW (minimum 10ms per datasheet)
 */
#define SX1262_HAL_RESET_PULSE_MS              20

/**
 * @brief Chip stabilization time after RESET HIGH
 */
#define SX1262_HAL_RESET_STABILIZATION_MS      50

/**
 * @brief BUSY pin timeout after hardware reset
 */
#define SX1262_HAL_RESET_BUSY_TIMEOUT_MS       1000

//==============================================================================
// SPI Operation Timeouts
//==============================================================================

/**
 * @brief Default BUSY pin wait timeout for SPI operations
 */
#define SX1262_HAL_SPI_BUSY_TIMEOUT_MS         100

/**
 * @brief Polling delay in busy-wait loop (microseconds)
 */
#define SX1262_HAL_BUSY_POLL_DELAY_US          10

/**
 * @brief Post-command stabilization delay (microseconds)
 */
#define SX1262_HAL_CMD_DELAY_US                10

/**
 * @brief Maximum wait time for BUSY to go HIGH after CS release (milliseconds)
 */
#define SX1262_HAL_BUSY_HIGH_TIMEOUT_MS        1

/**
 * @brief Polling delay while waiting for BUSY HIGH (microseconds)
 */
#define SX1262_HAL_BUSY_HIGH_POLL_US           1

//==============================================================================
// Pin Configuration Constants
//==============================================================================

/**
 * @brief Invalid pin marker (no pin connected)
 */
#define SX1262_HAL_PIN_INVALID                 0xFF

#endif // SX1262_HAL_CONFIG_H
