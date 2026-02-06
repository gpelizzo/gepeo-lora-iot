/**
 * @file vtask_net.cpp
 * @brief Network task - WiFi + HTTP auth + WebSocket communication
 */

#include "vtask_net.h"

#if HARDWARE_TYPE == 1

#include "config.h"
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "libs/drivers/esp32/CESP32.h"
#include "libs/drivers/spi/CSPI.h"
#include "libs/drivers/i2c/CI2C.h"
#include "libs/services/http_client/CHttpClient.h"
#include "libs/services/api_payload/CApiPayload.h"
#include "libs/storage/settings/CAppSettings.h"
#include "libs/utils/debug/debug_config.h"
#include "libs/services/led_diagnostic/CLedDiagnostic.h"
#include "vtask_rf.h"
#include "vtask_htu21d.h"
#include "vtask_led.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// =============================================================================
// JSON Parsing Helpers
// =============================================================================

/**
 * @brief Extract string value from JSON
 * @param pJson JSON string
 * @param pKey Key to find (without quotes)
 * @param pOut Output buffer
 * @param maxLen Max output length
 * @return true if found
 */
static bool extractJsonString(const char* pJson, const char* pKey, char* pOut, size_t maxLen) {
    if (pJson == nullptr || pKey == nullptr || pOut == nullptr || maxLen == 0) {
        return false;
    }

    // Build key pattern: "key"
    char l_keyPattern[32];
    int l_patLen = snprintf(l_keyPattern, sizeof(l_keyPattern), "\"%s\"", pKey);
    if (l_patLen <= 0 || l_patLen >= (int)sizeof(l_keyPattern)) {
        return false;
    }

    const char* l_pKeyPos = strstr(pJson, l_keyPattern);
    if (l_pKeyPos == nullptr) {
        return false;
    }

    // Find colon after key
    const char* l_pColon = strchr(l_pKeyPos + l_patLen, ':');
    if (l_pColon == nullptr) {
        return false;
    }

    // Skip whitespace
    const char* l_pStart = l_pColon + 1;
    while (*l_pStart == ' ' || *l_pStart == '\t') {
        l_pStart++;
    }

    // Must be a quoted string
    if (*l_pStart != '"') {
        return false;
    }
    l_pStart++;

    // Find closing quote
    const char* l_pEnd = strchr(l_pStart, '"');
    if (l_pEnd == nullptr) {
        return false;
    }

    // Copy value
    size_t l_len = l_pEnd - l_pStart;
    if (l_len >= maxLen) {
        l_len = maxLen - 1;
    }

    memcpy(pOut, l_pStart, l_len);
    pOut[l_len] = '\0';
    return true;
}

/**
 * @brief Extract integer array from JSON (for "params":[1,2,3])
 * @param pJson JSON string
 * @param pKey Key to find (e.g., "params")
 * @param pOut Output buffer
 * @param maxLen Max output length
 * @return Number of elements extracted (0 if not found)
 */
static uint8_t extractJsonIntArray(const char* pJson, const char* pKey, uint8_t* pOut, uint8_t maxLen) {
    if (pJson == nullptr || pKey == nullptr || pOut == nullptr || maxLen == 0) {
        return 0;
    }

    // Build key pattern: "key"
    char l_keyPattern[32];
    int l_patLen = snprintf(l_keyPattern, sizeof(l_keyPattern), "\"%s\"", pKey);
    if (l_patLen <= 0 || l_patLen >= (int)sizeof(l_keyPattern)) {
        return 0;
    }

    const char* l_pKeyPos = strstr(pJson, l_keyPattern);
    if (l_pKeyPos == nullptr) {
        return 0;
    }

    // Find '[' after key
    const char* l_pStart = strchr(l_pKeyPos + l_patLen, '[');
    if (l_pStart == nullptr) {
        return 0;
    }
    l_pStart++;

    // Parse array elements
    uint8_t l_count = 0;
    const char* l_pCur = l_pStart;

    while (l_count < maxLen) {
        // Skip whitespace
        while (*l_pCur == ' ' || *l_pCur == '\t' || *l_pCur == '\n') {
            l_pCur++;
        }

        // Check for end of array
        if (*l_pCur == ']' || *l_pCur == '\0') {
            break;
        }

        // Parse number
        char* l_pEnd = nullptr;
        long l_val = strtol(l_pCur, &l_pEnd, 10);
        if (l_pEnd == l_pCur) {
            break;  // No number found
        }

        pOut[l_count++] = (uint8_t)l_val;
        l_pCur = l_pEnd;

        // Skip comma
        while (*l_pCur == ' ' || *l_pCur == '\t' || *l_pCur == '\n') {
            l_pCur++;
        }
        if (*l_pCur == ',') {
            l_pCur++;
        }
    }

    return l_count;
}

/**
 * @brief Parse server command from JSON
 * @param pJson JSON string
 * @param pCmd Output command structure
 * @return true if valid command
 *
 * JSON format: {"cmdId":"xxx", "target":"XX", "params":[msg_id, data...]}
 * - params[0] = msg_id (command type)
 * - params[1+] = command-specific data
 */
static bool parseServerCommand(const char* pJson, NetRxCmd_t* pCmd) {
    if (pJson == nullptr || pCmd == nullptr) {
        return false;
    }

    memset(pCmd, 0, sizeof(NetRxCmd_t));

    // cmdId is required (for ACK correlation)
    if (!extractJsonString(pJson, "cmdId", pCmd->cmdId, sizeof(pCmd->cmdId))) {
        return false;
    }

    // target (hex address string): "00"=bridge, "XX"=slave
    char l_target[8] = "00";
    extractJsonString(pJson, "target", l_target, sizeof(l_target));
    pCmd->targetAddr = (uint8_t)strtoul(l_target, nullptr, 16);

    // params: [msg_id, data...] - forwarded as RF payload
    pCmd->paramsLen = extractJsonIntArray(pJson, "params", pCmd->params, sizeof(pCmd->params));

    // params[0] must be present (msg_id)
    if (pCmd->paramsLen == 0) {
        DEBUG_PRINTF("[WS] ERROR: params empty (need msg_id)\r\n");
        return false;
    }

    DEBUG_PRINTF("[WS] Parsed: target=0x%02X msg_id=0x%02X len=%d\r\n",
                pCmd->targetAddr, pCmd->params[0], pCmd->paramsLen);

    return true;
}

// =============================================================================
// Static Variables
// =============================================================================
static CESP32* s_pEsp32 = nullptr;
static CHttpClient* s_pHttpClient = nullptr;
static CAppSettings* s_pSettings = nullptr;
static bool s_reconnectRequested = false;
static bool s_authRequested = false;
static bool s_authInProgress = false;
static uint32_t s_authStartTime = 0;
static bool s_wifiConnecting = false;
static uint32_t s_wifiConnectStartTime = 0;
static uint8_t s_wifiRetryCount = 0;
static uint32_t s_wifiLastFailTime = 0;

// WebSocket state
static bool s_wsConnectRequested = false;
static bool s_wsConnecting = false;
static bool s_wsConnected = false;
static uint32_t s_wsConnectStartTime = 0;
static uint8_t s_wsRetryCount = 0;
static uint32_t s_wsLastFailTime = 0;

// Dependencies for deferred task creation
static CSPI* s_pSpi = nullptr;
static CI2C* s_pI2c = nullptr;
static bool s_dependentTasksStarted = false;

// Queues (static allocation for vtask_net API)
static QueueHandle_t s_txQueue = nullptr;
static QueueHandle_t s_rxQueue = nullptr;
static StaticQueue_t s_txQueueBuffer;
static StaticQueue_t s_rxQueueBuffer;
static uint8_t s_txQueueStorage[NET_TX_QUEUE_SIZE * sizeof(NetTxMsg_t)];
static uint8_t s_rxQueueStorage[NET_RX_QUEUE_SIZE * sizeof(NetRxCmd_t)];

// =============================================================================
// LED Pattern Helper
// =============================================================================
static void setLedPattern(const LedPattern* pPattern, uint8_t priority = LED_PRIORITY_NORMAL) {
    CLedDiagnostic* l_pLed = vTaskLED_GetInstance();
    if (l_pLed != nullptr) {
        l_pLed->setPattern(pPattern, priority);
    }
}

// =============================================================================
// Deferred Task Creation
// =============================================================================
static void startDependentTasks() {
    if (s_dependentTasksStarted) {
        return;  // Already started
    }

    // Start RF task
    if (s_pSpi != nullptr && s_pSettings != nullptr) {
        vTaskRF_Init(s_pSpi, s_pSettings);
        xTaskCreate(vTaskRF, VTASK_RF_NAME, VTASK_RF_STACK_SIZE, NULL, VTASK_RF_PRIORITY, NULL);
    }

    // Start HTU21D task
    if (s_pI2c != nullptr && s_pSettings != nullptr) {
        if (vTaskHTU21D_Init(s_pI2c, s_pSettings)) {
            xTaskCreate(vTaskHTU21D, VTASK_HTU21D_NAME, VTASK_HTU21D_STACK_SIZE, NULL, VTASK_HTU21D_PRIORITY, NULL);
        }
    }

    s_dependentTasksStarted = true;
}

// =============================================================================
// WebSocket Callbacks
// =============================================================================
static void onWsConnect(bool success) {
    s_wsConnecting = false;
    s_wsConnected = success;

    if (success) {
        DEBUG_PRINTF("[WS] Connected\r\n");
        s_wsRetryCount = 0;  // Reset retry counter on success
        setLedPattern(&PATTERN_WIFI_OK, LED_PRIORITY_NORMAL);
    } else {
        s_wsRetryCount++;
        s_wsLastFailTime = xTaskGetTickCount() * portTICK_PERIOD_MS;
        DEBUG_PRINTF("[WS] Connection failed (%d/%d)\r\n", s_wsRetryCount, WS_MAX_RETRIES);

        if (s_wsRetryCount >= WS_MAX_RETRIES) {
            DEBUG_PRINTF("[WS] Max retries reached, rebooting...\r\n");
            setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
            vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
            watchdog_reboot(0, 0, 0);
        }

        s_wsConnectRequested = true;  // Will retry after delay
    }
}

static void onWsDisconnect() {
    s_wsConnected = false;
    s_wsRetryCount++;
    s_wsLastFailTime = xTaskGetTickCount() * portTICK_PERIOD_MS;
    DEBUG_PRINTF("[WS] Disconnected (%d/%d)\r\n", s_wsRetryCount, WS_MAX_RETRIES);

    if (s_wsRetryCount >= WS_MAX_RETRIES) {
        DEBUG_PRINTF("[WS] Max retries reached, rebooting...\r\n");
        setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
        vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
        watchdog_reboot(0, 0, 0);
    }

    s_wsConnectRequested = true;  // Will retry after delay
}

static void onWsMessage(const Esp32WsMessage* pMsg) {
    if (pMsg == nullptr || pMsg->dataLen == 0) {
        return;
    }
    DEBUG_PRINTF("[WS] RX: %s\r\n", pMsg->data);

    // Check if this is a command (has "cmdId" key)
    if (strstr(pMsg->data, "\"cmdId\"") != nullptr) {
        NetRxCmd_t l_cmd;
        if (parseServerCommand(pMsg->data, &l_cmd)) {
            if (xQueueSend(s_rxQueue, &l_cmd, 0) == pdTRUE) {
                DEBUG_PRINTF("[WS] CMD queued: %s target=0x%02X msg_id=0x%02X\r\n",
                            l_cmd.cmdId, l_cmd.targetAddr, l_cmd.params[0]);
            } else {
                DEBUG_PRINTF("[WS] CMD queue full\r\n");
            }
        } else {
            DEBUG_PRINTF("[WS] CMD parse failed\r\n");
        }
    }
}

// =============================================================================
// Data Sending (WebSocket only)
// =============================================================================
static void sendSensorData(const NetTxMsg_t* pMsg) {
    if (pMsg == nullptr || s_pSettings == nullptr || s_pHttpClient == nullptr) {
        return;
    }

    if (!s_wsConnected || s_pEsp32 == nullptr || !s_pEsp32->isWsConnected()) {
        DEBUG_PRINTF("[WS] Cannot send, not connected\r\n");
        return;
    }

    // Get gateway address and token
    uint8_t l_gwAddr = s_pSettings->getRfDeviceAddress();
    const char* l_pToken = s_pHttpClient->getAuthToken();

    // Build JSON payload (format compatible with PHP API)
    // {"token":"xxx","gw":"01","src":"02","rssi":-50,"snr":8,"type":"HTU21D","payload":{...}}
    char l_json[WS_JSON_BUFFER_SIZE];
    int l_len = 0;

    switch (pMsg->type) {
        case NET_MSG_TYPE_SENSOR:
            l_len = snprintf(l_json, sizeof(l_json),
                "{\"token\":\"%s\",\"gw\":\"%02X\",\"src\":\"%02X\",\"rssi\":%d,\"snr\":%d,"
                "\"type\":\"HTU21D\",\"payload\":{\"t\":%.1f,\"h\":%.1f,\"bat\":%.2f}}",
                l_pToken ? l_pToken : "",
                l_gwAddr,
                pMsg->slaveAddr,
                pMsg->rssi,
                pMsg->snr,
                pMsg->data.sensor.temperature,
                pMsg->data.sensor.humidity,
                pMsg->data.sensor.battery);
            break;

        case NET_MSG_TYPE_SENSOR_EVENT:
            l_len = snprintf(l_json, sizeof(l_json),
                "{\"token\":\"%s\",\"gw\":\"%02X\",\"src\":\"%02X\",\"rssi\":%d,\"snr\":%d,"
                "\"type\":\"SENSOR_EVENT\",\"payload\":{\"sensor\":%d,\"state\":%d}}",
                l_pToken ? l_pToken : "",
                l_gwAddr,
                pMsg->slaveAddr,
                pMsg->rssi,
                pMsg->snr,
                pMsg->data.sensor_event.sensor_id,
                pMsg->data.sensor_event.state);
            break;

        case NET_MSG_TYPE_DEV_BOOT:
            l_len = snprintf(l_json, sizeof(l_json),
                "{\"token\":\"%s\",\"gw\":\"%02X\",\"src\":\"%02X\",\"rssi\":%d,\"snr\":%d,"
                "\"type\":\"DEV_BOOT\",\"payload\":{\"battery\":%d}}",
                l_pToken ? l_pToken : "",
                l_gwAddr,
                pMsg->slaveAddr,
                pMsg->rssi,
                pMsg->snr,
                pMsg->data.dev_boot.battery_level);
            break;

        case NET_MSG_TYPE_HEARTBEAT:
            l_len = snprintf(l_json, sizeof(l_json),
                "{\"token\":\"%s\",\"gw\":\"%02X\",\"type\":\"HEARTBEAT\"}",
                l_pToken ? l_pToken : "",
                l_gwAddr);
            break;

        case NET_MSG_TYPE_ACK:
            l_len = snprintf(l_json, sizeof(l_json),
                "{\"token\":\"%s\",\"gw\":\"%02X\",\"type\":\"ACK\",\"cmdId\":\"%s\",\"status\":%d}",
                l_pToken ? l_pToken : "",
                l_gwAddr,
                pMsg->data.ack.cmdId,
                pMsg->data.ack.status);
            break;

        default:
            return;
    }

    if (l_len <= 0 || l_len >= (int)sizeof(l_json)) {
        DEBUG_PRINTF("[WS] JSON buffer overflow\r\n");
        return;
    }

    // Send via WebSocket
    if (!s_pEsp32->wsSend(l_json, (size_t)l_len)) {
        DEBUG_PRINTF("[WS] Send failed\r\n");
    }
}

// =============================================================================
// Auth Callback
// =============================================================================
static void onAuthResponse(const Esp32HttpResponse* pResponse) {
    s_authInProgress = false;

    if (pResponse == nullptr) {
        DEBUG_PRINTF("[API] ERROR: no response, rebooting...\r\n");
        setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
        vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
        watchdog_reboot(0, 0, 0);
        return;
    }

    if (pResponse->success && pResponse->statusCode == 200) {
        char l_token[HTTP_AUTH_TOKEN_MAX_LEN];
        if (CApiPayload::parseAuthToken(pResponse->body, l_token, sizeof(l_token))) {
            s_pHttpClient->setAuthToken(l_token);
            DEBUG_PRINTF("[API] Token OK\r\n");
            setLedPattern(&PATTERN_WIFI_OK, LED_PRIORITY_NORMAL);
            startDependentTasks();

            // Request WebSocket connection
            s_wsConnectRequested = true;
        } else {
            DEBUG_PRINTF("[API] ERROR: token parse failed, rebooting...\r\n");
            setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
            vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
            watchdog_reboot(0, 0, 0);
        }
    } else {
        DEBUG_PRINTF("[API] ERROR: auth failed (status=%d), rebooting...\r\n", pResponse->statusCode);
        setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
        vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
        watchdog_reboot(0, 0, 0);
    }
}

// =============================================================================
// Dependencies
// =============================================================================
void vTaskNet_SetDependencies(CSPI* pSpi, CI2C* pI2c) {
    s_pSpi = pSpi;
    s_pI2c = pI2c;
}

// =============================================================================
// Initialization
// =============================================================================
bool vTaskNet_Init(CAppSettings* pSettings) {
    if (pSettings == nullptr) {
        return false;
    }

    s_pSettings = pSettings;

    // Create ESP32 driver instance
    s_pEsp32 = new CESP32(
        UART0_PORT,
        PIN_UART0_TX,
        PIN_UART0_RX,
        PIN_ESP32_PWR,
        PIN_ESP32_EN,
        PIN_ESP32_IO0,
        UART0_BAUD_RATE
    );

    if (s_pEsp32 == nullptr || !s_pEsp32->init()) {
        delete s_pEsp32;
        s_pEsp32 = nullptr;
        return false;
    }

    // Create HTTP client instance
    s_pHttpClient = new CHttpClient(s_pEsp32);
    if (s_pHttpClient == nullptr || !s_pHttpClient->init()) {
        delete s_pHttpClient;
        s_pHttpClient = nullptr;
        delete s_pEsp32;
        s_pEsp32 = nullptr;
        return false;
    }

    // Set WebSocket callbacks
    s_pEsp32->setWsConnectCallback(onWsConnect);
    s_pEsp32->setWsDisconnectCallback(onWsDisconnect);
    s_pEsp32->setWsMessageCallback(onWsMessage);

    // Create TX queue (static allocation)
    s_txQueue = xQueueCreateStatic(
        NET_TX_QUEUE_SIZE,
        sizeof(NetTxMsg_t),
        s_txQueueStorage,
        &s_txQueueBuffer
    );
    if (s_txQueue == nullptr) {
        return false;
    }

    // Create RX queue (static allocation)
    s_rxQueue = xQueueCreateStatic(
        NET_RX_QUEUE_SIZE,
        sizeof(NetRxCmd_t),
        s_rxQueueStorage,
        &s_rxQueueBuffer
    );
    if (s_rxQueue == nullptr) {
        return false;
    }

    return true;
}

// =============================================================================
// Task Entry Point
// =============================================================================
void vTaskNet(void* pvParameters) {
    (void)pvParameters;

    if (s_pEsp32 == nullptr || s_pSettings == nullptr) {
        vTaskDelete(nullptr);
        return;
    }

    // Power on ESP32
    s_pEsp32->powerOn();

    bool l_wifiConnectionAttempted = false;
    bool l_connectionStatusShown = false;

    while (true) {
        // Update state machine
        Esp32State l_currentState = s_pEsp32->update();

        // Handle state-specific actions
        switch (l_currentState) {
            case Esp32State::READY:
                // If we were previously connected, this means we got disconnected
                if (l_connectionStatusShown) {
                    DEBUG_PRINTF("[WiFi] Disconnected, reconnecting...\r\n");
                    s_reconnectRequested = true;
                    l_connectionStatusShown = false;
                    s_authRequested = true;
                    s_authInProgress = false;
                    s_wifiRetryCount = 0;
                    if (s_pHttpClient != nullptr) {
                        s_pHttpClient->clearAuthToken();
                    }
                    // Reset WebSocket state
                    s_wsConnected = false;
                    s_wsConnecting = false;
                    s_wsConnectRequested = false;
                    setLedPattern(&PATTERN_WIFI_CONNECTING, LED_PRIORITY_NORMAL);
                }

                // Check if previous connection attempt failed
                if (s_wifiConnecting) {
                    s_wifiConnecting = false;
                    s_wifiRetryCount++;
                    s_wifiLastFailTime = xTaskGetTickCount() * portTICK_PERIOD_MS;

                    if (s_wifiRetryCount >= ESP32_WIFI_RETRY_COUNT) {
                        DEBUG_PRINTF("[WiFi] ERROR: max retries, rebooting...\r\n");
                        setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
                        vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
                        watchdog_reboot(0, 0, 0);
                    }
                }

                // Auto-connect to WiFi if credentials available
                if (!l_wifiConnectionAttempted || s_reconnectRequested) {
                    const char* l_pSsid = s_pSettings->getWifiSsid();
                    if (l_pSsid != nullptr && strlen(l_pSsid) > 0) {
                        const char* l_pPassword = s_pSettings->getWifiPassword();
                        setLedPattern(&PATTERN_WIFI_CONNECTING, LED_PRIORITY_NORMAL);
                        s_pEsp32->connectWifi(l_pSsid, l_pPassword);
                        l_wifiConnectionAttempted = true;
                        s_reconnectRequested = false;
                        s_wifiConnecting = true;
                        s_wifiConnectStartTime = xTaskGetTickCount() * portTICK_PERIOD_MS;
                    } else {
                        l_wifiConnectionAttempted = true;
                    }
                }
                // Handle retry after delay
                else if (s_wifiRetryCount > 0 && s_wifiRetryCount < ESP32_WIFI_RETRY_COUNT) {
                    uint32_t l_elapsed = (xTaskGetTickCount() * portTICK_PERIOD_MS) - s_wifiLastFailTime;
                    if (l_elapsed >= ESP32_WIFI_RETRY_DELAY_MS) {
                        s_reconnectRequested = true;
                    }
                }
                break;

            case Esp32State::CONNECTED:
                s_wifiConnecting = false;
                s_wifiRetryCount = 0;

                // Connected - log status once (IP is guaranteed to be valid in CONNECTED state)
                if (!l_connectionStatusShown) {
                    const Esp32WifiInfo* l_pInfo = s_pEsp32->getWifiInfo();
                    DEBUG_PRINTF("[WiFi] Connected IP=%s\r\n", l_pInfo->ip);
                    DEBUG_PRINTF("[API] Server %s:%d\r\n",
                        s_pSettings->getApiHost(), s_pSettings->getApiPort());
                    l_connectionStatusShown = true;

                    // Trigger authentication
                    const char* l_pUsername = s_pSettings->getApiUsername();
                    const char* l_pPassword = s_pSettings->getApiPassword();
                    if (l_pUsername != nullptr && strlen(l_pUsername) > 0 &&
                        l_pPassword != nullptr && strlen(l_pPassword) > 0) {
                        s_authRequested = true;
                    }
                }

                // Handle authentication request
                if (s_authRequested && !s_authInProgress && !s_pHttpClient->isAuthenticated()) {
                    const char* l_pHost = s_pSettings->getApiHost();
                    uint16_t l_port = s_pSettings->getApiPort();
                    const char* l_pUsername = s_pSettings->getApiUsername();
                    const char* l_pPassword = s_pSettings->getApiPassword();

                    if (s_pHttpClient->authenticate(l_pHost, l_port, l_pUsername, l_pPassword,
                                                     onAuthResponse, true)) {
                        setLedPattern(&PATTERN_WIFI_AUTH, LED_PRIORITY_NORMAL);
                        s_authInProgress = true;
                        s_authStartTime = xTaskGetTickCount() * portTICK_PERIOD_MS;
                        s_authRequested = false;
                    }
                }

                // Check auth timeout
                if (s_authInProgress && !s_pHttpClient->isAuthenticated()) {
                    uint32_t l_elapsed = (xTaskGetTickCount() * portTICK_PERIOD_MS) - s_authStartTime;
                    if (l_elapsed > WIFI_AUTH_TIMEOUT_MS) {
                        DEBUG_PRINTF("[API] ERROR: auth timeout, rebooting...\r\n");
                        setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
                        vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
                        watchdog_reboot(0, 0, 0);
                    }
                }

                // Handle WebSocket connection after authentication (with retry delay)
                if (s_wsConnectRequested && !s_wsConnecting &&
                    s_pHttpClient->isAuthenticated() && !s_pEsp32->isBusy()) {

                    // Check if we need to wait before retrying
                    uint32_t l_now = xTaskGetTickCount() * portTICK_PERIOD_MS;
                    uint32_t l_timeSinceLastFail = l_now - s_wsLastFailTime;

                    if (s_wsRetryCount == 0 || l_timeSinceLastFail >= WS_RETRY_DELAY_MS) {
                        const char* l_pHost = s_pSettings->getApiHost();
                        uint16_t l_port = s_pSettings->getApiPort();

                        DEBUG_PRINTF("[WS] Connecting to %s:%d/ws\r\n", l_pHost, l_port);
                        if (s_pEsp32->wsConnect(l_pHost, l_port, "/ws")) {
                            s_wsConnecting = true;
                            s_wsConnectStartTime = l_now;
                            s_wsConnectRequested = false;
                            setLedPattern(&PATTERN_WIFI_AUTH, LED_PRIORITY_NORMAL);
                        } else {
                            DEBUG_PRINTF("[WS] Failed to start connection\r\n");
                            // Will be handled as connection failure
                            onWsConnect(false);
                        }
                    }
                }

                // Check WebSocket connection timeout
                if (s_wsConnecting) {
                    uint32_t l_elapsed = (xTaskGetTickCount() * portTICK_PERIOD_MS) - s_wsConnectStartTime;
                    if (l_elapsed > WS_CONNECT_TIMEOUT_MS) {
                        DEBUG_PRINTF("[WS] Connection timeout\r\n");
                        s_wsConnecting = false;
                        onWsConnect(false);  // Trigger retry logic
                    }
                }

                // Process TX queue - send sensor data (only if WebSocket connected)
                if (s_wsConnected && !s_pEsp32->isBusy()) {
                    NetTxMsg_t l_msg;
                    if (xQueueReceive(s_txQueue, &l_msg, 0) == pdTRUE) {
                        sendSensorData(&l_msg);
                    }
                }

                if (s_pHttpClient != nullptr) {
                    s_pHttpClient->update();
                }
                break;

            case Esp32State::ERROR_STATE:
                DEBUG_PRINTF("[WiFi] ERROR: resetting...\r\n");
                vTaskDelay(pdMS_TO_TICKS(ESP32_RESET_DELAY_MS));
                s_pEsp32->reset();
                l_wifiConnectionAttempted = false;
                l_connectionStatusShown = false;
                break;

            default:
                if (s_pHttpClient != nullptr) {
                    s_pHttpClient->update();
                }
                break;
        }

        // Check WiFi connection timeout
        if (s_wifiConnecting) {
            uint32_t l_elapsed = (xTaskGetTickCount() * portTICK_PERIOD_MS) - s_wifiConnectStartTime;
            if (l_elapsed > WIFI_CONNECT_TIMEOUT_MS) {
                DEBUG_PRINTF("[WiFi] ERROR: connection timeout, rebooting...\r\n");
                setLedPattern(&PATTERN_WIFI_ERROR, LED_PRIORITY_HIGH);
                vTaskDelay(pdMS_TO_TICKS(REBOOT_DELAY_MS));
                watchdog_reboot(0, 0, 0);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(ESP32_UPDATE_INTERVAL_MS));
    }
}

// =============================================================================
// Public API
// =============================================================================
bool vTaskNet_IsConnected() {
    if (s_pEsp32 == nullptr) {
        return false;
    }
    // Fully connected = WiFi + authenticated + WebSocket
    if (!s_pEsp32->isConnected()) {
        return false;
    }
    if (s_pHttpClient == nullptr || !s_pHttpClient->isAuthenticated()) {
        return false;
    }
    return s_wsConnected;
}

NetState_t vTaskNet_GetState() {
    // Map to NetState_t for compatibility
    if (s_pEsp32 == nullptr) {
        return NET_STATE_INIT;
    }

    // Check if fully connected (WebSocket)
    if (s_pHttpClient != nullptr && s_pHttpClient->isAuthenticated()) {
        if (s_wsConnected) {
            return NET_STATE_CONNECTED;  // WebSocket connected
        }
        if (s_wsConnecting) {
            return NET_STATE_WS_CONNECTING;
        }
        return NET_STATE_AUTHENTICATING;  // Authenticated but no WS yet
    }

    if (s_pEsp32->isConnected()) {
        return NET_STATE_WIFI_CONNECTED;
    }

    return NET_STATE_WIFI_CONNECTING;
}

void vTaskNet_Reconnect() {
    s_reconnectRequested = true;
}

CHttpClient* vTaskNet_GetHttpClient() {
    return s_pHttpClient;
}

CESP32* vTaskNet_GetEsp32() {
    return s_pEsp32;
}

bool vTaskNet_IsAuthenticated() {
    if (s_pHttpClient == nullptr) {
        return false;
    }
    return s_pHttpClient->isAuthenticated();
}

bool vTaskNet_Send(const NetTxMsg_t* pMsg, uint32_t timeoutMs) {
    if (s_txQueue == nullptr || pMsg == nullptr) {
        return false;
    }
    return xQueueSend(s_txQueue, pMsg, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

bool vTaskNet_ReceiveCmd(NetRxCmd_t* pCmd, uint32_t timeoutMs) {
    if (s_rxQueue == nullptr || pCmd == nullptr) {
        return false;
    }
    return xQueueReceive(s_rxQueue, pCmd, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

#endif // HARDWARE_TYPE == 1
