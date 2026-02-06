/**
 * @file    CBuzzer.cpp
 * @brief   PWM Buzzer driver implementation
 */

#include "CBuzzer.hpp"
#include "define.h"
#include "FreeRTOS.h"
#include "task.h"

#if BUZZER_ENABLED

/*===========================================================================*/
/*                          Singleton                                        */
/*===========================================================================*/

CBuzzer& CBuzzer::getInstance()
{
    static CBuzzer instance;
    return instance;
}

/*===========================================================================*/
/*                          Constructor                                      */
/*===========================================================================*/

CBuzzer::CBuzzer()
    : m_htim{}
    , m_initialized(false)
    , m_isPlaying(false)
    , m_resonantFreq(BUZZER_RESONANT_FREQ_HZ)
    , m_volume(50)
    , m_timerClock(SYS_CLOCK_FREQ_HZ)
{
}

/*===========================================================================*/
/*                          Public Methods                                   */
/*===========================================================================*/

bool CBuzzer::init()
{
    if (m_initialized) {
        return true;
    }

    initGpio();
    initTimer();

    /* Ensure buzzer is off initially */
    toneOff();

    m_initialized = true;
    return true;
}

void CBuzzer::toneOn(uint16_t freqHz, uint8_t dutyCyclePercent)
{
    if (!m_initialized) {
        return;
    }

    /* Clamp frequency to reasonable range */
    if (freqHz < 100) freqHz = 100;
    if (freqHz > 10000) freqHz = 10000;

    /* Clamp duty cycle */
    if (dutyCyclePercent > 100) dutyCyclePercent = 100;
    m_volume = dutyCyclePercent;

    setFrequency(freqHz);
    updateDutyCycle();

    /* Start PWM */
    HAL_TIM_PWM_Start(&m_htim, BUZZER_TIM_CHANNEL);
    m_isPlaying = true;
}

void CBuzzer::toneOff()
{
    if (!m_initialized) {
        return;
    }

    HAL_TIM_PWM_Stop(&m_htim, BUZZER_TIM_CHANNEL);
    m_isPlaying = false;
}

void CBuzzer::beep(uint16_t freqHz, uint16_t durationMs)
{
    toneOn(freqHz, m_volume);
    vTaskDelay(pdMS_TO_TICKS(durationMs));
    toneOff();
}

/* Private helper for blocking beep (HAL_Delay) */
static void beepBlocking(CBuzzer* buzzer, uint16_t freqHz, uint16_t durationMs)
{
    buzzer->toneOn(freqHz, buzzer->getVolume());
    HAL_Delay(durationMs);
    buzzer->toneOff();
}

void CBuzzer::playPattern(BeepPattern pattern)
{
    switch (pattern) {
        case BeepPattern::SINGLE_SHORT:
            beep(m_resonantFreq, 100);
            break;

        case BeepPattern::SINGLE_LONG:
            beep(m_resonantFreq, 500);
            break;

        case BeepPattern::DOUBLE_SHORT:
            beep(m_resonantFreq, 100);
            vTaskDelay(pdMS_TO_TICKS(100));
            beep(m_resonantFreq, 100);
            break;

        case BeepPattern::TRIPLE_SHORT:
            for (int i = 0; i < 3; i++) {
                beep(m_resonantFreq, 80);
                vTaskDelay(pdMS_TO_TICKS(80));
            }
            break;

        case BeepPattern::ERROR:
            /* Low tone, long beep */
            beep(800, 300);
            vTaskDelay(pdMS_TO_TICKS(100));
            beep(600, 500);
            break;

        case BeepPattern::SUCCESS:
            /* Rising tones */
            beep(2000, 100);
            vTaskDelay(pdMS_TO_TICKS(50));
            beep(3000, 100);
            vTaskDelay(pdMS_TO_TICKS(50));
            beep(4000, 150);
            break;

        case BeepPattern::ALERT:
            /* Alternating high/low */
            for (int i = 0; i < 3; i++) {
                beep(4000, 150);
                vTaskDelay(pdMS_TO_TICKS(50));
                beep(2000, 150);
                vTaskDelay(pdMS_TO_TICKS(50));
            }
            break;

        case BeepPattern::INTRUSION_DETECTED:
            /*
             * Door sensor detection pattern:
             * - Two quick high beeps = "I detected you"
             * - Descending tone = "I transmitted/reported"
             */
            beep(4000, 80);
            vTaskDelay(pdMS_TO_TICKS(60));
            beep(4000, 80);
            vTaskDelay(pdMS_TO_TICKS(100));
            beep(3000, 100);
            vTaskDelay(pdMS_TO_TICKS(30));
            beep(2000, 150);
            vTaskDelay(pdMS_TO_TICKS(30));
            beep(1200, 200);
            break;

        case BeepPattern::BOOT_OK:
            /* Simple boot confirmation */
            beep(3000, 50);
            vTaskDelay(pdMS_TO_TICKS(50));
            beep(4000, 100);
            break;
    }
}

void CBuzzer::playPatternBlocking(BeepPattern pattern)
{
    switch (pattern) {
        case BeepPattern::SINGLE_SHORT:
            beepBlocking(this, m_resonantFreq, 100);
            break;

        case BeepPattern::SINGLE_LONG:
            beepBlocking(this, m_resonantFreq, 500);
            break;

        case BeepPattern::DOUBLE_SHORT:
            beepBlocking(this, m_resonantFreq, 100);
            HAL_Delay(100);
            beepBlocking(this, m_resonantFreq, 100);
            break;

        case BeepPattern::TRIPLE_SHORT:
            for (int i = 0; i < 3; i++) {
                beepBlocking(this, m_resonantFreq, 80);
                HAL_Delay(80);
            }
            break;

        case BeepPattern::ERROR:
            beepBlocking(this, 800, 300);
            HAL_Delay(100);
            beepBlocking(this, 600, 500);
            break;

        case BeepPattern::SUCCESS:
            beepBlocking(this, 2000, 100);
            HAL_Delay(50);
            beepBlocking(this, 3000, 100);
            HAL_Delay(50);
            beepBlocking(this, 4000, 150);
            break;

        case BeepPattern::ALERT:
            for (int i = 0; i < 3; i++) {
                beepBlocking(this, 4000, 150);
                HAL_Delay(50);
                beepBlocking(this, 2000, 150);
                HAL_Delay(50);
            }
            break;

        case BeepPattern::INTRUSION_DETECTED:
            /*
             * Door sensor detection pattern:
             * - Two quick high beeps = "I detected you"
             * - Descending tone = "I transmitted/reported"
             */
            beepBlocking(this, 4000, 80);
            HAL_Delay(60);
            beepBlocking(this, 4000, 80);
            HAL_Delay(100);
            beepBlocking(this, 3000, 100);
            HAL_Delay(30);
            beepBlocking(this, 2000, 150);
            HAL_Delay(30);
            beepBlocking(this, 1200, 200);
            break;

        case BeepPattern::BOOT_OK:
            beepBlocking(this, 3000, 50);
            HAL_Delay(50);
            beepBlocking(this, 4000, 100);
            break;
    }
}

void CBuzzer::setVolume(uint8_t volumePercent)
{
    if (volumePercent > 100) volumePercent = 100;
    m_volume = volumePercent;

    if (m_isPlaying) {
        updateDutyCycle();
    }
}

/*===========================================================================*/
/*                          Private Methods                                  */
/*===========================================================================*/

void CBuzzer::initGpio()
{
    BUZZER_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {};
    gpio.Pin = BUZZER_PIN;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = BUZZER_GPIO_AF;

    HAL_GPIO_Init(BUZZER_PORT, &gpio);
}

void CBuzzer::initTimer()
{
    BUZZER_TIM_CLK_ENABLE();

    /*
     * Timer configuration for PWM:
     * - System clock: 48 MHz
     * - Target frequency: 4000 Hz (resonant)
     * - Prescaler: 47 -> Timer clock = 48MHz / 48 = 1 MHz
     * - Period: 1MHz / 4000Hz = 250
     */
    m_htim.Instance = BUZZER_TIM;
    m_htim.Init.Prescaler = 47;                 /* 48MHz / 48 = 1MHz */
    m_htim.Init.CounterMode = TIM_COUNTERMODE_UP;
    m_htim.Init.Period = 249;                   /* 1MHz / 250 = 4kHz */
    m_htim.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    m_htim.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;

    HAL_TIM_PWM_Init(&m_htim);

    /* Configure PWM channel */
    TIM_OC_InitTypeDef oc = {};
    oc.OCMode = TIM_OCMODE_PWM1;
    oc.Pulse = 0;                               /* Start with 0% duty */
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;

    HAL_TIM_PWM_ConfigChannel(&m_htim, &oc, BUZZER_TIM_CHANNEL);
}

void CBuzzer::setFrequency(uint16_t freqHz)
{
    /*
     * With prescaler = 47, timer clock = 1 MHz
     * Period = (TimerClock / Frequency) - 1
     */
    uint32_t timerClock = 1000000;  /* 1 MHz after prescaler */
    uint32_t period = (timerClock / freqHz) - 1;

    if (period > 0xFFFF) period = 0xFFFF;
    if (period < 1) period = 1;

    __HAL_TIM_SET_AUTORELOAD(&m_htim, period);
    updateDutyCycle();
}

void CBuzzer::updateDutyCycle()
{
    uint32_t period = __HAL_TIM_GET_AUTORELOAD(&m_htim);
    uint32_t pulse = (period * m_volume) / 100;

    __HAL_TIM_SET_COMPARE(&m_htim, BUZZER_TIM_CHANNEL, pulse);
}

#endif /* BUZZER_ENABLED */
