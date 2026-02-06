/**
 * @file    debug.h
 * @brief   Debug output interface (C compatible)
 *          Simple wrapper for C code that needs debug output
 */

#ifndef __DEBUG_H
#define __DEBUG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Print a string to debug output
 * @param str Null-terminated string
 */
void Debug_Print(const char* str);

/**
 * @brief Printf-style debug output
 * @param fmt Format string
 * @param ... Variable arguments
 */
void Debug_Printf(const char* fmt, ...);

/**
 * @brief Print hex dump to debug output
 * @param prefix Prefix string
 * @param data Data buffer
 * @param len Data length
 */
void Debug_PrintHex(const char* prefix, const uint8_t* data, uint16_t len);

/* Legacy macros for compatibility with existing code */
#define UART_Print      Debug_Print
#define UART_Printf     Debug_Printf
#define UART_PrintHex   Debug_PrintHex

#ifdef __cplusplus
}
#endif

#endif /* __DEBUG_H */
