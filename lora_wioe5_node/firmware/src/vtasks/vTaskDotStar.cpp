/**
 * @file    vTaskDotStar.cpp
 * @brief   FreeRTOS task for DotStar RGB LED control
 */

#include "vTaskDotStar.hpp"
#include "define.h"
#include "CDebug.hpp"
#if IP5306_ENABLED
#include "CIP5306.hpp"
#endif

#if DOTSTAR_ENABLED

/*===========================================================================*/
/*                          USB Detection Helper                             */
/*===========================================================================*/

#if USB_DETECT_ENABLED
static inline bool isUsbConnected()
{
#if USB_DETECT_ACTIVE_HIGH
    return (HAL_GPIO_ReadPin(USB_DETECT_PORT, USB_DETECT_PIN) == GPIO_PIN_SET);
#else
    return (HAL_GPIO_ReadPin(USB_DETECT_PORT, USB_DETECT_PIN) == GPIO_PIN_RESET);
#endif
}
#endif /* USB_DETECT_ENABLED */

/*===========================================================================*/
/*                          Static Allocation                                */
/*===========================================================================*/

#define DOTSTAR_TASK_STACK_SIZE     256     /* Stack size in words (increased for DBG_PRINTF) */
#define DOTSTAR_TASK_PRIORITY       1       /* Low priority */
#define DOTSTAR_UPDATE_INTERVAL_MS  20      /* Update every 20ms */

/* Static task memory */
static StaticTask_t s_taskTCB;
static StackType_t s_taskStack[DOTSTAR_TASK_STACK_SIZE];

/* Task handle */
static TaskHandle_t s_taskHandle = nullptr;

/* DotStar instance */
static CDotStar* s_pDotStar = nullptr;

/* Current mode */
static volatile DotStarMode s_mode = DotStarMode::OFF;

/* Flash state */
static volatile bool s_flashActive = false;
static volatile uint32_t s_flashEndTick = 0;
static CDotStar::Color s_flashColor = CDotStar::Color::OFF;

/* Custom color */
static uint8_t s_customR = 0;
static uint8_t s_customG = 0;
static uint8_t s_customB = 0;
static uint8_t s_customBright = 15;

/*===========================================================================*/
/*                          Task Implementation                              */
/*===========================================================================*/

static void vTaskDotStar_Function(void* pvParameters)
{
    (void)pvParameters;

    /* Create DotStar instance (static) */
    static CDotStar dotstar(DOTSTAR_CLK_PORT, DOTSTAR_CLK_PIN,
                            DOTSTAR_DATA_PORT, DOTSTAR_DATA_PIN);
    s_pDotStar = &dotstar;

    /* Initialize */
    if (!dotstar.init()) {
        /* Init failed - task enters infinite sleep */
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(10000));
        }
    }

    /* Animation state */
    uint8_t heartbeatCounter = 0;
    uint8_t blinkState = 0;
#if IP5306_ENABLED
    uint8_t batteryUpdateCounter = 0;
#endif

    /* Task loop */
    for (;;) {
#if IP5306_ENABLED
        /* Update battery monitor every ~50ms (every 2-3 iterations) */
        batteryUpdateCounter++;
        if (batteryUpdateCounter >= 3) {
            batteryUpdateCounter = 0;
            CIP5306::getInstance().update();
        }
#endif

#if USB_DETECT_ENABLED
        /* PB4 LED: ON when USB connected, OFF on battery */
        HAL_GPIO_WritePin(LED_PORT, LED_PIN, isUsbConnected() ? GPIO_PIN_SET : GPIO_PIN_RESET);
#endif

        /* Check for flash override */
        if (s_flashActive) {
            if (HAL_GetTick() >= s_flashEndTick) {
                s_flashActive = false;
            } else {
                dotstar.setPreset(s_flashColor, 20);
                dotstar.show();
                vTaskDelay(pdMS_TO_TICKS(DOTSTAR_UPDATE_INTERVAL_MS));
                continue;
            }
        }

        switch (s_mode) {
            case DotStarMode::OFF:
                dotstar.off();
                break;

            case DotStarMode::HEARTBEAT:
                {
                    /* Heartbeat color based on battery/power state:
                     * - CHARGING:     Orange (battery charging)
                     * - CHARGED:      Blue (full, on USB)
                     * - DISCHARGING:  Green (running on battery)
                     * - LOW_BATTERY:  Red (battery low warning)
                     */
                    CDotStar::Color heartbeatColor = CDotStar::Color::GREEN;
#if IP5306_ENABLED
                    switch (CIP5306::getInstance().getState()) {
                        case BatteryState::CHARGING:
                            heartbeatColor = CDotStar::Color::ORANGE;
                            break;
                        case BatteryState::CHARGED:
                            heartbeatColor = CDotStar::Color::BLUE;
                            break;
                        case BatteryState::LOW_BATTERY:
                            heartbeatColor = CDotStar::Color::RED;
                            break;
                        case BatteryState::DISCHARGING:
                        default:
                            heartbeatColor = CDotStar::Color::GREEN;
                            break;
                    }
#elif USB_DETECT_ENABLED
                    heartbeatColor = isUsbConnected() ?
                        CDotStar::Color::BLUE : CDotStar::Color::GREEN;
#endif
                    /* Short flash every 3 sec */
                    heartbeatCounter++;
                    if (heartbeatCounter < 3) {
                        dotstar.setPreset(heartbeatColor, 20);
                    } else {
                        dotstar.off();
                    }
                    if (heartbeatCounter >= 150) {  /* 150 * 20ms = 3 sec */
                        heartbeatCounter = 0;
                    }
                }
                break;

            case DotStarMode::CONFIG:
                /* Blue fast blink */
                blinkState++;
                if (blinkState < 5) {
                    dotstar.setPreset(CDotStar::Color::BLUE, 20);
                } else if (blinkState < 10) {
                    dotstar.off();
                } else {
                    blinkState = 0;
                }
                break;

            case DotStarMode::TX:
                /* Orange pulse */
                dotstar.setPreset(CDotStar::Color::ORANGE, 25);
                break;

            case DotStarMode::RX:
                /* Cyan pulse */
                dotstar.setPreset(CDotStar::Color::CYAN, 20);
                break;

            case DotStarMode::ERROR:
                /* Red blink */
                blinkState++;
                if (blinkState < 10) {
                    dotstar.setPreset(CDotStar::Color::RED, 25);
                } else if (blinkState < 20) {
                    dotstar.off();
                } else {
                    blinkState = 0;
                }
                break;

            case DotStarMode::CUSTOM:
                dotstar.setRGB(s_customR, s_customG, s_customB, s_customBright);
                break;
        }

        dotstar.show();
        vTaskDelay(pdMS_TO_TICKS(DOTSTAR_UPDATE_INTERVAL_MS));
    }
}

/*===========================================================================*/
/*                          Public Functions                                 */
/*===========================================================================*/

TaskHandle_t vTaskDotStar_Create(bool settingsMode)
{
    if (s_taskHandle != nullptr) {
        /* Task already created */
        return s_taskHandle;
    }

    /* Set initial mode */
    s_mode = settingsMode ? DotStarMode::CONFIG : DotStarMode::HEARTBEAT;

    /* Create task with static allocation */
    s_taskHandle = xTaskCreateStatic(
        vTaskDotStar_Function,
        "DOTSTAR",
        DOTSTAR_TASK_STACK_SIZE,
        nullptr,
        DOTSTAR_TASK_PRIORITY,
        s_taskStack,
        &s_taskTCB
    );

    return s_taskHandle;
}

CDotStar* vTaskDotStar_GetInstance()
{
    return s_pDotStar;
}

void vTaskDotStar_SetMode(DotStarMode mode)
{
    s_mode = mode;
}

void vTaskDotStar_SetCustomColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    s_customR = r;
    s_customG = g;
    s_customB = b;
    s_customBright = brightness;
    s_mode = DotStarMode::CUSTOM;
}

void vTaskDotStar_Flash(CDotStar::Color color, uint16_t durationMs)
{
    s_flashColor = color;
    s_flashEndTick = HAL_GetTick() + durationMs;
    s_flashActive = true;
}

#else /* DOTSTAR_ENABLED == 0 */

/* Stub implementations when DotStar is disabled */
TaskHandle_t vTaskDotStar_Create(bool settingsMode)
{
    (void)settingsMode;
    return nullptr;
}

CDotStar* vTaskDotStar_GetInstance()
{
    return nullptr;
}

void vTaskDotStar_SetMode(DotStarMode mode)
{
    (void)mode;
}

void vTaskDotStar_SetCustomColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    (void)r; (void)g; (void)b; (void)brightness;
}

void vTaskDotStar_Flash(CDotStar::Color color, uint16_t durationMs)
{
    (void)color; (void)durationMs;
}

#endif /* DOTSTAR_ENABLED */
