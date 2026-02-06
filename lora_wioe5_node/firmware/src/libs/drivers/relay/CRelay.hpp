/**
 * @file    CRelay.hpp
 * @brief   Bistable relay driver via L9110S H-bridge
 *
 * Controls a latching relay using L9110S driver.
 * SET:   IA=HIGH, IB=LOW  (pulse)
 * RESET: IA=LOW,  IB=HIGH (pulse)
 * OFF:   IA=LOW,  IB=LOW  (no current, relay holds state)
 */

#ifndef CRELAY_HPP
#define CRELAY_HPP

#include "stm32wlxx_hal.h"
#include <cstdint>

class CRelay {
public:
    /**
     * @brief Get singleton instance
     */
    static CRelay& getInstance();

    /**
     * @brief Initialize GPIO pins for L9110S control
     * @return true if successful
     */
    bool init();

    /**
     * @brief Set relay (close contacts)
     * @param pulseMs Pulse duration in ms (default 50ms)
     */
    void set(uint16_t pulseMs = 50);

    /**
     * @brief Reset relay (open contacts)
     * @param pulseMs Pulse duration in ms (default 50ms)
     */
    void reset(uint16_t pulseMs = 50);

    /**
     * @brief Set relay from ISR (busy-wait, no HAL_Delay)
     */
    void setFromISR();

    /**
     * @brief Reset relay from ISR (busy-wait, no HAL_Delay)
     */
    void resetFromISR();

    /**
     * @brief Get last known relay state
     * @return true if SET, false if RESET
     * @note State is tracked in software, not read from hardware
     */
    bool isSet() const { return m_isSet; }

private:
    CRelay() = default;
    ~CRelay() = default;
    CRelay(const CRelay&) = delete;
    CRelay& operator=(const CRelay&) = delete;

    void stopPulse();

    bool m_initialized = false;
    bool m_isSet = false;
};

#endif /* CRELAY_HPP */
