#include "CCdc.hpp"
#include "tusb.h"
#include "hardware/watchdog.h"
#include "libs/utils/debug/debug_config.h"
#include <stdio.h>
#include <string.h>

// Static member initialization
QueueHandle_t CCdc::s_rxQueue = nullptr;
SemaphoreHandle_t CCdc::s_txMutex = nullptr;
bool CCdc::s_initialized = false;
StaticQueue_t CCdc::s_rxQueueBuffer;
uint8_t CCdc::s_rxQueueStorage[CDC_RX_BUFFER_SIZE];

void CCdc::init() {
    if (s_initialized) {
        return;
    }

    // Create RX queue (static allocation)
    s_rxQueue = xQueueCreateStatic(
        CDC_RX_BUFFER_SIZE,
        sizeof(uint8_t),
        s_rxQueueStorage,
        &s_rxQueueBuffer
    );

    // Create TX mutex
    s_txMutex = xSemaphoreCreateMutex();

    s_initialized = (s_rxQueue != nullptr && s_txMutex != nullptr);
}

bool CCdc::connected() {
    return tud_cdc_connected();
}

// =============================================================================
// TX (write)
// =============================================================================

void CCdc::write(const uint8_t* pData, size_t len) {
    if (!s_initialized || pData == nullptr || len == 0) {
        return;
    }

    if (xSemaphoreTake(s_txMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        while (len > 0) {
            uint32_t l_avail = tud_cdc_write_available();

            if (l_avail > 0) {
                uint32_t l_chunk = (len < l_avail) ? len : l_avail;
                uint32_t l_written = tud_cdc_write(pData, l_chunk);
                tud_cdc_write_flush();
                pData += l_written;
                len -= l_written;
            } else {
                // Buffer full, let TinyUSB process
                tud_task();
            }
        }
        xSemaphoreGive(s_txMutex);
    }
}

void CCdc::writeByte(uint8_t byte) {
    write(&byte, 1);
}

void CCdc::printf(const char* pFmt, ...) {
    if (!s_initialized || pFmt == nullptr) {
        return;
    }

    char l_buffer[256];
    va_list args;
    va_start(args, pFmt);
    int l_len = vsnprintf(l_buffer, sizeof(l_buffer), pFmt, args);
    va_end(args);

    if (l_len > 0) {
        write((const uint8_t*)l_buffer, l_len);
    }
}

// =============================================================================
// RX (read)
// =============================================================================

bool CCdc::available() {
    if (!s_initialized || s_rxQueue == nullptr) {
        return false;
    }
    return uxQueueMessagesWaiting(s_rxQueue) > 0;
}

size_t CCdc::availableCount() {
    if (!s_initialized || s_rxQueue == nullptr) {
        return 0;
    }
    return uxQueueMessagesWaiting(s_rxQueue);
}

int CCdc::read(uint32_t timeoutMs) {
    if (!s_initialized || s_rxQueue == nullptr) {
        return -1;
    }

    uint8_t l_byte;
    TickType_t l_ticks = (timeoutMs == portMAX_DELAY) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);

    if (xQueueReceive(s_rxQueue, &l_byte, l_ticks) == pdTRUE) {
        return l_byte;
    }
    return -1;
}

size_t CCdc::readBytes(uint8_t* pBuffer, size_t maxLen, uint32_t timeoutMs) {
    if (!s_initialized || pBuffer == nullptr || maxLen == 0) {
        return 0;
    }

    size_t l_count = 0;
    TickType_t l_ticks = pdMS_TO_TICKS(timeoutMs);

    while (l_count < maxLen) {
        uint8_t l_byte;
        if (xQueueReceive(s_rxQueue, &l_byte, l_ticks) == pdTRUE) {
            pBuffer[l_count++] = l_byte;
            // After first byte, use short timeout for subsequent bytes
            l_ticks = pdMS_TO_TICKS(10);
        } else {
            break;
        }
    }
    return l_count;
}

size_t CCdc::readLine(char* pBuffer, size_t maxLen, uint32_t timeoutMs) {
    if (!s_initialized || pBuffer == nullptr || maxLen == 0) {
        return 0;
    }

    size_t l_count = 0;
    TickType_t l_ticks = (timeoutMs == portMAX_DELAY) ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);

    while (l_count < maxLen - 1) {
        uint8_t l_byte;
        if (xQueueReceive(s_rxQueue, &l_byte, l_ticks) == pdTRUE) {
            // End of line
            if (l_byte == '\r' || l_byte == '\n') {
                // Skip subsequent \r or \n
                if (available()) {
                    uint8_t l_peek;
                    if (xQueuePeek(s_rxQueue, &l_peek, 0) == pdTRUE) {
                        if (l_peek == '\r' || l_peek == '\n') {
                            xQueueReceive(s_rxQueue, &l_peek, 0);
                        }
                    }
                }
                break;
            }
            pBuffer[l_count++] = (char)l_byte;
            // After first byte, use short timeout
            l_ticks = pdMS_TO_TICKS(100);
        } else {
            break;
        }
    }

    pBuffer[l_count] = '\0';
    return l_count;
}

void CCdc::flushRx() {
    if (s_rxQueue != nullptr) {
        xQueueReset(s_rxQueue);
    }
}

// =============================================================================
// Callback
// =============================================================================

void CCdc::onRxData() {
    if (!s_initialized || s_rxQueue == nullptr) {
        return;
    }

    // Read all available data from TinyUSB and put into queue
    // Note: Called from tud_task() which runs in task context, not ISR
    while (tud_cdc_available()) {
        uint8_t l_byte;
        if (tud_cdc_read(&l_byte, 1) == 1) {
            xQueueSend(s_rxQueue, &l_byte, 0);
        }
    }
}

// =============================================================================
// Reboot
// =============================================================================

void CCdc::reboot() {
    printf("OK\r\n");
    vTaskDelay(pdMS_TO_TICKS(100));  // Allow response to be sent
    watchdog_reboot(0, 0, 0);
    while (true) {}
}
