/**
 * @file CTimeout.cpp
 * @brief Implementation of timeout management using Pico SDK hardware timer
 *
 * Uses RP2350 hardware timer via Pico SDK for precise timing without FreeRTOS dependency.
 * This implementation works BEFORE FreeRTOS scheduler starts.
 */

#include "CTimeout.h"
#include "pico/time.h"

//==============================================================================
// Constructor
//==============================================================================

CTimeout::CTimeout(uint32_t timeout_ms)
    : m_start_us(time_us_64())
    , m_timeout_ms(timeout_ms)
{
}

//==============================================================================
// Public Methods
//==============================================================================

bool CTimeout::isExpired() const {
    uint64_t current_us = time_us_64();
    uint64_t elapsed_us = current_us - m_start_us;
    uint64_t timeout_us = (uint64_t)m_timeout_ms * 1000;
    return (elapsed_us >= timeout_us);
}

void CTimeout::reset() {
    m_start_us = time_us_64();
}

uint32_t CTimeout::elapsed() const {
    uint64_t current_us = time_us_64();
    uint64_t elapsed_us = current_us - m_start_us;
    return (uint32_t)(elapsed_us / 1000);  // Convert to ms
}

uint32_t CTimeout::remaining() const {
    if (isExpired()) {
        return 0;
    }
    uint64_t elapsed_us = time_us_64() - m_start_us;
    uint64_t timeout_us = (uint64_t)m_timeout_ms * 1000;
    return (uint32_t)((timeout_us - elapsed_us) / 1000);
}

//==============================================================================
// Static Methods
//==============================================================================

void CTimeout::delay_ms(uint32_t delay_ms) {
    sleep_ms(delay_ms);
}

void CTimeout::delay_us(uint32_t delay_us) {
    sleep_us(delay_us);
}

uint32_t CTimeout::getMillis() {
    return (uint32_t)(time_us_64() / 1000);
}

uint64_t CTimeout::getMicros() {
    return time_us_64();
}
