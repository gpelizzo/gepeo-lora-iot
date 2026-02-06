/**
 * @file CUartRx.h
 * @brief Interrupt-driven UART receiver with circular buffer
 *
 * Guarantees zero data loss by using IRQ handler to immediately
 * empty the hardware FIFO into a large circular buffer.
 */

#ifndef CUARTRX_H
#define CUARTRX_H

#include <stdint.h>
#include <stddef.h>
#include "hardware/uart.h"

// =============================================================================
// Configuration
// =============================================================================
#define UART_RX_BUFFER_SIZE     2048    // Circular buffer size (must be power of 2)
#define UART_RX_LINE_MAX_LEN    512     // Maximum line length

// =============================================================================
// CUartRx Class
// =============================================================================
class CUartRx {
public:
    /**
     * @brief Constructor
     * @param pUart UART instance (uart0 or uart1)
     * @param pinTx TX pin number
     * @param pinRx RX pin number
     * @param baudRate UART baud rate
     */
    CUartRx(uart_inst_t* pUart, uint8_t pinTx, uint8_t pinRx, uint32_t baudRate);

    /**
     * @brief Destructor
     */
    ~CUartRx();

    /**
     * @brief Initialize UART and enable RX interrupt
     * @return true if successful
     */
    bool init();

    /**
     * @brief Deinitialize and disable interrupts
     */
    void deinit();

    /**
     * @brief IRQ handler - call from UART ISR
     * Must be called from the appropriate UART IRQ handler
     */
    void onRxIrq();

    /**
     * @brief Check if a complete line is available
     * @return true if at least one complete line (ending with \n) is available
     */
    bool hasLine() const;

    /**
     * @brief Get the next complete line
     * @param pBuffer Output buffer
     * @param maxLen Maximum buffer length
     * @return Length of line (excluding \r\n), 0 if no line available
     *
     * The line is returned WITHOUT the trailing \r\n
     */
    size_t getLine(char* pBuffer, size_t maxLen);

    /**
     * @brief Get number of bytes available in buffer
     * @return Number of bytes that can be read
     */
    size_t available() const;

    /**
     * @brief Read raw bytes from buffer
     * @param pBuffer Output buffer
     * @param len Number of bytes to read
     * @return Number of bytes actually read
     */
    size_t read(char* pBuffer, size_t len);

    /**
     * @brief Peek at data without removing from buffer
     * @param pBuffer Output buffer
     * @param len Number of bytes to peek
     * @return Number of bytes actually peeked
     */
    size_t peek(char* pBuffer, size_t len) const;

    /**
     * @brief Clear the receive buffer
     */
    void clear();

    /**
     * @brief Send data over UART (blocking)
     * @param pData Data to send
     * @param len Data length
     */
    void write(const char* pData, size_t len);

    /**
     * @brief Send null-terminated string
     * @param pStr String to send
     */
    void writeStr(const char* pStr);

    /**
     * @brief Get UART instance
     */
    uart_inst_t* getUart() const { return m_pUart; }

    /**
     * @brief Get statistics
     */
    uint32_t getOverflowCount() const { return m_overflowCount; }
    uint32_t getTotalBytesReceived() const { return m_totalBytesReceived; }

private:
    uart_inst_t* m_pUart;
    uint8_t m_pinTx;
    uint8_t m_pinRx;
    uint32_t m_baudRate;
    bool m_initialized;

    // Circular buffer (volatile because modified in IRQ)
    char m_buffer[UART_RX_BUFFER_SIZE];
    volatile uint16_t m_head;       // Write position (IRQ context)
    volatile uint16_t m_tail;       // Read position (main context)

    // Statistics
    volatile uint32_t m_overflowCount;
    volatile uint32_t m_totalBytesReceived;

    // Helper to get buffer index with wrap-around
    static inline uint16_t wrapIndex(uint16_t index) {
        return index & (UART_RX_BUFFER_SIZE - 1);
    }
};

// =============================================================================
// Global IRQ Handler Registration
// =============================================================================
// These must be called to register the CUartRx instance for IRQ handling
void CUartRx_RegisterInstance(uart_inst_t* pUart, CUartRx* pInstance);
void CUartRx_UnregisterInstance(uart_inst_t* pUart);

#endif // CUARTRX_H
