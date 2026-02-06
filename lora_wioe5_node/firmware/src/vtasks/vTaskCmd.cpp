/**
 * @file    vTaskCmd.cpp
 * @brief   Runtime command task implementation
 *
 * Lightweight command handler for normal operation mode.
 * Only runs when NOT in config/settings mode.
 */

#include "vTaskCmd.hpp"
#include "define.h"
#include "CUart.hpp"
#include "CDebug.hpp"
#include <cstring>
#include <cctype>

/*===========================================================================*/
/*                          Configuration                                    */
/*===========================================================================*/

#define CMD_TASK_STACK_SIZE     256     /* Stack size in words (smaller than settings) */
#define CMD_TASK_PRIORITY       1       /* Low priority */
#define CMD_BUFFER_SIZE         64      /* Small buffer - only simple commands */

/*===========================================================================*/
/*                          Static Allocation                                */
/*===========================================================================*/

static StaticTask_t s_cmdTaskTCB;
static StackType_t s_cmdTaskStack[CMD_TASK_STACK_SIZE];
static TaskHandle_t s_cmdTaskHandle = nullptr;
static CUart* s_pUart = nullptr;
static char s_cmdBuffer[CMD_BUFFER_SIZE];

/*===========================================================================*/
/*                          Helper Functions                                 */
/*===========================================================================*/

static int strnicmp_local(const char* s1, const char* s2, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        int c1 = tolower((unsigned char)s1[i]);
        int c2 = tolower((unsigned char)s2[i]);
        if (c1 != c2) {
            return c1 - c2;
        }
        if (c1 == '\0') {
            return 0;
        }
    }
    return 0;
}

/*===========================================================================*/
/*                          UART Read Line                                   */
/*===========================================================================*/

static size_t uartReadLine(char* pBuffer, size_t maxLen)
{
    if (pBuffer == nullptr || maxLen < 2 || s_pUart == nullptr) {
        return 0;
    }

    size_t idx = 0;
    uint8_t ch;

    while (idx < maxLen - 1) {
        if (s_pUart->receive(&ch, 1, 100) != ERR_OK) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        /* End of line */
        if (ch == '\r' || ch == '\n') {
            if (idx > 0) {
                break;
            }
            continue;
        }

        /* Backspace */
        if (ch == 0x08 || ch == 0x7F) {
            if (idx > 0) {
                idx--;
            }
            continue;
        }

        /* Printable ASCII */
        if (ch >= 0x20 && ch < 0x7F) {
            pBuffer[idx++] = (char)ch;
        }
    }

    pBuffer[idx] = '\0';
    return idx;
}

/*===========================================================================*/
/*                          Command Handlers                                 */
/*===========================================================================*/

static void handleReboot()
{
    s_pUart->print("REBOOTING...\r\n");
    vTaskDelay(pdMS_TO_TICKS(100));
    NVIC_SystemReset();
}

static void handleStatus()
{
    s_pUart->print("OK:RUNNING\r\n");
}

/*===========================================================================*/
/*                          Command Processing                               */
/*===========================================================================*/

static void processCommand(char* pCmd)
{
    /* Skip leading whitespace */
    while (*pCmd == ' ' || *pCmd == '\t') {
        pCmd++;
    }

    if (*pCmd == '\0') {
        return;
    }

    /* REBOOT command */
    if (strnicmp_local(pCmd, "REBOOT", 6) == 0 &&
        (pCmd[6] == '\0' || pCmd[6] == ' ' || pCmd[6] == '\r' || pCmd[6] == '\n')) {
        handleReboot();
        return;
    }

    /* STATUS command */
    if (strnicmp_local(pCmd, "STATUS", 6) == 0 &&
        (pCmd[6] == '\0' || pCmd[6] == ' ' || pCmd[6] == '\r' || pCmd[6] == '\n')) {
        handleStatus();
        return;
    }

    /* Unknown - just ignore in normal mode (debug output goes to same UART) */
}

/*===========================================================================*/
/*                          Task Implementation                              */
/*===========================================================================*/

static void vTaskCmd_Function(void* pvParameters)
{
    (void)pvParameters;

    DBG_PRINT("CMD task started\r\n");

    for (;;) {
        size_t len = uartReadLine(s_cmdBuffer, CMD_BUFFER_SIZE);
        if (len > 0) {
            processCommand(s_cmdBuffer);
        }
    }
}

/*===========================================================================*/
/*                          Public Functions                                 */
/*===========================================================================*/

TaskHandle_t vTaskCmd_Create(CUart* pUart)
{
    if (s_cmdTaskHandle != nullptr) {
        return s_cmdTaskHandle;
    }

    if (pUart == nullptr) {
        return nullptr;
    }

    s_pUart = pUart;

    s_cmdTaskHandle = xTaskCreateStatic(
        vTaskCmd_Function,
        "Cmd",
        CMD_TASK_STACK_SIZE,
        nullptr,
        CMD_TASK_PRIORITY,
        s_cmdTaskStack,
        &s_cmdTaskTCB
    );

    return s_cmdTaskHandle;
}

TaskHandle_t vTaskCmd_GetHandle()
{
    return s_cmdTaskHandle;
}
