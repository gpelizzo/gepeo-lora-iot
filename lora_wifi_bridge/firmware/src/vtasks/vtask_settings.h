#ifndef VTASK_SETTINGS_H
#define VTASK_SETTINGS_H

#include "FreeRTOS.h"
#include "task.h"

// Forward declaration
class CAppSettings;

// Task configuration
#define VTASK_SETTINGS_STACK_SIZE   1024
#define VTASK_SETTINGS_PRIORITY     2
#define VTASK_SETTINGS_NAME         "Settings"

/**
 * @brief Settings task function - handles CDC text protocol for settings
 *
 * Protocol (commands terminated by \r\n):
 *   GET              - Returns JSON with current settings (no passwords)
 *   SET <json>       - Updates settings from JSON, saves to EEPROM
 *   REBOOT           - Reboots the device
 *
 * Responses:
 *   OK\r\n           - Command succeeded
 *   ERROR:<code>\r\n - Command failed (NO_SETTINGS, PARSE_FAILED, etc.)
 *   <json>\r\n       - GET response with settings JSON
 *
 * @param pvParameters Pointer to CAppSettings instance
 */
void vTaskSettings(void* pvParameters);

#endif // VTASK_SETTINGS_H
