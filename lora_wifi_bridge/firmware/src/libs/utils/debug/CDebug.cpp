/**
 * @file CDebug.cpp
 * @brief Debug output implementation
 *
 * Outputs to UART and/or CDC based on debug_config.h flags.
 */

#include "CDebug.h"
#include "debug_config.h"

#if DEBUG_ENABLED

#include <stdio.h>
#include <stdarg.h>

#if DEBUG_USE_UART
#include "hardware/uart.h"
#include "hardware/gpio.h"
#endif

#if DEBUG_USE_CDC
#include "tusb.h"
#endif

// Static member initialization
bool CDebug::m_initialized = false;
SemaphoreHandle_t CDebug::m_mutex = nullptr;

//==============================================================================
// Internal output function
//==============================================================================

static void outputString(const char* pStr, size_t len) {
    if (len == 0) return;

#if DEBUG_USE_UART
    uart_write_blocking(UART_PORT, (const uint8_t*)pStr, len);
#endif

#if DEBUG_USE_CDC
    if (tud_cdc_connected()) {
        tud_cdc_write(pStr, len);
        tud_cdc_write_flush();
    }
#endif
}

//==============================================================================
// Public Methods
//==============================================================================

void CDebug::init() {
    if (m_initialized) {
        return;
    }

#if DEBUG_USE_UART
    uart_init(UART_PORT, UART_BAUD_RATE);
    gpio_set_function(PIN_UART_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_UART_RX, GPIO_FUNC_UART);
#endif

    // Create mutex for thread-safe output
    if (m_mutex == nullptr) {
        m_mutex = xSemaphoreCreateMutex();
    }

    m_initialized = true;
}

void CDebug::print(const char* pStr) {
    if (!m_initialized) {
        init();
    }
    if (pStr == nullptr) return;

    size_t l_len = 0;
    while (pStr[l_len] != '\0') l_len++;
    outputString(pStr, l_len);
}

void CDebug::println(const char* pStr) {
    if (!m_initialized) {
        init();
    }

    if (pStr != nullptr && pStr[0] != '\0') {
        size_t l_len = 0;
        while (pStr[l_len] != '\0') l_len++;
        outputString(pStr, l_len);
    }
    outputString("\r\n", 2);
}

void CDebug::printf(const char* pFmt, ...) {
    if (!m_initialized) {
        init();
    }
    if (pFmt == nullptr) return;

    char l_buffer[256];
    va_list l_args;
    va_start(l_args, pFmt);
    int l_len = vsnprintf(l_buffer, sizeof(l_buffer), pFmt, l_args);
    va_end(l_args);

    if (l_len > 0) {
        if (l_len >= (int)sizeof(l_buffer)) {
            l_len = sizeof(l_buffer) - 1;
        }
        // Thread-safe output with mutex
        if (m_mutex != nullptr && xSemaphoreTake(m_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            outputString(l_buffer, l_len);
            xSemaphoreGive(m_mutex);
        } else {
            // Fallback if mutex unavailable (early boot or timeout)
            outputString(l_buffer, l_len);
        }
    }
}

void CDebug::hexDump(const uint8_t* pData, size_t len) {
    if (!m_initialized) {
        init();
    }

    if (pData == nullptr || len == 0) {
        return;
    }

    char l_hex[4];
    for (size_t l_i = 0; l_i < len; l_i++) {
        snprintf(l_hex, sizeof(l_hex), "%02X ", pData[l_i]);
        outputString(l_hex, 3);

        // New line every 16 bytes
        if ((l_i + 1) % 16 == 0) {
            outputString("\r\n", 2);
        }
    }

    // Final newline if not already printed
    if (len % 16 != 0) {
        outputString("\r\n", 2);
    }
}

void CDebug::print(int value) {
    char l_buffer[16];
    int l_len = snprintf(l_buffer, sizeof(l_buffer), "%d", value);
    if (l_len > 0) {
        outputString(l_buffer, l_len);
    }
}

void CDebug::print(uint32_t value) {
    char l_buffer[16];
    int l_len = snprintf(l_buffer, sizeof(l_buffer), "%lu", (unsigned long)value);
    if (l_len > 0) {
        outputString(l_buffer, l_len);
    }
}

void CDebug::flush() {
#if DEBUG_USE_CDC
    if (tud_cdc_connected()) {
        tud_cdc_write_flush();
    }
#endif
    // UART is blocking, no flush needed
}

#endif // DEBUG_ENABLED
