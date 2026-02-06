/**
 * @file    vTaskRfCmd.hpp
 * @brief   RF Command handler task - processes commands from cmdQueue
 *
 * Receives commands via RF (from Master/Gateway) and sends responses
 * asynchronously via txQueue.
 */

#ifndef VTASK_RF_CMD_HPP
#define VTASK_RF_CMD_HPP

#include "FreeRTOS.h"
#include "task.h"

/**
 * @brief Create and start the RF command handler task (static allocation)
 * @return Task handle or nullptr on failure
 */
TaskHandle_t vTaskRfCmd_Create();

/**
 * @brief Get RF command task handle
 * @return Task handle
 */
TaskHandle_t vTaskRfCmd_GetHandle();

#endif /* VTASK_RF_CMD_HPP */
