/**
 * @file    vTaskSettings.hpp
 * @brief   Settings configuration task - UART command interface
 *
 * Protocol (commands terminated by \r\n):
 *   GET              - Returns JSON with current settings
 *   SET <json>       - Updates settings from JSON, saves to flash
 *   DEFAULTS         - Reset to defaults and save
 *   REBOOT           - Reboots the device
 *
 * Responses:
 *   OK\r\n           - Command succeeded
 *   ERROR:<code>\r\n - Command failed
 *   <json>\r\n       - GET response with settings JSON
 */

#ifndef VTASK_SETTINGS_HPP
#define VTASK_SETTINGS_HPP

#include "FreeRTOS.h"
#include "task.h"

/* Forward declaration */
class CUart;

/**
 * @brief Create and start the Settings task (static allocation)
 * @param pUart Pointer to initialized CUart for communication
 * @return Task handle or nullptr on failure
 */
TaskHandle_t vTaskSettings_Create(CUart* pUart);

/**
 * @brief Get Settings task handle
 * @return Task handle
 */
TaskHandle_t vTaskSettings_GetHandle();

#endif /* VTASK_SETTINGS_HPP */
