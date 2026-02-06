#include "vtask_settings.h"
#include "config.h"
#include "shared_resources.h"
#include "libs/drivers/cdc/CCdc.hpp"
#include "libs/storage/settings/CAppSettings.h"
#include "libs/drivers/atecc608/CATECC608.h"
#include "libs/utils/debug/debug_config.h"
#include "hardware/gpio.h"
#include <string.h>
#include <stdio.h>

// PSK slot in ATECC608
#define PSK_SLOT 10
#define PSK_SIZE 16
#define PSK_HEX_SIZE 32

// Helper: Convert hex char to nibble (0-15, or -1 on error)
static int8_t hexCharToNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Helper: Convert hex string to binary (returns true on success)
static bool hexToBinary(const char* pHex, size_t hexLen, uint8_t* pBin, size_t binSize) {
    if (hexLen != binSize * 2) return false;

    for (size_t i = 0; i < binSize; i++) {
        int8_t l_high = hexCharToNibble(pHex[i * 2]);
        int8_t l_low = hexCharToNibble(pHex[i * 2 + 1]);
        if (l_high < 0 || l_low < 0) return false;
        pBin[i] = (l_high << 4) | l_low;
    }
    return true;
}

// Helper: Find string value in JSON (returns pointer to start, sets length)
static const char* jsonFindString(const char* pJson, const char* pKey, size_t* pLen) {
    char l_searchKey[64];
    snprintf(l_searchKey, sizeof(l_searchKey), "\"%s\":\"", pKey);

    const char* l_pStart = strstr(pJson, l_searchKey);
    if (l_pStart == nullptr) return nullptr;

    l_pStart += strlen(l_searchKey);
    const char* l_pEnd = strchr(l_pStart, '"');
    if (l_pEnd == nullptr) return nullptr;

    *pLen = l_pEnd - l_pStart;
    return l_pStart;
}

// Command/JSON buffer (size from config.h)
static char s_cmdBuffer[SETTINGS_CMD_BUFFER_SIZE];

// Handle GET command - export settings as JSON
static void handleGet(CAppSettings* pSettings) {
    if (pSettings == nullptr) {
        CCdc::printf("ERROR:NO_SETTINGS\r\n");
        return;
    }

    size_t l_len = pSettings->exportJson(s_cmdBuffer, SETTINGS_CMD_BUFFER_SIZE);
    if (l_len > 0) {
        CCdc::write((const uint8_t*)s_cmdBuffer, l_len);
        CCdc::printf("\r\n");
    } else {
        CCdc::printf("ERROR:EXPORT_FAILED\r\n");
    }
}

// Handle SET command - import settings from JSON
// pJson points to the JSON part after "SET "
static void handleSet(CAppSettings* pSettings, const char* pJson) {
    DEBUG_PRINTF("[SET] handleSet called\r\n");

    if (pSettings == nullptr) {
        DEBUG_PRINTF("[SET] ERROR: pSettings is null\r\n");
        CCdc::printf("ERROR:NO_SETTINGS\r\n");
        return;
    }

    if (pJson == nullptr || *pJson == '\0') {
        DEBUG_PRINTF("[SET] ERROR: pJson is null or empty\r\n");
        CCdc::printf("ERROR:NO_DATA\r\n");
        return;
    }

    DEBUG_PRINTF("[SET] JSON: %.64s%s\r\n", pJson, strlen(pJson) > 64 ? "..." : "");

    // Check for PSK in JSON and write to ATECC608
    size_t l_pskLen = 0;
    const char* l_pPskHex = jsonFindString(pJson, "psk", &l_pskLen);
    DEBUG_PRINTF("[SET] PSK field: %s (len=%d)\r\n", l_pPskHex ? "found" : "not found", (int)l_pskLen);

    if (l_pPskHex != nullptr) {
        // Accept exactly 32 hex chars (16 bytes for AES-128)
        if (l_pskLen != PSK_HEX_SIZE) {
            DEBUG_PRINTF("[SET] ERROR: PSK length %d (expected %d)\r\n", (int)l_pskLen, PSK_HEX_SIZE);
            CCdc::printf("ERROR:PSK_LENGTH (got %d, expected %d)\r\n", (int)l_pskLen, PSK_HEX_SIZE);
            return;
        }

        // Convert 32 hex chars to 16 bytes (AES-128)
        uint8_t l_psk[PSK_SIZE];
        if (!hexToBinary(l_pPskHex, PSK_HEX_SIZE, l_psk, PSK_SIZE)) {
            DEBUG_PRINTF("[SET] ERROR: hex conversion failed\r\n");
            CCdc::printf("ERROR:PSK_INVALID_HEX\r\n");
            return;
        }
        DEBUG_PRINTF("[SET] PSK hex converted OK\r\n");

        // Write to ATECC608 slot 10
        if (g_pAtecc == nullptr) {
            DEBUG_PRINTF("[SET] ERROR: g_pAtecc is null\r\n");
            CCdc::printf("ERROR:ATECC_NOT_READY\r\n");
            return;
        }
        if (!g_pAtecc->isInitialized()) {
            DEBUG_PRINTF("[SET] ERROR: ATECC not initialized\r\n");
            CCdc::printf("ERROR:ATECC_NOT_READY\r\n");
            return;
        }
        DEBUG_PRINTF("[SET] ATECC ready, writing to slot %d...\r\n", PSK_SLOT);

        if (xSemaphoreTake(g_mutexI2c, pdMS_TO_TICKS(5000)) == pdTRUE) {
            // Check if provisioning is needed (config zone not locked)
            if (!g_pAtecc->isConfigLocked()) {
                DEBUG_PRINTF("[SET] Config zone not locked - provisioning first...\r\n");
                ATECC608_Status l_provStatus = g_pAtecc->provisionSlot10ForAes();
                if (l_provStatus != ATECC_OK) {
                    xSemaphoreGive(g_mutexI2c);
                    DEBUG_PRINTF("[SET] ERROR: Provisioning failed (%d)\r\n", l_provStatus);
                    CCdc::printf("ERROR:PROVISION_FAILED (%d)\r\n", l_provStatus);
                    return;
                }
                DEBUG_PRINTF("[SET] Provisioning OK, now writing PSK...\r\n");
            }

            // Write PSK to slot 10
            ATECC608_Status l_status = g_pAtecc->writeAesKey(PSK_SLOT, l_psk);
            DEBUG_PRINTF("[SET] writeAesKey returned %d\r\n", l_status);
            if (l_status != ATECC_OK) {
                xSemaphoreGive(g_mutexI2c);
                CCdc::printf("ERROR:PSK_WRITE_FAILED (%d)\r\n", l_status);
                return;
            }
            DEBUG_PRINTF("[SET] PSK written to ATECC608 slot %d OK\r\n", PSK_SLOT);

            // Lock DATA ZONE if not already locked (REQUIRED for AES operations!)
            // Note: This locks the entire data zone, not just slot 10
            if (!g_pAtecc->isDataLocked()) {
                DEBUG_PRINTF("[SET] Locking DATA ZONE for AES...\r\n");
                l_status = g_pAtecc->lockDataZone();
                if (l_status != ATECC_OK) {
                    xSemaphoreGive(g_mutexI2c);
                    DEBUG_PRINTF("[SET] ERROR: Data zone lock failed (%d)\r\n", l_status);
                    CCdc::printf("ERROR:DATAZONE_LOCK_FAILED (%d)\r\n", l_status);
                    return;
                }
                DEBUG_PRINTF("[SET] DATA ZONE LOCKED - AES operations enabled!\r\n");
            } else {
                DEBUG_PRINTF("[SET] Data zone already locked\r\n");
            }
            xSemaphoreGive(g_mutexI2c);
        } else {
            DEBUG_PRINTF("[SET] ERROR: mutex timeout\r\n");
            CCdc::printf("ERROR:MUTEX_TIMEOUT\r\n");
            return;
        }
    }

    // Check if JSON only contains PSK (no other settings fields)
    // Count JSON fields by counting "\":" patterns
    int l_fieldCount = 0;
    const char* l_p = pJson;
    while ((l_p = strstr(l_p, "\":")) != nullptr) {
        l_fieldCount++;
        l_p += 2;
    }

    // If PSK was the only field, skip EEPROM operations entirely
    if (l_pPskHex != nullptr && l_fieldCount <= 1) {
        DEBUG_PRINTF("[SET] PSK-only JSON, no EEPROM save needed\r\n");
        CCdc::printf("OK\r\n");
        return;
    }

    // Import JSON (only updates fields present in JSON)
    bool l_importOk = pSettings->importJson(pJson);
    DEBUG_PRINTF("[SET] importJson returned %d\r\n", l_importOk);

    if (!l_importOk) {
        CCdc::printf("ERROR:PARSE_FAILED\r\n");
        return;
    }

    // Save to EEPROM (with I2C mutex)
    DEBUG_PRINTF("[SET] Saving to EEPROM...\r\n");
    bool l_saved = false;
    if (g_mutexI2c == nullptr) {
        DEBUG_PRINTF("[SET] ERROR: g_mutexI2c is null\r\n");
        CCdc::printf("ERROR:NO_MUTEX\r\n");
        return;
    }

    if (xSemaphoreTake(g_mutexI2c, pdMS_TO_TICKS(1000)) == pdTRUE) {
        l_saved = pSettings->save();
        xSemaphoreGive(g_mutexI2c);
    } else {
        DEBUG_PRINTF("[SET] ERROR: EEPROM mutex timeout\r\n");
        CCdc::printf("ERROR:MUTEX_TIMEOUT\r\n");
        return;
    }

    DEBUG_PRINTF("[SET] save returned %d\r\n", l_saved);
    if (l_saved) {
        CCdc::printf("OK\r\n");
    } else {
        CCdc::printf("ERROR:SAVE_FAILED\r\n");
    }
}

// Process a complete command line
static void processCommand(CAppSettings* pSettings, char* pCmd) {
    // Skip leading whitespace
    while (*pCmd == ' ' || *pCmd == '\t') {
        pCmd++;
    }

    // Empty command
    if (*pCmd == '\0') {
        return;
    }

    // GET command
    if (strncasecmp(pCmd, "GET", 3) == 0 &&
        (pCmd[3] == '\0' || pCmd[3] == ' ' || pCmd[3] == '\r' || pCmd[3] == '\n')) {
        handleGet(pSettings);
        return;
    }

    // SET command (SET <json>)
    if (strncasecmp(pCmd, "SET ", 4) == 0) {
        handleSet(pSettings, pCmd + 4);
        return;
    }

    // REBOOT command
    if (strncasecmp(pCmd, "REBOOT", 6) == 0 &&
        (pCmd[6] == '\0' || pCmd[6] == ' ' || pCmd[6] == '\r' || pCmd[6] == '\n')) {
        CCdc::reboot();
        return;
    }

    // LOCK_DATA command - Lock data zone to enable AES (use with existing PSK)
    if (strncasecmp(pCmd, "LOCK_DATA", 9) == 0 &&
        (pCmd[9] == '\0' || pCmd[9] == ' ' || pCmd[9] == '\r' || pCmd[9] == '\n')) {
        DEBUG_PRINTF("[LOCK_DATA] Command received\r\n");
        if (g_pAtecc == nullptr) {
            DEBUG_PRINTF("[LOCK_DATA] g_pAtecc is NULL\r\n");
            CCdc::printf("ERROR:ATECC_NULL\r\n");
            return;
        }
        if (!g_pAtecc->isInitialized()) {
            DEBUG_PRINTF("[LOCK_DATA] ATECC not initialized\r\n");
            CCdc::printf("ERROR:ATECC_NOT_INIT\r\n");
            return;
        }
        DEBUG_PRINTF("[LOCK_DATA] Taking mutex...\r\n");
        if (xSemaphoreTake(g_mutexI2c, pdMS_TO_TICKS(5000)) == pdTRUE) {
            DEBUG_PRINTF("[LOCK_DATA] Mutex acquired, checking lock state...\r\n");
            if (g_pAtecc->isDataLocked()) {
                xSemaphoreGive(g_mutexI2c);
                DEBUG_PRINTF("[LOCK_DATA] Already locked\r\n");
                CCdc::printf("OK:ALREADY_LOCKED\r\n");
                return;
            }
            DEBUG_PRINTF("[LOCK_DATA] Calling lockDataZone()...\r\n");
            ATECC608_Status l_status = g_pAtecc->lockDataZone();
            xSemaphoreGive(g_mutexI2c);
            DEBUG_PRINTF("[LOCK_DATA] lockDataZone returned %d\r\n", l_status);
            if (l_status == ATECC_OK) {
                CCdc::printf("OK:DATA_ZONE_LOCKED\r\n");
            } else {
                CCdc::printf("ERROR:LOCK_FAILED (%d)\r\n", l_status);
            }
        } else {
            DEBUG_PRINTF("[LOCK_DATA] Mutex timeout\r\n");
            CCdc::printf("ERROR:MUTEX_TIMEOUT\r\n");
        }
        return;
    }

    // ESP_FLASH command - Put ESP32 in firmware download mode
    if (strncasecmp(pCmd, "ESP_FLASH", 9) == 0 &&
        (pCmd[9] == '\0' || pCmd[9] == ' ' || pCmd[9] == '\r' || pCmd[9] == '\n')) {
        DEBUG_PRINTF("[ESP_FLASH] Entering ESP32 bootloader mode\r\n");

        // 1. Set IO0 LOW (download mode)
        gpio_init(PIN_ESP32_IO0);
        gpio_set_dir(PIN_ESP32_IO0, GPIO_OUT);
        gpio_put(PIN_ESP32_IO0, 0);

        // 2. Power ON (P-MOSFET: LOW = ON)
        gpio_init(PIN_ESP32_PWR);
        gpio_set_dir(PIN_ESP32_PWR, GPIO_OUT);
        gpio_put(PIN_ESP32_PWR, 0);

        // 3. Wait for power stabilization
        vTaskDelay(pdMS_TO_TICKS(100));

        // 4. Reset ESP32 (pulse EN: LOW then HIGH)
        gpio_init(PIN_ESP32_EN);
        gpio_set_dir(PIN_ESP32_EN, GPIO_OUT);
        gpio_put(PIN_ESP32_EN, 0);  // Reset
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_put(PIN_ESP32_EN, 1);  // Boot with IO0=LOW -> bootloader

        CCdc::printf("OK:ESP32_BOOTLOADER\r\n");
        CCdc::printf("Flash via UART0 (GPIO0/1) 115200bps\r\n");
        return;
    }

    // Unknown command
    CCdc::printf("ERROR:UNKNOWN_CMD\r\n");
}

void vTaskSettings(void* pvParameters) {
    CAppSettings* l_pSettings = static_cast<CAppSettings*>(pvParameters);

    DEBUG_PRINTF("Settings task started, ready for commands\r\n");

    // Main loop - read and process command lines
    while (true) {
        // Read a complete line (until \r or \n)
        size_t l_len = CCdc::readLine(s_cmdBuffer, SETTINGS_CMD_BUFFER_SIZE - 1, portMAX_DELAY);
        if (l_len > 0) {
            s_cmdBuffer[l_len] = '\0';
            processCommand(l_pSettings, s_cmdBuffer);
        }
    }
}
