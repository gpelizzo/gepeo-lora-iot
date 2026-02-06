/**
 * @file vtask_net.h
 * @brief Network task for WebSocket communication
 *
 * Unified network task handling:
 * - WiFi connection
 * - HTTP authentication (JWT token)
 * - WebSocket connection and communication
 * - Bidirectional data transfer via queues
 *
 * Only compiled when HARDWARE_TYPE == 1 (Gateway).
 *
 * @see docs/WEBSOCKET_ARCHITECTURE.md
 */

#ifndef VTASK_NET_H
#define VTASK_NET_H

#include "project_config.h"
#include "config.h"

#if HARDWARE_TYPE == 1

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdint.h>

// =============================================================================
// Task Configuration
// =============================================================================
#define VTASK_NET_STACK_SIZE        1536
#define VTASK_NET_PRIORITY          2
#define VTASK_NET_NAME              "Net"

// =============================================================================
// Queue Configuration
// =============================================================================
#define NET_TX_QUEUE_SIZE           8
#define NET_RX_QUEUE_SIZE           4

// =============================================================================
// Message Types
// =============================================================================

/**
 * @brief Type of message to send via WebSocket
 */
typedef enum {
    NET_MSG_TYPE_SENSOR = 0,    ///< Sensor data (temperature, humidity)
    NET_MSG_TYPE_SENSOR_EVENT,  ///< GPIO sensor event (reed switch, etc.)
    NET_MSG_TYPE_DEV_BOOT,      ///< Device boot notification
    NET_MSG_TYPE_HEARTBEAT,     ///< Keep-alive heartbeat
    NET_MSG_TYPE_ACK,           ///< Command acknowledgment
} NetMsgType_t;

/**
 * @brief Message to send via WebSocket (TX queue)
 */
typedef struct {
    NetMsgType_t type;
    uint8_t slaveAddr;
    uint32_t timestamp;
    int16_t rssi;           ///< RF signal strength (0 for local sensor)
    int8_t snr;             ///< Signal-to-noise ratio (0 for local sensor)
    union {
        struct {
            float temperature;
            float humidity;
            float battery;
        } sensor;
        struct {
            uint8_t sensor_id;  ///< Sensor ID (0=PC0, 1=PC1)
            uint8_t state;      ///< 0=inactive, 1=active
        } sensor_event;
        struct {
            uint8_t battery_level;  ///< 0=critical, 1=low, 2=ok
        } dev_boot;
        struct {
            char cmdId[16];
            uint8_t status;     ///< 0=success, 1=error
        } ack;
    } data;
} NetTxMsg_t;

/**
 * @brief Command received from server (RX queue)
 *
 * JSON format: {"cmdId":"xxx", "target":"XX", "params":[msg_id, data...]}
 * - target "00" = bridge command (params[0] = msg_id for local dispatch)
 * - target "XX" (hex) = slave command (params[] forwarded as RF payload)
 */
typedef struct {
    char cmdId[16];             ///< Unique command ID for ACK correlation
    uint8_t targetAddr;         ///< Target: 0x00=bridge, 0xXX=slave address
    uint8_t params[32];         ///< RF payload: [msg_id, data...]
    uint8_t paramsLen;          ///< Payload length
} NetRxCmd_t;

/**
 * @brief Network connection state
 */
typedef enum {
    NET_STATE_INIT = 0,
    NET_STATE_WIFI_CONNECTING,
    NET_STATE_WIFI_CONNECTED,
    NET_STATE_AUTHENTICATING,   ///< HTTP auth in progress
    NET_STATE_WS_CONNECTING,
    NET_STATE_CONNECTED,        ///< Fully operational (WebSocket connected)
} NetState_t;

// =============================================================================
// Forward declarations
// =============================================================================
class CAppSettings;
class CESP32;
class CSPI;
class CI2C;
class CHttpClient;

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Set dependencies for deferred task creation
 * @param pSpi Pointer to SPI instance (for RF task)
 * @param pI2c Pointer to I2C instance (for HTU21D task)
 */
void vTaskNet_SetDependencies(CSPI* pSpi, CI2C* pI2c);

/**
 * @brief Initialize network task resources
 * @param pSettings Pointer to application settings
 * @return true if initialization successful
 */
bool vTaskNet_Init(CAppSettings* pSettings);

/**
 * @brief Network task entry point
 * @param pvParameters Task parameters (unused)
 */
void vTaskNet(void* pvParameters);

/**
 * @brief Send message via WebSocket (non-blocking)
 * @param pMsg Message to send
 * @param timeoutMs Timeout in ms (0 = no wait)
 * @return true if queued successfully
 */
bool vTaskNet_Send(const NetTxMsg_t* pMsg, uint32_t timeoutMs);

/**
 * @brief Receive command from server (blocking)
 * @param pCmd Output: received command
 * @param timeoutMs Timeout in ms (portMAX_DELAY = forever)
 * @return true if command received
 */
bool vTaskNet_ReceiveCmd(NetRxCmd_t* pCmd, uint32_t timeoutMs);

/**
 * @brief Get current connection state
 * @return Current state
 */
NetState_t vTaskNet_GetState();

/**
 * @brief Check if fully connected (WebSocket authenticated)
 * @return true if connected and ready
 */
bool vTaskNet_IsConnected();

/**
 * @brief Get ESP32 driver instance
 * @return Pointer to ESP32 driver or nullptr
 */
CESP32* vTaskNet_GetEsp32();

/**
 * @brief Request reconnection
 */
void vTaskNet_Reconnect();

/**
 * @brief Get HTTP client instance (for direct HTTP requests)
 * @return Pointer to HTTP client or nullptr
 */
CHttpClient* vTaskNet_GetHttpClient();

/**
 * @brief Check if authenticated (has valid token)
 * @return true if authenticated
 */
bool vTaskNet_IsAuthenticated();

// =============================================================================
// Helper functions for sending specific message types
// =============================================================================

/**
 * @brief Send sensor data
 * @param slaveAddr RF slave address (or gateway address for local)
 * @param temp Temperature in Celsius
 * @param hum Humidity in %
 * @param battery Battery voltage
 * @param rssi RF signal strength (0 for local sensor)
 * @param snr Signal-to-noise ratio (0 for local sensor)
 * @return true if queued
 */
static inline bool vTaskNet_SendSensor(uint8_t slaveAddr, float temp, float hum, float battery,
                                       int16_t rssi, int8_t snr) {
    NetTxMsg_t l_msg = {};
    l_msg.type = NET_MSG_TYPE_SENSOR;
    l_msg.slaveAddr = slaveAddr;
    l_msg.rssi = rssi;
    l_msg.snr = snr;
    l_msg.data.sensor.temperature = temp;
    l_msg.data.sensor.humidity = hum;
    l_msg.data.sensor.battery = battery;
    return vTaskNet_Send(&l_msg, NET_MSG_DEFAULT_TIMEOUT_MS);
}

/**
 * @brief Send sensor event (GPIO state change)
 * @param slaveAddr RF slave address
 * @param sensorId Sensor ID (0=PC0, 1=PC1)
 * @param state Sensor state (0=inactive, 1=active)
 * @param rssi RF signal strength
 * @param snr Signal-to-noise ratio
 * @return true if queued
 */
static inline bool vTaskNet_SendSensorEvent(uint8_t slaveAddr, uint8_t sensorId, uint8_t state,
                                             int16_t rssi, int8_t snr) {
    NetTxMsg_t l_msg = {};
    l_msg.type = NET_MSG_TYPE_SENSOR_EVENT;
    l_msg.slaveAddr = slaveAddr;
    l_msg.rssi = rssi;
    l_msg.snr = snr;
    l_msg.data.sensor_event.sensor_id = sensorId;
    l_msg.data.sensor_event.state = state;
    return vTaskNet_Send(&l_msg, NET_MSG_DEFAULT_TIMEOUT_MS);
}

/**
 * @brief Send device boot notification
 * @param slaveAddr RF slave address
 * @param batteryLevel Battery level (0=critical, 1=low, 2=ok)
 * @param rssi RF signal strength
 * @param snr Signal-to-noise ratio
 * @return true if queued
 */
static inline bool vTaskNet_SendDeviceBoot(uint8_t slaveAddr, uint8_t batteryLevel,
                                            int16_t rssi, int8_t snr) {
    NetTxMsg_t l_msg = {};
    l_msg.type = NET_MSG_TYPE_DEV_BOOT;
    l_msg.slaveAddr = slaveAddr;
    l_msg.rssi = rssi;
    l_msg.snr = snr;
    l_msg.data.dev_boot.battery_level = batteryLevel;
    return vTaskNet_Send(&l_msg, NET_MSG_DEFAULT_TIMEOUT_MS);
}

#endif // HARDWARE_TYPE == 1

#endif // VTASK_NET_H
