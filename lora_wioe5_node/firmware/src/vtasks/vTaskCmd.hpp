/**
 * @file    vTaskCmd.hpp
 * @brief   Runtime command task - Lightweight UART command interface
 *
 * Runs in NORMAL mode only (not in config/settings mode).
 * Listens for simple commands on LPUART1.
 *
 * Commands (terminated by \r\n):
 *   REBOOT           - Reboots the device
 *   STATUS           - Returns basic status info
 */

#ifndef VTASK_CMD_HPP
#define VTASK_CMD_HPP

#include "FreeRTOS.h"
#include "task.h"

/* Forward declaration */
class CUart;

/**
 * @brief Create and start the Command task (static allocation)
 * @param pUart Pointer to initialized CUart for communication
 * @return Task handle or nullptr on failure
 */
TaskHandle_t vTaskCmd_Create(CUart* pUart);

/**
 * @brief Get Command task handle
 * @return Task handle
 */
TaskHandle_t vTaskCmd_GetHandle();

#endif /* VTASK_CMD_HPP */
