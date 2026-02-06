/**
 * @file    CI2C.cpp
 * @brief   I2C Master driver implementation for STM32WL
 */

#include "CI2C.hpp"
#include "define.h"

/*===========================================================================*/
/*                          Constructor                                      */
/*===========================================================================*/

CI2C::CI2C(const I2CConfig_t& config)
    : m_config(config)
    , m_hi2c{}
    , m_initialized(false)
{
}

/*===========================================================================*/
/*                          Public Methods                                   */
/*===========================================================================*/

bool CI2C::init()
{
    if (m_initialized) {
        return true;
    }

    /* Initialize GPIO pins */
    initGpio();

    /* Initialize I2C peripheral */
    initI2c();

    return m_initialized;
}

bool CI2C::isDevicePresent(uint8_t addr)
{
    if (!m_initialized) {
        return false;
    }

    /* Try to communicate with device - HAL_I2C_IsDeviceReady */
    HAL_StatusTypeDef status = HAL_I2C_IsDeviceReady(
        &m_hi2c,
        (uint16_t)(addr << 1),
        1,
        I2C_DEFAULT_TIMEOUT_MS
    );

    return (status == HAL_OK);
}

int CI2C::write(uint8_t addr, const uint8_t* pData, size_t len, uint32_t timeoutMs)
{
    if (!m_initialized || pData == nullptr) {
        return -1;
    }

    HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(
        &m_hi2c,
        (uint16_t)(addr << 1),
        const_cast<uint8_t*>(pData),
        (uint16_t)len,
        timeoutMs
    );

    return (status == HAL_OK) ? (int)len : -1;
}

int CI2C::read(uint8_t addr, uint8_t* pData, size_t len, uint32_t timeoutMs)
{
    if (!m_initialized || pData == nullptr) {
        return -1;
    }

    HAL_StatusTypeDef status = HAL_I2C_Master_Receive(
        &m_hi2c,
        (uint16_t)(addr << 1),
        pData,
        (uint16_t)len,
        timeoutMs
    );

    return (status == HAL_OK) ? (int)len : -1;
}

bool CI2C::writeRead(uint8_t addr, const uint8_t* pTxData, size_t txLen,
                     uint8_t* pRxData, size_t rxLen, uint32_t timeoutMs)
{
    if (!m_initialized || pTxData == nullptr || pRxData == nullptr) {
        return false;
    }

    /* Use HAL_I2C_Mem_Read for register-based read (most common case) */
    /* This handles the repeated start automatically */
    if (txLen == 1) {
        HAL_StatusTypeDef status = HAL_I2C_Mem_Read(
            &m_hi2c,
            (uint16_t)(addr << 1),
            pTxData[0],
            I2C_MEMADD_SIZE_8BIT,
            pRxData,
            (uint16_t)rxLen,
            timeoutMs
        );
        return (status == HAL_OK);
    }

    /* For multi-byte register address, use sequential calls */
    HAL_StatusTypeDef status = HAL_I2C_Master_Seq_Transmit_IT(
        &m_hi2c,
        (uint16_t)(addr << 1),
        const_cast<uint8_t*>(pTxData),
        (uint16_t)txLen,
        I2C_FIRST_FRAME
    );

    if (status != HAL_OK) {
        return false;
    }

    /* Wait for transmit to complete */
    uint32_t startTick = HAL_GetTick();
    while (HAL_I2C_GetState(&m_hi2c) != HAL_I2C_STATE_READY) {
        if ((HAL_GetTick() - startTick) > timeoutMs) {
            return false;
        }
    }

    status = HAL_I2C_Master_Seq_Receive_IT(
        &m_hi2c,
        (uint16_t)(addr << 1),
        pRxData,
        (uint16_t)rxLen,
        I2C_LAST_FRAME
    );

    if (status != HAL_OK) {
        return false;
    }

    /* Wait for receive to complete */
    startTick = HAL_GetTick();
    while (HAL_I2C_GetState(&m_hi2c) != HAL_I2C_STATE_READY) {
        if ((HAL_GetTick() - startTick) > timeoutMs) {
            return false;
        }
    }

    return true;
}

/*===========================================================================*/
/*                          Private Methods                                  */
/*===========================================================================*/

void CI2C::initGpio()
{
    GPIO_InitTypeDef GPIO_InitStruct{};

    /* Enable GPIO clocks */
    if (m_config.sclPort == GPIOA || m_config.sdaPort == GPIOA) {
        __HAL_RCC_GPIOA_CLK_ENABLE();
    }
    if (m_config.sclPort == GPIOB || m_config.sdaPort == GPIOB) {
        __HAL_RCC_GPIOB_CLK_ENABLE();
    }

    /* Configure SCL pin */
    GPIO_InitStruct.Pin = m_config.sclPin;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Pull = GPIO_NOPULL;  /* External pull-ups assumed */
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = m_config.alternateFunc;
    HAL_GPIO_Init(m_config.sclPort, &GPIO_InitStruct);

    /* Configure SDA pin */
    GPIO_InitStruct.Pin = m_config.sdaPin;
    HAL_GPIO_Init(m_config.sdaPort, &GPIO_InitStruct);
}

void CI2C::initI2c()
{
    /* Enable I2C clock */
    if (m_config.instance == I2C1) {
        __HAL_RCC_I2C1_CLK_ENABLE();
    } else if (m_config.instance == I2C2) {
        __HAL_RCC_I2C2_CLK_ENABLE();
    } else if (m_config.instance == I2C3) {
        __HAL_RCC_I2C3_CLK_ENABLE();
    }

    /* Configure I2C */
    m_hi2c.Instance = m_config.instance;
    m_hi2c.Init.Timing = I2C1_TIMING;
    m_hi2c.Init.OwnAddress1 = 0;
    m_hi2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    m_hi2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    m_hi2c.Init.OwnAddress2 = 0;
    m_hi2c.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
    m_hi2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    m_hi2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;

    if (HAL_I2C_Init(&m_hi2c) == HAL_OK) {
        /* Configure analog filter */
        HAL_I2CEx_ConfigAnalogFilter(&m_hi2c, I2C_ANALOGFILTER_ENABLE);

        /* Configure digital filter */
        HAL_I2CEx_ConfigDigitalFilter(&m_hi2c, 0);

        m_initialized = true;
    }
}
