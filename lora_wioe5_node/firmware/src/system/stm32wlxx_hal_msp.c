/**
 * @file    stm32wlxx_hal_msp.c
 * @brief   HAL MSP (MCU Support Package) initialization callbacks
 */

#include "main.h"

/**
 * @brief  Initialize the SUBGHZ MSP
 * @param  hsubghz: SUBGHZ handle
 */
void HAL_SUBGHZ_MspInit(SUBGHZ_HandleTypeDef* hsubghz)
{
    (void)hsubghz;

    /* Set SysTick to highest priority so HAL_GetTick() works in ISR */
    HAL_NVIC_SetPriority(SysTick_IRQn, 0, 0);

    /* Configure EXTI Line 44 for SUBGHZ Radio IRQ */
    /* Line 44 = bit 12 in xMR2/xTSR2/PR2 registers (44-32=12) */
    EXTI->IMR2 |= (1UL << 12);    /* Unmask interrupt */
    EXTI->RTSR2 |= (1UL << 12);   /* Rising edge trigger */
    EXTI->PR2 = (1UL << 12);      /* Clear any pending flag */

    /* Configure SUBGHZ Radio IRQ - lower priority than SysTick */
    /* NOTE: Do NOT enable NVIC here - Radio_Receive will enable after clearing radio IRQs */
    HAL_NVIC_SetPriority(SUBGHZ_Radio_IRQn, 5, 0);
    /* HAL_NVIC_EnableIRQ disabled - done in Radio_Receive */
}

/**
 * @brief  DeInitialize the SUBGHZ MSP
 * @param  hsubghz: SUBGHZ handle
 */
void HAL_SUBGHZ_MspDeInit(SUBGHZ_HandleTypeDef* hsubghz)
{
    /* Disable SUBGHZ Radio interrupts */
    HAL_NVIC_DisableIRQ(SUBGHZ_Radio_IRQn);
}
