/**
 * @file CDebug.h
 * @brief Debug output class for CDC and UART
 *
 * Provides formatted debug output to USB CDC and/or UART.
 * Output controlled by DEBUG_USE_CDC and DEBUG_USE_UART in debug_config.h
 */

#ifndef CDEBUG_H
#define CDEBUG_H

#include <stdint.h>
#include <stddef.h>
#include "FreeRTOS.h"
#include "semphr.h"

/**
 * @class CDebug
 * @brief Static debug output class
 *
 * All methods are static - no instantiation required.
 * Output is controlled by DEBUG_USE_CDC and DEBUG_USE_UART defines.
 */
class CDebug {
public:
    /**
     * @brief Initialize debug output
     *
     * Initializes UART and/or CDC based on config.
     * Called automatically on first use.
     */
    static void init();

    /**
     * @brief Print string (no newline)
     * @param pStr String to print
     */
    static void print(const char* pStr);

    /**
     * @brief Print string with newline
     * @param pStr String to print (empty string for just newline)
     */
    static void println(const char* pStr = "");

    /**
     * @brief Printf-style formatted output
     * @param pFmt Format string
     * @param ... Arguments
     */
    static void printf(const char* pFmt, ...);

    /**
     * @brief Print hex dump of buffer
     * @param pData Buffer to dump
     * @param len Number of bytes
     */
    static void hexDump(const uint8_t* pData, size_t len);

    /**
     * @brief Print integer value
     * @param value Value to print
     */
    static void print(int value);

    /**
     * @brief Print unsigned integer value
     * @param value Value to print
     */
    static void print(uint32_t value);

    /**
     * @brief Flush output buffers (CDC only)
     */
    static void flush();

private:
    static bool m_initialized;
    static SemaphoreHandle_t m_mutex;  ///< Thread-safety mutex
};

#endif // CDEBUG_H
