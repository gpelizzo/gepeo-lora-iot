/**
 * @file    CIP5306.hpp
 * @brief   IP5306 battery monitor driver (LED status reader)
 *
 * Reads battery/charging status from IP5306 LED outputs.
 * LED1 and LED2 directly connected to MCU GPIO (active LOW with pull-ups).
 */

#ifndef CIP5306_HPP
#define CIP5306_HPP

#include "stm32wlxx_hal.h"
#include <cstdint>

/**
 * @brief Battery/charging state
 */
enum class BatteryState : uint8_t {
    UNKNOWN,        /* Cannot determine state */
    CHARGING,       /* Battery is charging (LED1 blinking) */
    CHARGED,        /* Fully charged (LED1 steady ON) */
    DISCHARGING,    /* Running on battery (LED2 ON) */
    LOW_BATTERY     /* Battery low warning (LED2 blinking) */
};

/**
 * @class CIP5306
 * @brief IP5306 battery monitor via LED status pins
 */
class CIP5306 {
public:
    /**
     * @brief Get singleton instance
     */
    static CIP5306& getInstance();

    /**
     * @brief Initialize GPIO pins
     * @return true if successful
     */
    bool init();

    /**
     * @brief Update state (call periodically, ~50ms)
     *
     * Samples LED pins to detect blinking patterns.
     * Call this from a task loop or timer.
     */
    void update();

    /**
     * @brief Get current battery state
     * @return Current BatteryState
     */
    BatteryState getState() const { return m_state; }

    /**
     * @brief Check if charging (any charging state)
     */
    bool isCharging() const {
        return m_state == BatteryState::CHARGING ||
               m_state == BatteryState::CHARGED;
    }

    /**
     * @brief Check if battery is low
     */
    bool isLowBattery() const {
        return m_state == BatteryState::LOW_BATTERY;
    }

    /**
     * @brief Get instant battery level (no blink detection)
     *
     * Quick read for boot-time messages. Returns:
     * - 2 = OK (>25%, D2 ON)
     * - 1 = LOW (3-25%, D2 OFF, D1 ON)
     * - 0 = CRITICAL (<3%, both LEDs OFF)
     *
     * @return Battery level 0-2
     */
    uint8_t getInstantBatteryLevel() const;

    /**
     * @brief Get state as string (for debug)
     */
    const char* getStateString() const;

private:
    CIP5306() = default;
    ~CIP5306() = default;
    CIP5306(const CIP5306&) = delete;
    CIP5306& operator=(const CIP5306&) = delete;

    /* Read LED pins (active LOW) */
    bool readLed1() const;
    bool readLed2() const;

    /* State detection */
    void detectState();

    bool m_initialized = false;
    BatteryState m_state = BatteryState::UNKNOWN;

    /* Blink detection (sample history) */
    static constexpr uint8_t SAMPLE_COUNT = 10;  /* 10 samples * 50ms = 500ms window */
    uint8_t m_led1History = 0;  /* Bit history: 1=ON, 0=OFF */
    uint8_t m_led2History = 0;
    uint8_t m_sampleIndex = 0;

    /* Hysteresis for state changes */
    static constexpr uint8_t HYSTERESIS_COUNT = 5;  /* Require 5 consecutive same detections */
    BatteryState m_pendingState = BatteryState::UNKNOWN;
    uint8_t m_pendingCount = 0;
};

#endif /* CIP5306_HPP */
