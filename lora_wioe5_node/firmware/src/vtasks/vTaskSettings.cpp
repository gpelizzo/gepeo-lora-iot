/**
 * @file    vTaskSettings.cpp
 * @brief   Settings configuration task implementation
 */

#include "vTaskSettings.hpp"
#include "define.h"
#include "CUart.hpp"
#include "CSettings.hpp"
#include <cstring>
#include <cctype>

/*===========================================================================*/
/*                          Helper Functions                                 */
/*===========================================================================*/

/**
 * @brief Case-insensitive string comparison (strnicmp equivalent)
 */
static int strnicmp(const char* s1, const char* s2, size_t n)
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
/*                          Static Allocation                                */
/*===========================================================================*/

#define SETTINGS_TASK_STACK_SIZE    512     /* Stack size in words */
#define SETTINGS_TASK_PRIORITY      2       /* Medium priority */
#define CMD_BUFFER_SIZE             512     /* Command/JSON buffer */

/* Static task memory */
static StaticTask_t s_settingsTaskTCB;
static StackType_t s_settingsTaskStack[SETTINGS_TASK_STACK_SIZE];

/* Task handle */
static TaskHandle_t s_settingsTaskHandle = nullptr;

/* UART reference */
static CUart* s_pUart = nullptr;

/* Command buffer */
static char s_cmdBuffer[CMD_BUFFER_SIZE];

/*===========================================================================*/
/*                          UART Read Line                                   */
/*===========================================================================*/

/**
 * @brief Read a line from UART (blocking until \r or \n)
 * @param pBuffer Output buffer
 * @param maxLen Maximum buffer size
 * @return Number of characters read (excluding terminator)
 * @note Echo is disabled for tool compatibility (like Bridge CDC)
 */
static size_t uartReadLine(char* pBuffer, size_t maxLen)
{
    if (pBuffer == nullptr || maxLen < 2 || s_pUart == nullptr) {
        return 0;
    }

    size_t idx = 0;
    uint8_t ch;

    while (idx < maxLen - 1) {
        /* Read one byte with timeout */
        if (s_pUart->receive(&ch, 1, 100) != ERR_OK) {
            /* Timeout - yield to other tasks */
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        /* End of line */
        if (ch == '\r' || ch == '\n') {
            if (idx > 0) {
                break;  /* Got data, stop */
            }
            continue;   /* Skip leading CR/LF */
        }

        /* Backspace handling (no echo) */
        if (ch == 0x08 || ch == 0x7F) {
            if (idx > 0) {
                idx--;
            }
            continue;
        }

        /* Only accept printable ASCII (no echo for tool compatibility) */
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

static void handleGet()
{
    CSettings& settings = CSettings::getInstance();
    size_t len = settings.exportJson(s_cmdBuffer, CMD_BUFFER_SIZE);

    if (len > 0) {
        s_pUart->print(s_cmdBuffer);
        s_pUart->print("\r\n");
    } else {
        s_pUart->print("ERROR:EXPORT_FAILED\r\n");
    }
}

static void handleSet(const char* pJson)
{
    if (pJson == nullptr || *pJson == '\0') {
        s_pUart->print("ERROR:NO_DATA\r\n");
        return;
    }

    CSettings& settings = CSettings::getInstance();

    /* Import JSON (only updates fields present in JSON) */
    if (!settings.importJson(pJson)) {
        s_pUart->print("ERROR:PARSE_FAILED\r\n");
        return;
    }

    /* Save to flash */
    if (settings.save()) {
        s_pUart->print("OK\r\n");
    } else {
        s_pUart->print("ERROR:SAVE_FAILED\r\n");
    }
}

static void handleDefaults()
{
    CSettings& settings = CSettings::getInstance();

    /* Reset to defaults */
    settings.resetToDefaults();

    /* Save to flash */
    if (settings.save()) {
        s_pUart->print("OK\r\n");
    } else {
        s_pUart->print("ERROR:SAVE_FAILED\r\n");
    }
}

static void handleReboot()
{
    s_pUart->print("REBOOTING...\r\n");
    vTaskDelay(pdMS_TO_TICKS(100));  /* Let message transmit */
    NVIC_SystemReset();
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

    /* Empty command */
    if (*pCmd == '\0') {
        return;
    }

    /* GET command */
    if (strnicmp(pCmd, "GET", 3) == 0 &&
        (pCmd[3] == '\0' || pCmd[3] == ' ' || pCmd[3] == '\r' || pCmd[3] == '\n')) {
        handleGet();
        return;
    }

    /* SET command (SET <json>) */
    if (strnicmp(pCmd, "SET ", 4) == 0) {
        handleSet(pCmd + 4);
        return;
    }

    /* DEFAULTS command */
    if (strnicmp(pCmd, "DEFAULTS", 8) == 0 &&
        (pCmd[8] == '\0' || pCmd[8] == ' ' || pCmd[8] == '\r' || pCmd[8] == '\n')) {
        handleDefaults();
        return;
    }

    /* REBOOT command */
    if (strnicmp(pCmd, "REBOOT", 6) == 0 &&
        (pCmd[6] == '\0' || pCmd[6] == ' ' || pCmd[6] == '\r' || pCmd[6] == '\n')) {
        handleReboot();
        return;
    }

    /* Unknown command */
    s_pUart->print("ERROR:UNKNOWN_CMD\r\n");
}

/*===========================================================================*/
/*                          Task Implementation                              */
/*===========================================================================*/

static void vTaskSettings_Function(void* pvParameters)
{
    (void)pvParameters;

    /* No banner - tool expects clean protocol (like Bridge CDC) */
    /* Banner already printed in main.cpp via DBG_PRINT */

    /* Main loop - read and process command lines */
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

TaskHandle_t vTaskSettings_Create(CUart* pUart)
{
    if (s_settingsTaskHandle != nullptr) {
        /* Task already created */
        return s_settingsTaskHandle;
    }

    if (pUart == nullptr) {
        return nullptr;
    }

    s_pUart = pUart;

    /* Create task with static allocation */
    s_settingsTaskHandle = xTaskCreateStatic(
        vTaskSettings_Function,         /* Task function */
        "Settings",                     /* Task name */
        SETTINGS_TASK_STACK_SIZE,       /* Stack size (words) */
        nullptr,                        /* Parameters */
        SETTINGS_TASK_PRIORITY,         /* Priority */
        s_settingsTaskStack,            /* Stack buffer */
        &s_settingsTaskTCB              /* TCB buffer */
    );

    return s_settingsTaskHandle;
}

TaskHandle_t vTaskSettings_GetHandle()
{
    return s_settingsTaskHandle;
}
