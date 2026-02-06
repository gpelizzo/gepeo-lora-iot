#include "vtask_cdc.h"
#include "libs/drivers/cdc/CCdc.hpp"
#include "libs/utils/debug/debug_config.h"
#include <string.h>

// Command buffer
static char s_cmdBuffer[CMD_BUFFER_SIZE];

// Process a complete command line
static void processCommand(char* pCmd) {
    // Skip leading whitespace
    while (*pCmd == ' ' || *pCmd == '\t') {
        pCmd++;
    }

    // Empty command
    if (*pCmd == '\0') {
        return;
    }

    // REBOOT command
    if (strncasecmp(pCmd, "REBOOT", 6) == 0 &&
        (pCmd[6] == '\0' || pCmd[6] == ' ' || pCmd[6] == '\r' || pCmd[6] == '\n')) {
        CCdc::reboot();
        return;
    }

    // Unknown command
    CCdc::printf("ERROR:UNKNOWN_CMD\r\n");
}

void vTaskCdc(void* pvParameters) {
    (void)pvParameters;

    DEBUG_PRINTF("CDC task started, ready for commands\r\n");

    // Main loop - read and process command lines
    while (true) {
        // Read a complete line (until \r or \n)
        size_t l_len = CCdc::readLine(s_cmdBuffer, CMD_BUFFER_SIZE - 1, portMAX_DELAY);
        if (l_len > 0) {
            s_cmdBuffer[l_len] = '\0';
            processCommand(s_cmdBuffer);
        }
    }
}
