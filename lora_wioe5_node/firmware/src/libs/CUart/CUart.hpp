/**
 * @file    CUart.hpp
 * @brief   UART wrapper class for STM32
 */

#ifndef __CUART_HPP
#define __CUART_HPP

extern "C" {
#include "stm32wlxx_hal.h"
}

#include "define.h"
#include <cstdint>
#include <cstdarg>

class CUart {
public:
    /**
     * @brief Pin configuration structure
     */
    struct PinConfig {
        GPIO_TypeDef*   txPort;
        uint16_t        txPin;
        GPIO_TypeDef*   rxPort;
        uint16_t        rxPin;
        uint32_t        alternateFunction;
    };

    /**
     * @brief UART configuration structure
     */
    struct Config {
        USART_TypeDef*  instance;
        uint32_t        baudrate;
        PinConfig       pins;
    };

public:
    /**
     * @brief Constructor
     * @param config UART configuration
     */
    explicit CUart(const Config& config);

    /**
     * @brief Destructor
     */
    ~CUart();

    /* Prevent copy */
    CUart(const CUart&) = delete;
    CUart& operator=(const CUart&) = delete;

    /**
     * @brief Initialize the UART peripheral
     * @return ERR_OK on success
     */
    ErrorCode_t init();

    /**
     * @brief Deinitialize the UART peripheral
     * @return ERR_OK on success
     */
    ErrorCode_t deinit();

    /**
     * @brief Check if UART is initialized
     * @return true if initialized
     */
    bool isInitialized() const { return m_initialized; }

    /**
     * @brief Print a string
     * @param str Null-terminated string
     * @return ERR_OK on success
     */
    ErrorCode_t print(const char* str);

    /**
     * @brief Printf-style formatted output
     * @param fmt Format string
     * @param ... Variable arguments
     * @return ERR_OK on success
     */
    ErrorCode_t printf(const char* fmt, ...);

    /**
     * @brief Print hex dump
     * @param prefix Prefix string
     * @param data Data buffer
     * @param len Data length
     * @return ERR_OK on success
     */
    ErrorCode_t printHex(const char* prefix, const uint8_t* data, uint16_t len);

    /**
     * @brief Transmit data
     * @param data Data buffer
     * @param len Data length
     * @param timeout Timeout in ms
     * @return ERR_OK on success
     */
    ErrorCode_t transmit(const uint8_t* data, uint16_t len, uint32_t timeout = HAL_MAX_DELAY);

    /**
     * @brief Receive data
     * @param data Data buffer
     * @param len Data length
     * @param timeout Timeout in ms
     * @return ERR_OK on success
     */
    ErrorCode_t receive(uint8_t* data, uint16_t len, uint32_t timeout = HAL_MAX_DELAY);

    /**
     * @brief Get the HAL handle (for advanced use)
     * @return Pointer to UART handle
     */
    UART_HandleTypeDef* getHandle() { return &m_handle; }

private:
    Config              m_config;
    UART_HandleTypeDef  m_handle;
    bool                m_initialized;
    char                m_txBuffer[DEBUG_UART_TX_BUFFER_SIZE];

    /**
     * @brief Initialize GPIO pins
     */
    void initGpio();

    /**
     * @brief Enable peripheral clocks
     */
    void enableClocks();
};

#endif /* __CUART_HPP */
