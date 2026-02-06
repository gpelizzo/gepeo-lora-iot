/**
 * @file debug_config.h
 * @brief Debug macros - include this file to use DEBUG_PRINTF etc.
 *
 * Configuration is in config.h:
 *   DEBUG_ENABLED   - Master switch (0 = zero overhead)
 *   DEBUG_USE_UART  - Output to UART
 *   DEBUG_USE_CDC   - Output to USB CDC
 */

#ifndef DEBUG_CONFIG_H
#define DEBUG_CONFIG_H

#include "config.h"

//==============================================================================
// Debug Macros
//==============================================================================

#if DEBUG_ENABLED

#include "CDebug.h"

/**
 * @brief Print formatted string (no newline)
 */
#define DEBUG_PRINT(...)        CDebug::print(__VA_ARGS__)

/**
 * @brief Print formatted string with newline
 */
#define DEBUG_PRINTLN(...)      CDebug::println(__VA_ARGS__)

/**
 * @brief Printf-style formatted output
 */
#define DEBUG_PRINTF(...)       CDebug::printf(__VA_ARGS__)

/**
 * @brief Print hex dump of buffer
 */
#define DEBUG_HEX(buf, len)     CDebug::hexDump(buf, len)

/**
 * @brief Initialize debug output
 */
#define DEBUG_INIT()            CDebug::init()

#else

// All macros compile to nothing when debug is disabled
#define DEBUG_PRINT(...)        ((void)0)
#define DEBUG_PRINTLN(...)      ((void)0)
#define DEBUG_PRINTF(...)       ((void)0)
#define DEBUG_HEX(buf, len)     ((void)0)
#define DEBUG_INIT()            ((void)0)

#endif // DEBUG_ENABLED

#endif // DEBUG_CONFIG_H
