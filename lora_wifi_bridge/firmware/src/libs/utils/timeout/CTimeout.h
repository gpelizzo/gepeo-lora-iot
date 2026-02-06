/**
 * @file CTimeout.h
 * @brief Professional timeout management using Pico SDK hardware timer
 *
 * Provides clean timeout mechanism without FreeRTOS dependency.
 * Uses RP2350 hardware timer for accurate timing.
 * Works BEFORE and AFTER FreeRTOS scheduler starts.
 */

#ifndef CTIMEOUT_H
#define CTIMEOUT_H

#include <stdint.h>

/**
 * @class CTimeout
 * @brief Manages timeouts using Pico SDK hardware timer
 *
 * This class provides timeout management without depending on FreeRTOS.
 * It uses the RP2350 hardware timer via Pico SDK time_us_64().
 *
 * Safe to use BEFORE FreeRTOS scheduler starts (during init).
 *
 * Usage example:
 * @code
 * CTimeout timeout(100);  // 100ms timeout
 * while (!hardware_ready() && !timeout.isExpired()) {
 *     // Wait for hardware to be ready
 * }
 * if (timeout.isExpired()) {
 *     // Handle timeout error
 * }
 * @endcode
 */
class CTimeout {
public:
    /**
     * @brief Construct a new timeout
     * @param timeout_ms Timeout duration in milliseconds
     */
    CTimeout(uint32_t timeout_ms);

    /**
     * @brief Check if timeout has expired
     * @return true if timeout expired, false otherwise
     */
    bool isExpired() const;

    /**
     * @brief Reset the timeout to start counting from now
     */
    void reset();

    /**
     * @brief Get elapsed time since timeout started
     * @return Elapsed time in milliseconds
     */
    uint32_t elapsed() const;

    /**
     * @brief Get remaining time before timeout
     * @return Remaining time in milliseconds (0 if expired)
     */
    uint32_t remaining() const;

    /**
     * @brief Static delay function using hardware timer
     * @param delay_ms Delay duration in milliseconds
     * @note Uses hardware timer for precise delays. Safe to call before FreeRTOS scheduler starts.
     */
    static void delay_ms(uint32_t delay_ms);

    /**
     * @brief Static delay function using hardware timer (microseconds)
     * @param delay_us Delay duration in microseconds
     */
    static void delay_us(uint32_t delay_us);

    /**
     * @brief Get system milliseconds from hardware timer
     * @return System time in milliseconds since boot
     */
    static uint32_t getMillis();

    /**
     * @brief Get system microseconds from hardware timer
     * @return System time in microseconds since boot (64-bit)
     */
    static uint64_t getMicros();

private:
    uint64_t m_start_us;        ///< Start time in microseconds
    uint32_t m_timeout_ms;      ///< Timeout duration in milliseconds
};

#endif // CTIMEOUT_H
