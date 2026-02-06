/**
 * @file CUartRx.cpp
 * @brief Interrupt-driven UART receiver implementation
 */

#include "CUartRx.h"
#include "hardware/irq.h"
#include "pico/stdlib.h"
#include <string.h>

// =============================================================================
// Global Instance Pointers for IRQ Handlers
// =============================================================================
static CUartRx* s_pUart0Instance = nullptr;
static CUartRx* s_pUart1Instance = nullptr;

// =============================================================================
// IRQ Handlers
// =============================================================================
static void uart0_irq_handler() {
    if (s_pUart0Instance != nullptr) {
        s_pUart0Instance->onRxIrq();
    }
}

static void uart1_irq_handler() {
    if (s_pUart1Instance != nullptr) {
        s_pUart1Instance->onRxIrq();
    }
}

// =============================================================================
// Instance Registration
// =============================================================================
void CUartRx_RegisterInstance(uart_inst_t* pUart, CUartRx* pInstance) {
    if (pUart == uart0) {
        s_pUart0Instance = pInstance;
    } else if (pUart == uart1) {
        s_pUart1Instance = pInstance;
    }
}

void CUartRx_UnregisterInstance(uart_inst_t* pUart) {
    if (pUart == uart0) {
        s_pUart0Instance = nullptr;
    } else if (pUart == uart1) {
        s_pUart1Instance = nullptr;
    }
}

// =============================================================================
// Constructor / Destructor
// =============================================================================
CUartRx::CUartRx(uart_inst_t* pUart, uint8_t pinTx, uint8_t pinRx, uint32_t baudRate)
    : m_pUart(pUart)
    , m_pinTx(pinTx)
    , m_pinRx(pinRx)
    , m_baudRate(baudRate)
    , m_initialized(false)
    , m_head(0)
    , m_tail(0)
    , m_overflowCount(0)
    , m_totalBytesReceived(0)
{
    memset(m_buffer, 0, sizeof(m_buffer));
}

CUartRx::~CUartRx() {
    deinit();
}

// =============================================================================
// Initialization
// =============================================================================
bool CUartRx::init() {
    if (m_initialized) {
        return true;
    }

    // Initialize UART
    uart_init(m_pUart, m_baudRate);

    // Set TX and RX pins
    gpio_set_function(m_pinTx, GPIO_FUNC_UART);
    gpio_set_function(m_pinRx, GPIO_FUNC_UART);

    // Disable flow control
    uart_set_hw_flow(m_pUart, false, false);

    // Set format: 8N1
    uart_set_format(m_pUart, 8, 1, UART_PARITY_NONE);

    // Enable FIFO
    uart_set_fifo_enabled(m_pUart, true);

    // Register this instance for IRQ handling
    CUartRx_RegisterInstance(m_pUart, this);

    // Set up RX interrupt
    int l_uartIrq = (m_pUart == uart0) ? UART0_IRQ : UART1_IRQ;
    irq_handler_t l_handler = (m_pUart == uart0) ? uart0_irq_handler : uart1_irq_handler;

    // Set exclusive handler
    irq_set_exclusive_handler(l_uartIrq, l_handler);

    // Enable IRQ
    irq_set_enabled(l_uartIrq, true);

    // Enable RX interrupt on UART (trigger when FIFO has data)
    uart_set_irq_enables(m_pUart, true, false);

    m_initialized = true;
    return true;
}

void CUartRx::deinit() {
    if (!m_initialized) {
        return;
    }

    // Disable RX interrupt
    uart_set_irq_enables(m_pUart, false, false);

    // Disable IRQ
    int l_uartIrq = (m_pUart == uart0) ? UART0_IRQ : UART1_IRQ;
    irq_set_enabled(l_uartIrq, false);

    // Unregister instance
    CUartRx_UnregisterInstance(m_pUart);

    // Deinit UART
    uart_deinit(m_pUart);

    m_initialized = false;
}

// =============================================================================
// IRQ Handler
// =============================================================================
void CUartRx::onRxIrq() {
    // Read all available bytes from hardware FIFO
    while (uart_is_readable(m_pUart)) {
        char l_byte = (char)uart_getc(m_pUart);
        m_totalBytesReceived++;

        // Calculate next head position
        uint16_t l_nextHead = wrapIndex(m_head + 1);

        // Check for buffer overflow
        if (l_nextHead == m_tail) {
            // Buffer full - count overflow but don't store
            m_overflowCount++;
            continue;
        }

        // Store byte
        m_buffer[m_head] = l_byte;
        m_head = l_nextHead;
    }
}

// =============================================================================
// Data Access Methods
// =============================================================================
size_t CUartRx::available() const {
    uint16_t l_head = m_head;  // Snapshot volatile
    uint16_t l_tail = m_tail;

    if (l_head >= l_tail) {
        return l_head - l_tail;
    } else {
        return UART_RX_BUFFER_SIZE - l_tail + l_head;
    }
}

bool CUartRx::hasLine() const {
    uint16_t l_head = m_head;  // Snapshot volatile
    uint16_t l_tail = m_tail;

    // Scan buffer for newline
    while (l_tail != l_head) {
        if (m_buffer[l_tail] == '\n') {
            return true;
        }
        l_tail = wrapIndex(l_tail + 1);
    }

    return false;
}

size_t CUartRx::getLine(char* pBuffer, size_t maxLen) {
    if (pBuffer == nullptr || maxLen == 0) {
        return 0;
    }

    uint16_t l_head = m_head;  // Snapshot volatile
    uint16_t l_tail = m_tail;
    size_t l_lineLen = 0;

    // Find newline
    uint16_t l_scanPos = l_tail;
    bool l_foundNewline = false;

    while (l_scanPos != l_head) {
        if (m_buffer[l_scanPos] == '\n') {
            l_foundNewline = true;
            break;
        }
        l_lineLen++;
        l_scanPos = wrapIndex(l_scanPos + 1);
    }

    if (!l_foundNewline) {
        return 0;  // No complete line yet
    }

    // Copy line to output buffer (excluding \r\n)
    size_t l_copyLen = 0;
    while (l_tail != l_scanPos && l_copyLen < maxLen - 1) {
        char l_byte = m_buffer[l_tail];
        l_tail = wrapIndex(l_tail + 1);

        // Skip \r
        if (l_byte == '\r') {
            continue;
        }

        pBuffer[l_copyLen++] = l_byte;
    }

    // Skip the \n
    l_tail = wrapIndex(l_scanPos + 1);

    // Null-terminate
    pBuffer[l_copyLen] = '\0';

    // Update tail (atomic write)
    m_tail = l_tail;

    return l_copyLen;
}

size_t CUartRx::read(char* pBuffer, size_t len) {
    if (pBuffer == nullptr || len == 0) {
        return 0;
    }

    size_t l_available = available();
    size_t l_toRead = (len < l_available) ? len : l_available;

    for (size_t i = 0; i < l_toRead; i++) {
        pBuffer[i] = m_buffer[m_tail];
        m_tail = wrapIndex(m_tail + 1);
    }

    return l_toRead;
}

size_t CUartRx::peek(char* pBuffer, size_t len) const {
    if (pBuffer == nullptr || len == 0) {
        return 0;
    }

    uint16_t l_head = m_head;  // Snapshot volatile
    uint16_t l_tail = m_tail;
    size_t l_available = available();
    size_t l_toPeek = (len < l_available) ? len : l_available;

    for (size_t i = 0; i < l_toPeek; i++) {
        pBuffer[i] = m_buffer[l_tail];
        l_tail = wrapIndex(l_tail + 1);
    }

    return l_toPeek;
}

void CUartRx::clear() {
    m_tail = m_head;
}

// =============================================================================
// Write Methods
// =============================================================================
void CUartRx::write(const char* pData, size_t len) {
    if (pData == nullptr || len == 0) {
        return;
    }

    uart_write_blocking(m_pUart, (const uint8_t*)pData, len);
}

void CUartRx::writeStr(const char* pStr) {
    if (pStr == nullptr) {
        return;
    }

    uart_puts(m_pUart, pStr);
}
