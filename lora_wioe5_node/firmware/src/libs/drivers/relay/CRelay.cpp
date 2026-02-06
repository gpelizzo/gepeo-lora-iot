/**
 * @file    CRelay.cpp
 * @brief   Bistable relay driver via L9110S H-bridge
 */

#include "CRelay.hpp"
#include "define.h"
#include "CDebug.hpp"

#if RELAY_ENABLED

/*===========================================================================*/
/*                          Singleton Instance                               */
/*===========================================================================*/

CRelay& CRelay::getInstance()
{
    static CRelay instance;
    return instance;
}

/*===========================================================================*/
/*                          Public Methods                                   */
/*===========================================================================*/

bool CRelay::init()
{
    if (m_initialized) {
        return true;
    }

    /* Enable GPIO clock */
    RELAY_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct{};
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    /* Configure IA pin (PB10) */
    GPIO_InitStruct.Pin = RELAY_IA_PIN;
    HAL_GPIO_Init(RELAY_IA_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(RELAY_IA_PORT, RELAY_IA_PIN, GPIO_PIN_RESET);

    /* Configure IB pin (PB9) */
    GPIO_InitStruct.Pin = RELAY_IB_PIN;
    HAL_GPIO_Init(RELAY_IB_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(RELAY_IB_PORT, RELAY_IB_PIN, GPIO_PIN_RESET);

    m_initialized = true;

    /* Force known state at boot (relay may have any state from before power cycle) */
    reset(50);

    DBG_PRINT("Relay init OK\r\n");
    return true;
}

void CRelay::set(uint16_t pulseMs)
{
    if (!m_initialized) {
        return;
    }

    /* SET: IA=HIGH, IB=LOW */
    HAL_GPIO_WritePin(RELAY_IB_PORT, RELAY_IB_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RELAY_IA_PORT, RELAY_IA_PIN, GPIO_PIN_SET);

    HAL_Delay(pulseMs);

    stopPulse();
    m_isSet = true;

    DBG_PRINT("Relay SET\r\n");
}

void CRelay::reset(uint16_t pulseMs)
{
    if (!m_initialized) {
        return;
    }

    /* RESET: IA=LOW, IB=HIGH */
    HAL_GPIO_WritePin(RELAY_IA_PORT, RELAY_IA_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RELAY_IB_PORT, RELAY_IB_PIN, GPIO_PIN_SET);

    HAL_Delay(pulseMs);

    stopPulse();
    m_isSet = false;

    DBG_PRINT("Relay RESET\r\n");
}

void CRelay::setFromISR()
{
    if (!m_initialized) {
        return;
    }

    /* SET: IA=HIGH, IB=LOW */
    HAL_GPIO_WritePin(RELAY_IB_PORT, RELAY_IB_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RELAY_IA_PORT, RELAY_IA_PIN, GPIO_PIN_SET);

    /* Busy-wait ~50ms @ 48MHz */
    for (volatile uint32_t i = 0; i < BUSY_WAIT_RELAY_ISR; i++);

    stopPulse();
    m_isSet = true;
}

void CRelay::resetFromISR()
{
    if (!m_initialized) {
        return;
    }

    /* RESET: IA=LOW, IB=HIGH */
    HAL_GPIO_WritePin(RELAY_IA_PORT, RELAY_IA_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RELAY_IB_PORT, RELAY_IB_PIN, GPIO_PIN_SET);

    /* Busy-wait ~50ms @ 48MHz */
    for (volatile uint32_t i = 0; i < BUSY_WAIT_RELAY_ISR; i++);

    stopPulse();
    m_isSet = false;
}

/*===========================================================================*/
/*                          Private Methods                                  */
/*===========================================================================*/

void CRelay::stopPulse()
{
    /* Both LOW = no current, relay holds state */
    HAL_GPIO_WritePin(RELAY_IA_PORT, RELAY_IA_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RELAY_IB_PORT, RELAY_IB_PIN, GPIO_PIN_RESET);
}

#endif /* RELAY_ENABLED */
