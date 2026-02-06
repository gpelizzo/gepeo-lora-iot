/**
 * @file    define.h
 * @brief   Global definitions for Wio-E5 LoRa project
 *          All hardware pins, constants, and magic numbers
 */

#ifndef __DEFINE_H
#define __DEFINE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32wlxx_hal.h"

/*===========================================================================*/
/*                              SYSTEM                                       */
/*===========================================================================*/

#define SYS_CLOCK_FREQ_HZ           48000000UL
#define HSE_FREQ_HZ                 32000000UL

/*===========================================================================*/
/*                              DEBUG                                        */
/*===========================================================================*/

#define DEBUG_ENABLED               1   /* 1 = debug output, 0 = disabled */

/*===========================================================================*/
/*                              LED (simple)                                 */
/*===========================================================================*/

#define LED_SIMPLE_ENABLED          0   /* 0 = disabled, 1 = enabled */
#define LED_PIN                     GPIO_PIN_4
#define LED_PORT                    GPIOB
#define LED_GPIO_CLK_ENABLE()       __HAL_RCC_GPIOB_CLK_ENABLE()

/*===========================================================================*/
/*                              DOTSTAR RGB LED                              */
/*===========================================================================*/

#define DOTSTAR_ENABLED             1   /* 1 = enabled, 0 = disabled */
#define DOTSTAR_CLK_PIN             GPIO_PIN_3
#define DOTSTAR_CLK_PORT            GPIOB
#define DOTSTAR_DATA_PIN            GPIO_PIN_5
#define DOTSTAR_DATA_PORT           GPIOB

/*===========================================================================*/
/*                              BUZZER (PWM)                                 */
/*===========================================================================*/

#define BUZZER_ENABLED              1   /* 1 = enabled, 0 = disabled */
#define BUZZER_PIN                  GPIO_PIN_15
#define BUZZER_PORT                 GPIOA
#define BUZZER_GPIO_CLK_ENABLE()    __HAL_RCC_GPIOA_CLK_ENABLE()
#define BUZZER_GPIO_AF              GPIO_AF1_TIM2
#define BUZZER_TIM                  TIM2
#define BUZZER_TIM_CHANNEL          TIM_CHANNEL_1
#define BUZZER_TIM_CLK_ENABLE()     __HAL_RCC_TIM2_CLK_ENABLE()
#define BUZZER_RESONANT_FREQ_HZ     4000    /* FUET-9018 resonant frequency */

/*===========================================================================*/
/*                              CONFIG BUTTON                                */
/*===========================================================================*/

#define CONFIG_BTN_PIN              GPIO_PIN_3
#define CONFIG_BTN_PORT             GPIOA
#define CONFIG_BTN_GPIO_CLK_ENABLE() __HAL_RCC_GPIOA_CLK_ENABLE()
#define CONFIG_BTN_ACTIVE_LOW       1           /* 1 = pressed when LOW (pull-up) */
#define CONFIG_BTN_DEBOUNCE_MS      50
#define CONFIG_BTN_SAMPLE_COUNT     10          /* Number of samples for debounce */
#define CONFIG_BTN_PRESS_THRESHOLD  7           /* Samples needed to consider pressed */

/*===========================================================================*/
/*                              USB DETECTION                                */
/*===========================================================================*/

#define USB_DETECT_ENABLED          1   /* 1 = enabled, 0 = disabled */
#define USB_DETECT_PIN              GPIO_PIN_2
#define USB_DETECT_PORT             GPIOA
#define USB_DETECT_GPIO_CLK_ENABLE() __HAL_RCC_GPIOA_CLK_ENABLE()
#define USB_DETECT_ACTIVE_HIGH      0   /* 0 = LOW when USB connected (NMOS inverter) */

/*===========================================================================*/
/*                              DOOR/WINDOW SENSORS                          */
/*===========================================================================*/

#define SENSOR_ENABLED              1   /* 1 = enabled, 0 = disabled */
#define SENSOR0_PIN                 GPIO_PIN_0
#define SENSOR0_PORT                GPIOC
#define SENSOR1_PIN                 GPIO_PIN_1
#define SENSOR1_PORT                GPIOC
#define SENSOR_GPIO_CLK_ENABLE()    __HAL_RCC_GPIOC_CLK_ENABLE()
#define SENSOR_FLASH_DURATION_MS    1500
#define SENSOR_DEBOUNCE_MS          300     /* Debounce time for reed switches */

/*===========================================================================*/
/*                              IP5306 BATTERY MONITOR                       */
/*===========================================================================*/

#define IP5306_ENABLED              1   /* 1 = enabled, 0 = disabled */
#define IP5306_LED1_PIN             GPIO_PIN_13
#define IP5306_LED1_PORT            GPIOB
#define IP5306_LED2_PIN             GPIO_PIN_15
#define IP5306_LED2_PORT            GPIOB
#define IP5306_GPIO_CLK_ENABLE()    __HAL_RCC_GPIOB_CLK_ENABLE()

/*===========================================================================*/
/*                              BISTABLE RELAY (L9110S)                      */
/*===========================================================================*/

#define RELAY_ENABLED               1   /* 1 = enabled, 0 = disabled */
#define RELAY_IA_PIN                GPIO_PIN_10     /* L9110S IA (pin 6) */
#define RELAY_IA_PORT               GPIOB
#define RELAY_IB_PIN                GPIO_PIN_9      /* L9110S IB (pin 7) */
#define RELAY_IB_PORT               GPIOB
#define RELAY_GPIO_CLK_ENABLE()     __HAL_RCC_GPIOB_CLK_ENABLE()
#define RELAY_PULSE_MS              50              /* Default pulse duration */

/*===========================================================================*/
/*                              DEBUG UART                                   */
/*===========================================================================*/

#define DEBUG_UART_INSTANCE         USART1
#define DEBUG_UART_BAUDRATE         115200UL
#define DEBUG_UART_IRQn             USART1_IRQn

/* TX Pin */
#define DEBUG_UART_TX_PIN           GPIO_PIN_6
#define DEBUG_UART_TX_PORT          GPIOB

/* RX Pin */
#define DEBUG_UART_RX_PIN           GPIO_PIN_7
#define DEBUG_UART_RX_PORT          GPIOB

/* Alternate function */
#define DEBUG_UART_GPIO_AF          GPIO_AF7_USART1

/* Clocks */
#define DEBUG_UART_GPIO_CLK_ENABLE()    __HAL_RCC_GPIOB_CLK_ENABLE()
#define DEBUG_UART_CLK_ENABLE()         __HAL_RCC_USART1_CLK_ENABLE()

/* Buffers */
#define DEBUG_UART_TX_BUFFER_SIZE   256
#define DEBUG_UART_RX_BUFFER_SIZE   256

/*===========================================================================*/
/*                              I2C                                          */
/*===========================================================================*/

#define I2C1_SCL_PIN                GPIO_PIN_9
#define I2C1_SCL_PORT               GPIOA
#define I2C1_SDA_PIN                GPIO_PIN_10
#define I2C1_SDA_PORT               GPIOA
#define I2C1_GPIO_AF                GPIO_AF4_I2C1
#define I2C1_GPIO_CLK_ENABLE()      __HAL_RCC_GPIOA_CLK_ENABLE()
#define I2C1_CLK_ENABLE()           __HAL_RCC_I2C1_CLK_ENABLE()
#define I2C1_FREQUENCY_HZ           400000UL    /* 400 kHz */
#define I2C1_TIMING                 0x00707CBB  /* 400kHz @ 48MHz PCLK (CubeMX) */

/*===========================================================================*/
/*                              HTU21D                                       */
/*===========================================================================*/

#define HTU21D_SENSOR_ADDRESS       0x40        /* Fixed address */
#define HTU21D_READ_INTERVAL_MS     10000       /* 10 seconds */

/*===========================================================================*/
/*                              RF / LORA                                    */
/*===========================================================================*/

/* Frequency */
#define RF_FREQUENCY_HZ             868000000UL     /* EU868 ISM band */
#define RF_FREQUENCY_MIN_HZ         863000000UL
#define RF_FREQUENCY_MAX_HZ         870000000UL

/* TX Power */
#define RF_TX_POWER_DBM             14              /* +14 dBm */
#define RF_TX_POWER_MIN_DBM         (-9)
#define RF_TX_POWER_MAX_DBM         22

/* Modulation defaults */
#define RF_SPREADING_FACTOR         9               /* SF9 */
#define RF_BANDWIDTH                LORA_BW_125     /* 125 kHz */
#define RF_CODING_RATE              LORA_CR_4_5     /* 4/5 */

/* Packet */
#define RF_PREAMBLE_LENGTH          12
#define RF_SYNC_WORD_PRIVATE        0x1442
#define RF_SYNC_WORD_PUBLIC         0x1424
#define RF_SYNC_WORD                RF_SYNC_WORD_PRIVATE

#define RF_CRC_ENABLED              true
#define RF_FIXED_LENGTH             false
#define RF_INVERT_IQ                false

/* Buffers */
#define RF_BUFFER_SIZE              256
#define RF_MAX_PAYLOAD_SIZE         255

/* Timeouts (ms) */
#define RF_TX_TIMEOUT_MS            5000
#define RF_RX_TIMEOUT_MS            10000

/*===========================================================================*/
/*                              TIMING                                       */
/*===========================================================================*/

#define TICK_RATE_HZ                1000            /* SysTick 1ms */
#define STARTUP_DELAY_MS            100

/*===========================================================================*/
/*                      BUSY-WAIT LOOP ITERATIONS                            */
/*===========================================================================*/
/* At 48MHz, ~3-4 cycles per iteration: 100000 loops ≈ 8ms */

#define BUSY_WAIT_ERROR_HANDLER     100000  /* ~8ms LED toggle in Error_Handler */
#define BUSY_WAIT_SUBGHZ_IRQ        50000   /* ~4ms blink in SUBGHZSPI_IRQHandler */
#define BUSY_WAIT_HARDFAULT         30000   /* ~2.5ms blink in HardFault */
#define BUSY_WAIT_MEMMANAGE         40000   /* ~3ms blink in MemManage */
#define BUSY_WAIT_BUSFAULT          60000   /* ~5ms blink in BusFault */
#define BUSY_WAIT_USAGEFAULT        80000   /* ~6.5ms blink in UsageFault */
#define BUSY_WAIT_STACK_OVERFLOW    25000   /* ~2ms blink in stack overflow */
#define BUSY_WAIT_RELAY_ISR         400000  /* ~32ms pulse in relay ISR */

/*===========================================================================*/
/*                              ERROR CODES                                  */
/*===========================================================================*/

typedef enum {
    ERR_OK = 0,
    ERR_FAIL,
    ERR_TIMEOUT,
    ERR_BUSY,
    ERR_INVALID_PARAM,
    ERR_NOT_INITIALIZED,
    ERR_HARDWARE,
    ERR_CRC,
    ERR_BUFFER_OVERFLOW
} ErrorCode_t;

#ifdef __cplusplus
}
#endif

#endif /* __DEFINE_H */
