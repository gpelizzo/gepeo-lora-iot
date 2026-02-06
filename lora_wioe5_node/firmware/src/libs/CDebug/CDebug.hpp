/**
 * @file    CDebug.hpp
 * @brief   Debug output singleton class with conditional compilation macros
 *          Provides debug output abstraction with CUart injection
 */

#ifndef __CDEBUG_HPP
#define __CDEBUG_HPP

#include "define.h"
#include "CUart.hpp"

class CDebug {
public:
    /**
     * @brief Get singleton instance
     */
    static CDebug& getInstance();

    /**
     * @brief Initialize with UART instance
     * @param uart Pointer to initialized CUart instance
     */
    void init(CUart* uart);

    /**
     * @brief Check if debug output is ready
     */
    bool isReady() const { return m_uart != nullptr && m_uart->isInitialized(); }

    /**
     * @brief Print string
     */
    void print(const char* str);

    /**
     * @brief Printf-style output
     */
    void printf(const char* fmt, ...);

    /**
     * @brief Print hex dump
     */
    void printHex(const char* prefix, const uint8_t* data, uint16_t len);

    /* Delete copy/move */
    CDebug(const CDebug&) = delete;
    CDebug& operator=(const CDebug&) = delete;
    CDebug(CDebug&&) = delete;
    CDebug& operator=(CDebug&&) = delete;

private:
    CDebug() = default;
    ~CDebug() = default;

    CUart* m_uart = nullptr;
};

/*===========================================================================*/
/*                         Debug Macros                                      */
/*===========================================================================*/

#if DEBUG_ENABLED
    #define DBG_INIT(uart)          CDebug::getInstance().init(uart)
    #define DBG_PRINT(str)          CDebug::getInstance().print(str)
    #define DBG_PRINTF(fmt, ...)    CDebug::getInstance().printf(fmt, ##__VA_ARGS__)
    #define DBG_HEX(prefix, data, len) CDebug::getInstance().printHex(prefix, data, len)
#else
    #define DBG_INIT(uart)          ((void)0)
    #define DBG_PRINT(str)          ((void)0)
    #define DBG_PRINTF(fmt, ...)    ((void)0)
    #define DBG_HEX(prefix, data, len) ((void)0)
#endif

#endif /* __CDEBUG_HPP */
