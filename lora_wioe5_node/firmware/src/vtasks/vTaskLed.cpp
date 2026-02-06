/**
 * @file    vTaskLed.cpp
 * @brief   LED diagnostic task implementation
 */

#include "vTaskLed.hpp"
#include "CLedDiagnostic.hpp"
#include "define.h"

/*===========================================================================*/
/*                          Static Allocation                                */
/*===========================================================================*/

#define LED_TASK_STACK_SIZE     128     /* Stack size in words */
#define LED_TASK_PRIORITY       1       /* Low priority */
#define LED_UPDATE_INTERVAL_MS  10      /* Update every 10ms */

/* Static task memory */
static StaticTask_t s_ledTaskTCB;
static StackType_t s_ledTaskStack[LED_TASK_STACK_SIZE];

/* Task handle */
static TaskHandle_t s_ledTaskHandle = nullptr;

/* LED diagnostic instance */
static CLedDiagnostic* s_pLedDiag = nullptr;

/* Settings mode flag */
static bool s_settingsMode = false;

/*===========================================================================*/
/*                          Task Implementation                              */
/*===========================================================================*/

static void vTaskLed_Function(void* pvParameters)
{
    (void)pvParameters;

    /* Create LED diagnostic instance (static) */
    static CLedDiagnostic ledDiag(LED_PORT, LED_PIN);
    s_pLedDiag = &ledDiag;

    /* Set initial pattern based on mode */
    if (s_settingsMode) {
        /* Config mode: fast blink */
        ledDiag.setPattern(&PATTERN_SETTINGS, LED_PRIORITY_HIGH);
    } else {
        /* Normal mode: heartbeat */
        ledDiag.setPattern(&PATTERN_HEARTBEAT, LED_PRIORITY_LOW);
    }

    /* Task loop - poll LED state machine */
    for (;;) {
        ledDiag.update();
        vTaskDelay(pdMS_TO_TICKS(LED_UPDATE_INTERVAL_MS));
    }
}

/*===========================================================================*/
/*                          Public Functions                                 */
/*===========================================================================*/

TaskHandle_t vTaskLed_Create(bool settingsMode)
{
    if (s_ledTaskHandle != nullptr) {
        /* Task already created */
        return s_ledTaskHandle;
    }

    s_settingsMode = settingsMode;

    /* Ensure LED GPIO is configured */
    GPIO_InitTypeDef gpioInit{};
    LED_GPIO_CLK_ENABLE();

    gpioInit.Pin = LED_PIN;
    gpioInit.Mode = GPIO_MODE_OUTPUT_PP;
    gpioInit.Pull = GPIO_NOPULL;
    gpioInit.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &gpioInit);
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET);  /* Start OFF */

    /* Create task with static allocation */
    s_ledTaskHandle = xTaskCreateStatic(
        vTaskLed_Function,
        "LED",
        LED_TASK_STACK_SIZE,
        nullptr,
        LED_TASK_PRIORITY,
        s_ledTaskStack,
        &s_ledTaskTCB
    );

    return s_ledTaskHandle;
}

TaskHandle_t vTaskLed_GetHandle()
{
    return s_ledTaskHandle;
}

CLedDiagnostic* vTaskLed_GetInstance()
{
    return s_pLedDiag;
}

bool vTaskLed_SetPattern(const LedPattern* pPattern, uint8_t priority)
{
    if (s_pLedDiag == nullptr) {
        return false;
    }
    return s_pLedDiag->setPattern(pPattern, priority);
}
