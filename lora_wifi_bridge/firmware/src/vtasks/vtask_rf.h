#ifndef VTASK_RF_H
#define VTASK_RF_H

#include "FreeRTOS.h"
#include "task.h"
#include "libs/drivers/spi/CSPI.h"

// Forward declaration
class CAppSettings;

// Task configuration
#define VTASK_RF_STACK_SIZE     1024
#define VTASK_RF_PRIORITY       2
#define VTASK_RF_NAME           "RF"

/**
 * @brief Initialize RF task resources (call before scheduler starts)
 * @param pSpi Pointer to initialized SPI instance
 * @param pSettings Pointer to application settings (for RF address, etc.)
 */
void vTaskRF_Init(CSPI* pSpi, CAppSettings* pSettings);

/**
 * @brief RF task function
 * @param pvParameters Task parameters (unused)
 */
void vTaskRF(void* pvParameters);

/**
 * @brief Get task handle
 * @return TaskHandle_t or NULL if not created
 */
TaskHandle_t vTaskRF_GetHandle(void);

#endif // VTASK_RF_H
