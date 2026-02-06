/**
 * @file    vTaskLoRa.hpp
 * @brief   LoRa RX task - FreeRTOS static allocation
 */

#ifndef VTASK_LORA_HPP
#define VTASK_LORA_HPP

#include "FreeRTOS.h"
#include "task.h"

/**
 * @brief Create and start the LoRa RX task (static allocation)
 * @return Task handle or nullptr on failure
 */
TaskHandle_t vTaskLoRa_Create();

/**
 * @brief Get LoRa task handle
 * @return Task handle
 */
TaskHandle_t vTaskLoRa_GetHandle();

#endif /* VTASK_LORA_HPP */
