/**
 * @file    vTaskHtu21d.hpp
 * @brief   FreeRTOS task for HTU21D sensor reading
 */

#ifndef VTASK_HTU21D_HPP
#define VTASK_HTU21D_HPP

#include <cstdint>
#include "FreeRTOS.h"
#include "task.h"

/* Forward declarations */
class CI2C;
class CHTU21D;

/**
 * @brief Initialize HTU21D task
 * @param pI2c Pointer to initialized I2C instance
 * @param intervalMinutes TX interval in minutes (1-1440)
 * @return true if sensor found and initialized
 */
bool vTaskHtu21d_Init(CI2C* pI2c, uint16_t intervalMinutes);

/**
 * @brief Create and start the HTU21D task
 * @return Task handle or nullptr on failure
 */
TaskHandle_t vTaskHtu21d_Create();

/**
 * @brief Get HTU21D instance (for other modules)
 */
CHTU21D* vTaskHtu21d_GetInstance();

#endif /* VTASK_HTU21D_HPP */
