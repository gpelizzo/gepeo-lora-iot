#ifndef VTASK_LED_H
#define VTASK_LED_H

#include "FreeRTOS.h"
#include "task.h"

// Forward declaration
class CLedDiagnostic;

// Task configuration
#define VTASK_LED_STACK_SIZE    256
#define VTASK_LED_PRIORITY      1
#define VTASK_LED_NAME          "LED"

/**
 * @brief LED task function
 * @param pvParameters Settings mode flag (true = settings mode pattern)
 */
void vTaskLED(void* pvParameters);

/**
 * @brief Get LED diagnostic instance
 * @return Pointer to CLedDiagnostic (nullptr if not initialized)
 * @note Use to change pattern from other tasks
 */
CLedDiagnostic* vTaskLED_GetInstance();

#endif // VTASK_LED_H
