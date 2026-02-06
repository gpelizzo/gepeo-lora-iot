/**
 * @file    CUart.cpp
 * @brief   UART wrapper class implementation
 */

#include "CUart.hpp"
#include <cstdio>
#include <cstring>

CUart::CUart(const Config& config)
    : m_config(config)
    , m_handle{}
    , m_initialized(false)
{
}

CUart::~CUart()
{
    if (m_initialized) {
        deinit();
    }
}

void CUart::enableClocks()
{
    /* Enable GPIO clock based on port */
    if (m_config.pins.txPort == GPIOA || m_config.pins.rxPort == GPIOA) {
        __HAL_RCC_GPIOA_CLK_ENABLE();
    }
    if (m_config.pins.txPort == GPIOB || m_config.pins.rxPort == GPIOB) {
        __HAL_RCC_GPIOB_CLK_ENABLE();
    }
    if (m_config.pins.txPort == GPIOC || m_config.pins.rxPort == GPIOC) {
        __HAL_RCC_GPIOC_CLK_ENABLE();
    }

    /* Enable UART clock based on instance */
    if (m_config.instance == USART1) {
        __HAL_RCC_USART1_CLK_ENABLE();
    } else if (m_config.instance == USART2) {
        __HAL_RCC_USART2_CLK_ENABLE();
    } else if (m_config.instance == LPUART1) {
        __HAL_RCC_LPUART1_CLK_ENABLE();
    }
}

void CUart::initGpio()
{
    GPIO_InitTypeDef gpioInit{};

    /* Configure TX pin */
    gpioInit.Pin = m_config.pins.txPin;
    gpioInit.Mode = GPIO_MODE_AF_PP;
    gpioInit.Pull = GPIO_NOPULL;
    gpioInit.Speed = GPIO_SPEED_FREQ_LOW;
    gpioInit.Alternate = m_config.pins.alternateFunction;
    HAL_GPIO_Init(m_config.pins.txPort, &gpioInit);

    /* Configure RX pin */
    gpioInit.Pin = m_config.pins.rxPin;
    gpioInit.Mode = GPIO_MODE_AF_PP;
    gpioInit.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(m_config.pins.rxPort, &gpioInit);
}

ErrorCode_t CUart::init()
{
    if (m_initialized) {
        return ERR_OK;
    }

    /* Enable clocks */
    enableClocks();

    /* Initialize GPIO */
    initGpio();

    /* Configure UART */
    m_handle.Instance = m_config.instance;
    m_handle.Init.BaudRate = m_config.baudrate;
    m_handle.Init.WordLength = UART_WORDLENGTH_8B;
    m_handle.Init.StopBits = UART_STOPBITS_1;
    m_handle.Init.Parity = UART_PARITY_NONE;
    m_handle.Init.Mode = UART_MODE_TX_RX;
    m_handle.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    m_handle.Init.OverSampling = UART_OVERSAMPLING_16;
    m_handle.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    m_handle.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    m_handle.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;

    if (HAL_UART_Init(&m_handle) != HAL_OK) {
        return ERR_HARDWARE;
    }

    m_initialized = true;
    return ERR_OK;
}

ErrorCode_t CUart::deinit()
{
    if (!m_initialized) {
        return ERR_NOT_INITIALIZED;
    }

    if (HAL_UART_DeInit(&m_handle) != HAL_OK) {
        return ERR_HARDWARE;
    }

    m_initialized = false;
    return ERR_OK;
}

ErrorCode_t CUart::print(const char* str)
{
    if (!m_initialized) {
        return ERR_NOT_INITIALIZED;
    }

    if (str == nullptr) {
        return ERR_INVALID_PARAM;
    }

    return transmit(reinterpret_cast<const uint8_t*>(str),
                    static_cast<uint16_t>(strlen(str)));
}

ErrorCode_t CUart::printf(const char* fmt, ...)
{
    if (!m_initialized) {
        return ERR_NOT_INITIALIZED;
    }

    if (fmt == nullptr) {
        return ERR_INVALID_PARAM;
    }

    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(m_txBuffer, sizeof(m_txBuffer), fmt, args);
    va_end(args);

    if (len < 0) {
        return ERR_FAIL;
    }

    if (static_cast<size_t>(len) >= sizeof(m_txBuffer)) {
        len = sizeof(m_txBuffer) - 1;
    }

    return transmit(reinterpret_cast<const uint8_t*>(m_txBuffer),
                    static_cast<uint16_t>(len));
}

ErrorCode_t CUart::printHex(const char* prefix, const uint8_t* data, uint16_t len)
{
    if (!m_initialized) {
        return ERR_NOT_INITIALIZED;
    }

    if (data == nullptr) {
        return ERR_INVALID_PARAM;
    }

    int offset = 0;

    /* Print prefix */
    if (prefix != nullptr) {
        offset = snprintf(m_txBuffer, sizeof(m_txBuffer), "%s", prefix);
    }

    /* Print hex bytes (limit to avoid buffer overflow) */
    const uint16_t maxBytes = 32;
    uint16_t bytesToPrint = (len < maxBytes) ? len : maxBytes;

    for (uint16_t i = 0; i < bytesToPrint && offset < static_cast<int>(sizeof(m_txBuffer) - 4); i++) {
        offset += snprintf(m_txBuffer + offset, sizeof(m_txBuffer) - offset, "%02X ", data[i]);
    }

    /* Add newline */
    offset += snprintf(m_txBuffer + offset, sizeof(m_txBuffer) - offset, "\r\n");

    return transmit(reinterpret_cast<const uint8_t*>(m_txBuffer),
                    static_cast<uint16_t>(offset));
}

ErrorCode_t CUart::transmit(const uint8_t* data, uint16_t len, uint32_t timeout)
{
    if (!m_initialized) {
        return ERR_NOT_INITIALIZED;
    }

    if (data == nullptr || len == 0) {
        return ERR_INVALID_PARAM;
    }

    HAL_StatusTypeDef status = HAL_UART_Transmit(&m_handle, data, len, timeout);

    switch (status) {
        case HAL_OK:
            return ERR_OK;
        case HAL_TIMEOUT:
            return ERR_TIMEOUT;
        case HAL_BUSY:
            return ERR_BUSY;
        default:
            return ERR_FAIL;
    }
}

ErrorCode_t CUart::receive(uint8_t* data, uint16_t len, uint32_t timeout)
{
    if (!m_initialized) {
        return ERR_NOT_INITIALIZED;
    }

    if (data == nullptr || len == 0) {
        return ERR_INVALID_PARAM;
    }

    HAL_StatusTypeDef status = HAL_UART_Receive(&m_handle, data, len, timeout);

    switch (status) {
        case HAL_OK:
            return ERR_OK;
        case HAL_TIMEOUT:
            return ERR_TIMEOUT;
        case HAL_BUSY:
            return ERR_BUSY;
        default:
            return ERR_FAIL;
    }
}
