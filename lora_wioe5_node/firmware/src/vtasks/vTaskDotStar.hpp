/**
 * @file    vTaskDotStar.hpp
 * @brief   FreeRTOS task for DotStar RGB LED control
 */

#ifndef VTASK_DOTSTAR_HPP
#define VTASK_DOTSTAR_HPP

#include <cstdint>
#include "FreeRTOS.h"
#include "task.h"
#include "CDotStar.hpp"

/**
 * @brief DotStar LED status modes
 */
enum class DotStarMode : uint8_t {
    OFF,            /* LED off */
    HEARTBEAT,      /* Green breathing (normal operation) */
    CONFIG,         /* Blue fast blink (settings mode) */
    TX,             /* Orange flash (transmitting) */
    RX,             /* Cyan flash (receiving) */
    ERROR,          /* Red blink (error) */
    CUSTOM          /* Custom color set by user */
};

/**
 * @brief Create and start the DotStar LED task
 * @param settingsMode true for config mode (blue), false for normal (green)
 * @return Task handle or nullptr on failure
 */
TaskHandle_t vTaskDotStar_Create(bool settingsMode);

/**
 * @brief Get DotStar instance (for other modules)
 */
CDotStar* vTaskDotStar_GetInstance();

/**
 * @brief Set LED mode
 * @param mode LED display mode
 */
void vTaskDotStar_SetMode(DotStarMode mode);

/**
 * @brief Set custom color
 * @param r Red (0-255)
 * @param g Green (0-255)
 * @param b Blue (0-255)
 * @param brightness 0-31
 */
void vTaskDotStar_SetCustomColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness = 15);

/**
 * @brief Flash LED briefly (for TX/RX indication)
 * @param color Color to flash
 * @param durationMs Duration in milliseconds
 */
void vTaskDotStar_Flash(CDotStar::Color color, uint16_t durationMs = 100);

#endif /* VTASK_DOTSTAR_HPP */
