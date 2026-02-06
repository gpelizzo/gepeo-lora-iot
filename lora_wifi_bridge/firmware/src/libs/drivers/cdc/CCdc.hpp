#ifndef CCDC_HPP
#define CCDC_HPP

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include "FreeRTOS.h"
#include "semphr.h"
#include "queue.h"

// RX buffer size (must be >= CMD_BUFFER_SIZE in vtask_settings.cpp)
#define CDC_RX_BUFFER_SIZE 1024

class CCdc {
private:
    static QueueHandle_t s_rxQueue;
    static SemaphoreHandle_t s_txMutex;
    static bool s_initialized;

    // Static queue allocation
    static StaticQueue_t s_rxQueueBuffer;
    static uint8_t s_rxQueueStorage[CDC_RX_BUFFER_SIZE];

public:
    /**
     * @brief Initialize CDC (must be called after tusb_init)
     */
    static void init();

    /**
     * @brief Check if CDC is connected
     */
    static bool connected();

    // =========================================================================
    // TX (write)
    // =========================================================================

    /**
     * @brief Write raw data
     */
    static void write(const uint8_t* pData, size_t len);

    /**
     * @brief Write a single byte
     */
    static void writeByte(uint8_t byte);

    /**
     * @brief Printf-style formatted output
     */
    static void printf(const char* pFmt, ...);

    // =========================================================================
    // RX (read)
    // =========================================================================

    /**
     * @brief Check if data is available
     */
    static bool available();

    /**
     * @brief Get number of bytes available
     */
    static size_t availableCount();

    /**
     * @brief Read a single byte (blocking)
     * @param timeoutMs Timeout in ms (0 = no wait, portMAX_DELAY = forever)
     * @return Byte read, or -1 on timeout
     */
    static int read(uint32_t timeoutMs = portMAX_DELAY);

    /**
     * @brief Read bytes into buffer
     * @return Number of bytes read
     */
    static size_t readBytes(uint8_t* pBuffer, size_t maxLen, uint32_t timeoutMs = 100);

    /**
     * @brief Read a line (until \r or \n)
     * @return Length of line (excluding terminator), or 0 on timeout
     */
    static size_t readLine(char* pBuffer, size_t maxLen, uint32_t timeoutMs = 1000);

    /**
     * @brief Clear RX buffer
     */
    static void flushRx();

    // =========================================================================
    // Callback (called from tud_cdc_rx_cb)
    // =========================================================================

    /**
     * @brief Called when CDC receives data (from ISR context)
     */
    static void onRxData();

    /**
     * @brief Reboot the device (sends OK response first)
     * @note This function does not return
     */
    static void reboot();
};

#endif // CCDC_HPP
