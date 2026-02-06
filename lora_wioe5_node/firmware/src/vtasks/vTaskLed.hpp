/**
 * @file    vTaskLed.hpp
 * @brief   LED diagnostic task - FreeRTOS with pattern support
 */

#ifndef VTASK_LED_HPP
#define VTASK_LED_HPP

#include "FreeRTOS.h"
#include "task.h"

/* Forward declaration */
class CLedDiagnostic;
struct LedPattern;

/**
 * @brief Create and start the LED task
 * @param settingsMode true if in config/settings mode
 * @return Task handle or nullptr on failure
 */
TaskHandle_t vTaskLed_Create(bool settingsMode);

/**
 * @brief Get LED task handle
 */
TaskHandle_t vTaskLed_GetHandle();

/**
 * @brief Get LED diagnostic instance (for pattern control)
 * @return Pointer to CLedDiagnostic or nullptr if not initialized
 */
CLedDiagnostic* vTaskLed_GetInstance();

/**
 * @brief Helper to set pattern from other tasks
 * @param pPattern Pattern to set
 * @param priority Priority level
 * @return true if pattern was set
 */
bool vTaskLed_SetPattern(const LedPattern* pPattern, uint8_t priority);

#endif /* VTASK_LED_HPP */
