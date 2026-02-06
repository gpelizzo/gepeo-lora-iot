#ifndef VTASK_HTU21D_H
#define VTASK_HTU21D_H

#include "FreeRTOS.h"
#include "task.h"

// Forward declarations
class CI2C;
class CHTU21D;
class CAppSettings;

// Task configuration
#define VTASK_HTU21D_STACK_SIZE     512
#define VTASK_HTU21D_PRIORITY       1
#define VTASK_HTU21D_NAME           "HTU21D"

/**
 * @brief Initialize HTU21D task resources
 * @param pI2c Pointer to I2C instance (I2C0)
 * @param pSettings Pointer to application settings (for interval)
 * @return true if HTU21D detected and initialized
 */
bool vTaskHTU21D_Init(CI2C* pI2c, CAppSettings* pSettings);

/**
 * @brief HTU21D task function
 * @param pvParameters Task parameters (unused)
 */
void vTaskHTU21D(void* pvParameters);

/**
 * @brief Get HTU21D instance
 * @return Pointer to CHTU21D (nullptr if not initialized)
 */
CHTU21D* vTaskHTU21D_GetInstance();

#endif // VTASK_HTU21D_H
