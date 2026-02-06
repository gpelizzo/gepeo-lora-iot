/**
 * @file    CBuzzer.hpp
 * @brief   PWM Buzzer driver for FUET-9018 piezo buzzer
 * @note    Uses TIM2_CH1 on PA15
 */

#ifndef CBUZZER_HPP
#define CBUZZER_HPP

#include <cstdint>
#include "stm32wlxx_hal.h"

/**
 * @brief Standard beep patterns
 */
enum class BeepPattern : uint8_t {
    SINGLE_SHORT,       /* Single short beep (100ms) */
    SINGLE_LONG,        /* Single long beep (500ms) */
    DOUBLE_SHORT,       /* Two short beeps */
    TRIPLE_SHORT,       /* Three short beeps */
    ERROR,              /* Low tone error beep */
    SUCCESS,            /* Rising tone success */
    ALERT,              /* Alternating high/low */
    INTRUSION_DETECTED, /* Door sensor: "I saw you + transmitted" */
    BOOT_OK,            /* System ready beep */
};

/**
 * @class CBuzzer
 * @brief PWM-based piezo buzzer driver
 */
class CBuzzer {
public:
    /**
     * @brief Get singleton instance
     */
    static CBuzzer& getInstance();

    /**
     * @brief Initialize buzzer hardware
     * @return true if successful
     */
    bool init();

    /**
     * @brief Check if initialized
     */
    bool isInitialized() const { return m_initialized; }

    /**
     * @brief Start tone at specified frequency
     * @param freqHz Frequency in Hz (100-10000)
     * @param dutyCyclePercent Duty cycle 0-100 (50 = loudest)
     */
    void toneOn(uint16_t freqHz, uint8_t dutyCyclePercent = 50);

    /**
     * @brief Start tone at resonant frequency (4kHz)
     */
    void toneOn() { toneOn(m_resonantFreq, 50); }

    /**
     * @brief Stop buzzer
     */
    void toneOff();

    /**
     * @brief Play a beep (blocking)
     * @param freqHz Frequency in Hz
     * @param durationMs Duration in milliseconds
     */
    void beep(uint16_t freqHz, uint16_t durationMs);

    /**
     * @brief Play beep at resonant frequency (blocking)
     * @param durationMs Duration in milliseconds
     */
    void beep(uint16_t durationMs) { beep(m_resonantFreq, durationMs); }

    /**
     * @brief Play predefined beep pattern (blocking, uses vTaskDelay)
     * @param pattern Beep pattern to play
     */
    void playPattern(BeepPattern pattern);

    /**
     * @brief Play predefined beep pattern (blocking, uses HAL_Delay)
     * @param pattern Beep pattern to play
     * @note Use this before FreeRTOS scheduler starts
     */
    void playPatternBlocking(BeepPattern pattern);

    /**
     * @brief Set volume (duty cycle)
     * @param volumePercent 0-100
     */
    void setVolume(uint8_t volumePercent);

    /**
     * @brief Get current volume
     */
    uint8_t getVolume() const { return m_volume; }

private:
    CBuzzer();
    ~CBuzzer() = default;
    CBuzzer(const CBuzzer&) = delete;
    CBuzzer& operator=(const CBuzzer&) = delete;

    void initGpio();
    void initTimer();
    void setFrequency(uint16_t freqHz);
    void updateDutyCycle();

    TIM_HandleTypeDef m_htim;
    bool m_initialized;
    bool m_isPlaying;
    uint16_t m_resonantFreq;
    uint8_t m_volume;           /* Current volume (duty cycle) 0-100 */
    uint32_t m_timerClock;      /* Timer input clock frequency */
};

#endif /* CBUZZER_HPP */
