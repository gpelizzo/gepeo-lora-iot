/**
 * @file    main.h
 * @brief   Main header file for Wio-E5 LoRa project
 * @note    Hardware definitions are in define.h
 */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32wlxx_hal.h"

/* Error handler */
void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
