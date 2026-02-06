/**
 * @file    FreeRTOSConfig.h
 * @brief   FreeRTOS configuration for STM32WLE5JC (Wio-E5)
 *          Static allocation only - no dynamic memory allocation
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/*===========================================================================*/
/*                          Hardware Specifics                               */
/*===========================================================================*/

/* Cortex-M4 specific definitions */
#ifdef __NVIC_PRIO_BITS
    #define configPRIO_BITS             __NVIC_PRIO_BITS
#else
    #define configPRIO_BITS             4   /* STM32WL has 4 priority bits */
#endif

/* Interrupt priorities */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5

#define configKERNEL_INTERRUPT_PRIORITY         (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

/*===========================================================================*/
/*                          Core Configuration                               */
/*===========================================================================*/

#define configCPU_CLOCK_HZ                      48000000UL  /* 48 MHz PLL */
#define configTICK_RATE_HZ                      1000        /* 1 ms tick */
#define configMAX_PRIORITIES                    5
#define configMINIMAL_STACK_SIZE                128         /* Words (512 bytes) */
#define configTOTAL_HEAP_SIZE                   0           /* No heap - static only */
#define configMAX_TASK_NAME_LEN                 16
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS

/*===========================================================================*/
/*                          Static Allocation                                */
/*===========================================================================*/

#define configSUPPORT_STATIC_ALLOCATION         1
#define configSUPPORT_DYNAMIC_ALLOCATION        0

/*===========================================================================*/
/*                          Feature Selection                                */
/*===========================================================================*/

#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_QUEUE_SETS                    0
#define configUSE_TASK_NOTIFICATIONS            1
#define configTASK_NOTIFICATION_ARRAY_ENTRIES   1

/*===========================================================================*/
/*                          Timer Configuration                              */
/*===========================================================================*/

#define configUSE_TIMERS                        1
#define configTIMER_TASK_PRIORITY               (configMAX_PRIORITIES - 1)
#define configTIMER_QUEUE_LENGTH                5
#define configTIMER_TASK_STACK_DEPTH            configMINIMAL_STACK_SIZE

/*===========================================================================*/
/*                          Co-routine Configuration                         */
/*===========================================================================*/

#define configUSE_CO_ROUTINES                   0

/*===========================================================================*/
/*                          Optional Functions                               */
/*===========================================================================*/

#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     0   /* No delete with static */
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_xTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_xTaskGetIdleTaskHandle          1
#define INCLUDE_eTaskGetState                   1
#define INCLUDE_xTimerPendFunctionCall          1
#define INCLUDE_xTaskAbortDelay                 0
#define INCLUDE_xTaskGetHandle                  0

/*===========================================================================*/
/*                          Debug Configuration                              */
/*===========================================================================*/

#define configCHECK_FOR_STACK_OVERFLOW          2   /* Method 2 - pattern check */
#define configUSE_TRACE_FACILITY                0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0
#define configGENERATE_RUN_TIME_STATS           0
#define configRECORD_STACK_HIGH_ADDRESS         1

/* Assert configuration */
#define configASSERT(x) if ((x) == 0) { taskDISABLE_INTERRUPTS(); for(;;); }

/*===========================================================================*/
/*                       Cortex-M Handler Names                              */
/*===========================================================================*/

/* Map FreeRTOS handlers to vector table names */
#define vPortSVCHandler         SVC_Handler
#define xPortPendSVHandler      PendSV_Handler
/* Note: SysTick_Handler is defined in main.cpp and calls xPortSysTickHandler() */

#endif /* FREERTOS_CONFIG_H */
