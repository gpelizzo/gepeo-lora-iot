/**
 * @file    CDebug.cpp
 * @brief   CDebug singleton implementation
 */

#include "CDebug.hpp"
#include "debug.h"
#include <cstdarg>
#include <cstdio>

/*===========================================================================*/
/*                         Singleton Implementation                          */
/*===========================================================================*/

CDebug& CDebug::getInstance()
{
    static CDebug instance;
    return instance;
}

void CDebug::init(CUart* uart)
{
    m_uart = uart;
}

/*===========================================================================*/
/*                            Output Methods                                 */
/*===========================================================================*/

void CDebug::print(const char* str)
{
    if (isReady()) {
        m_uart->print(str);
    }
}

void CDebug::printf(const char* fmt, ...)
{
    if (!isReady()) {
        return;
    }

    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    m_uart->print(buffer);
}

void CDebug::printHex(const char* prefix, const uint8_t* data, uint16_t len)
{
    if (isReady()) {
        m_uart->printHex(prefix, data, len);
    }
}

/*===========================================================================*/
/*                         C Interface (for radio.c)                         */
/*===========================================================================*/

extern "C" {

void Debug_Print(const char* str)
{
    CDebug::getInstance().print(str);
}

void Debug_Printf(const char* fmt, ...)
{
    if (!CDebug::getInstance().isReady()) {
        return;
    }

    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    CDebug::getInstance().print(buffer);
}

void Debug_PrintHex(const char* prefix, const uint8_t* data, uint16_t len)
{
    CDebug::getInstance().printHex(prefix, data, len);
}

} /* extern "C" */
