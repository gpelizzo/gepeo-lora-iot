#ifndef VTASK_CDC_H
#define VTASK_CDC_H

#include "FreeRTOS.h"
#include "task.h"

// Task configuration
#define VTASK_CDC_STACK_SIZE   512
#define VTASK_CDC_PRIORITY     2
#define VTASK_CDC_NAME         "CDC"

// Command buffer
#define CMD_BUFFER_SIZE 64

/**
 * @brief CDC task function - handles CDC commands in normal mode
 *
 * Protocol (commands terminated by \r\n):
 *   REBOOT           - Reboots the device
 *
 * Responses:
 *   OK\r\n           - Command succeeded
 *   ERROR:<code>\r\n - Command failed
 *
 * @param pvParameters Not used
 */
void vTaskCdc(void* pvParameters);

#endif // VTASK_CDC_H
