/**
 * @file CESP32.h
 * @brief ESP32-WROOM WiFi module driver using ESP-AT commands
 *
 * Simplified state machine with interrupt-driven UART reception.
 * Uses CUartRx for zero data loss and CAtParser for centralized parsing.
 */

#ifndef CESP32_H
#define CESP32_H

#include <stdint.h>
#include <stddef.h>
#include "hardware/uart.h"
#include "config.h"
#include "libs/drivers/uart_rx/CUartRx.h"
#include "libs/drivers/at_parser/CAtParser.h"

// =============================================================================
// ESP32 States (Simplified)
// =============================================================================
enum class Esp32State : uint8_t {
    POWERED_OFF = 0,        ///< Power off (MOSFET disabled)
    INITIALIZING,           ///< Boot sequence (ATE0, mode, etc.)
    READY,                  ///< Ready for WiFi connection
    CONNECTING_WIFI,        ///< Connecting to WiFi AP
    CONNECTED,              ///< Connected with IP, ready for HTTP
    BUSY,                   ///< HTTP request in progress
    ERROR_STATE             ///< Error occurred
};

// =============================================================================
// ESP32 Error Codes
// =============================================================================
enum class Esp32Error : uint8_t {
    NONE = 0,
    TIMEOUT,
    NO_RESPONSE,
    COMMAND_FAILED,
    WIFI_DISCONNECT,
    WIFI_CONNECT_FAILED,
    HTTP_FAILED
};

// =============================================================================
// Command Types (internal)
// =============================================================================
enum class Esp32CmdType : uint8_t {
    NONE = 0,
    INIT_AT_TEST,
    INIT_ECHO_OFF,
    INIT_SYSLOG,
    INIT_GET_VERSION,
    INIT_SET_MODE,
    INIT_SSL_CONFIG,
    WIFI_CONNECT,
    WIFI_SNTP,
    WIFI_GET_IP,
    HTTP_CLIENT,
    // Socket-based HTTP (no 256 byte AT command limit)
    SOCKET_START,           ///< AT+CIPSTART (open connection)
    SOCKET_SEND_REQ,        ///< AT+CIPSEND (request to send)
    SOCKET_SEND_DATA,       ///< Sending raw HTTP data after ">"
    SOCKET_WAIT_RESPONSE,   ///< Waiting for +IPD response
    SOCKET_CLOSE,           ///< AT+CIPCLOSE
    // WebSocket commands
    WS_OPEN,                ///< AT+WSOPEN (open WebSocket connection)
    WS_SEND_REQ,            ///< AT+WSSEND (request to send)
    WS_SEND_DATA,           ///< Sending WebSocket data after ">"
    WS_CLOSE                ///< AT+WSCLOSE
};

// =============================================================================
// HTTP Response Structure
// =============================================================================
struct Esp32HttpResponse {
    bool success;               ///< true if status 200-299
    uint16_t statusCode;        ///< HTTP status code
    char body[1024];            ///< Response body
    size_t bodyLen;             ///< Body length
};

// =============================================================================
// Socket HTTP Request (for building raw HTTP)
// =============================================================================
#define SOCKET_HOST_MAX_LEN     64
#define SOCKET_PATH_MAX_LEN     128
#define SOCKET_BODY_MAX_LEN     512
#define SOCKET_TOKEN_MAX_LEN    256
#define SOCKET_HTTP_BUFFER_SIZE 1024

struct SocketHttpRequest {
    char host[SOCKET_HOST_MAX_LEN];
    uint16_t port;
    char path[SOCKET_PATH_MAX_LEN];
    char body[SOCKET_BODY_MAX_LEN];
    char authToken[SOCKET_TOKEN_MAX_LEN];
    bool isPost;                ///< true=POST, false=GET
    bool useSsl;                ///< true=SSL/TLS
};

// =============================================================================
// HTTP Response Callback
// =============================================================================
typedef void (*Esp32HttpCallback)(const Esp32HttpResponse* pResponse);

// =============================================================================
// WebSocket State
// =============================================================================
enum class Esp32WsState : uint8_t {
    DISCONNECTED = 0,
    CONNECTING,
    CONNECTED,
    ERROR_STATE
};

// =============================================================================
// WebSocket Message (received)
// =============================================================================
struct Esp32WsMessage {
    char data[512];             ///< Message data
    size_t dataLen;             ///< Data length
    int8_t linkId;              ///< Link ID
};

// =============================================================================
// WebSocket Callbacks
// =============================================================================
typedef void (*Esp32WsConnectCallback)(bool success);
typedef void (*Esp32WsMessageCallback)(const Esp32WsMessage* pMessage);
typedef void (*Esp32WsDisconnectCallback)(void);

// =============================================================================
// WiFi Connection Info
// =============================================================================
struct Esp32WifiInfo {
    char ssid[ESP32_SSID_MAX_LEN];
    char ip[ESP32_IP_MAX_LEN];
    int8_t rssi;
    bool connected;
};

// =============================================================================
// Configuration (timeouts defined in config.h)
// =============================================================================
#define ESP32_HTTP_BUFFER_SIZE      2048

/**
 * @class CESP32
 * @brief ESP32-WROOM WiFi module driver (refactored)
 */
class CESP32 {
public:
    /**
     * @brief Constructor
     * @param pUart UART instance (uart0 or uart1)
     * @param pinTx TX pin number
     * @param pinRx RX pin number
     * @param pinPwr Power control pin (active low for P-MOSFET)
     * @param pinEn Enable pin
     * @param pinIo0 IO0 pin (boot mode)
     * @param baudRate UART baud rate
     */
    CESP32(uart_inst_t* pUart, uint8_t pinTx, uint8_t pinRx,
           uint8_t pinPwr, uint8_t pinEn, uint8_t pinIo0,
           uint32_t baudRate);

    /**
     * @brief Destructor
     */
    ~CESP32();

    /**
     * @brief Initialize GPIO (UART initialized by CUartRx)
     * @return true if successful
     */
    bool init();

    /**
     * @brief Power on the ESP32 and start init sequence
     */
    void powerOn();

    /**
     * @brief Power off the ESP32
     */
    void powerOff();

    /**
     * @brief Reset the ESP32
     */
    void reset();

    /**
     * @brief Main update function - call frequently (< 10ms)
     * @return Current state
     *
     * This function:
     * 1. Feeds received UART data to the AT parser
     * 2. Processes parsed responses
     * 3. Handles state transitions
     */
    Esp32State update();

    /**
     * @brief Start WiFi connection
     * @param pSsid WiFi SSID
     * @param pPassword WiFi password
     * @return true if connection started
     */
    bool connectWifi(const char* pSsid, const char* pPassword);

    /**
     * @brief Disconnect from WiFi
     */
    void disconnectWifi();

    // =========================================================================
    // Status Methods
    // =========================================================================

    Esp32State getState() const { return m_state; }
    Esp32Error getLastError() const { return m_lastError; }
    bool isConnected() const { return m_state == Esp32State::CONNECTED; }
    bool isReady() const { return m_state == Esp32State::READY || m_state == Esp32State::CONNECTED; }
    bool isBusy() const { return m_state == Esp32State::BUSY; }
    const Esp32WifiInfo* getWifiInfo() const { return &m_wifiInfo; }
    const char* getFirmwareVersion() const { return m_fwVersion; }

    // =========================================================================
    // HTTP Methods
    // =========================================================================

    /**
     * @brief Perform HTTP GET request using AT+HTTPCLIENT
     * @param pHost Hostname
     * @param port Port number (443 for HTTPS)
     * @param pPath URL path
     * @param pAuthToken Optional Bearer token (nullptr if none)
     * @return true if request started
     */
    bool httpGet(const char* pHost, uint16_t port, const char* pPath,
                 const char* pAuthToken = nullptr);

    /**
     * @brief Perform HTTP POST request using AT+HTTPCLIENT
     * @param pHost Hostname
     * @param port Port number (443 for HTTPS)
     * @param pPath URL path
     * @param pBody JSON body
     * @param pAuthToken Optional Bearer token (nullptr if none)
     * @return true if request started
     */
    bool httpPost(const char* pHost, uint16_t port, const char* pPath,
                  const char* pBody, const char* pAuthToken = nullptr);

    /**
     * @brief Check if HTTP request is in progress
     */
    bool isHttpBusy() const { return m_state == Esp32State::BUSY; }

    /**
     * @brief Set HTTP response callback
     */
    void setHttpCallback(Esp32HttpCallback callback) { m_httpCallback = callback; }

    /**
     * @brief Get last HTTP response
     */
    const Esp32HttpResponse* getLastResponse() const { return &m_httpResponse; }

    // =========================================================================
    // WebSocket Methods
    // =========================================================================

    /**
     * @brief Open WebSocket connection
     * @param pHost Server hostname
     * @param port Server port (443 for WSS)
     * @param pPath WebSocket path (e.g., "/ws")
     * @return true if connection started
     */
    bool wsConnect(const char* pHost, uint16_t port, const char* pPath);

    /**
     * @brief Send data via WebSocket
     * @param pData Data to send
     * @param len Data length
     * @return true if send started
     */
    bool wsSend(const char* pData, size_t len);

    /**
     * @brief Close WebSocket connection
     */
    void wsClose();

    /**
     * @brief Check if WebSocket is connected
     */
    bool isWsConnected() const { return m_wsState == Esp32WsState::CONNECTED; }

    /**
     * @brief Get WebSocket state
     */
    Esp32WsState getWsState() const { return m_wsState; }

    /**
     * @brief Set WebSocket callbacks
     */
    void setWsConnectCallback(Esp32WsConnectCallback callback) { m_wsConnectCallback = callback; }
    void setWsMessageCallback(Esp32WsMessageCallback callback) { m_wsMessageCallback = callback; }
    void setWsDisconnectCallback(Esp32WsDisconnectCallback callback) { m_wsDisconnectCallback = callback; }

    // =========================================================================
    // Debug / Stats
    // =========================================================================

    uint32_t getUartOverflowCount() const { return m_uartRx.getOverflowCount(); }
    uint32_t getTotalBytesReceived() const { return m_uartRx.getTotalBytesReceived(); }

private:
    // Hardware pins
    uint8_t m_pinPwr;
    uint8_t m_pinEn;
    uint8_t m_pinIo0;

    // UART and Parser
    CUartRx m_uartRx;
    CAtParser m_atParser;

    // State machine
    Esp32State m_state;
    Esp32Error m_lastError;
    uint32_t m_stateStartTime;

    // Current command tracking
    Esp32CmdType m_currentCmd;
    uint8_t m_initStep;         // Step in init sequence
    uint8_t m_retryCount;

    // WiFi credentials (for reconnection)
    char m_ssid[ESP32_SSID_MAX_LEN];
    char m_password[ESP32_PASSWORD_MAX_LEN];

    // WiFi info
    Esp32WifiInfo m_wifiInfo;

    // Firmware version
    char m_fwVersion[ESP32_FW_VERSION_MAX_LEN];

    // HTTP
    Esp32HttpResponse m_httpResponse;
    Esp32HttpCallback m_httpCallback;

    // Socket HTTP request storage
    SocketHttpRequest m_socketRequest;
    char m_socketHttpBuffer[SOCKET_HTTP_BUFFER_SIZE];
    size_t m_socketHttpLen;

    // WebSocket state
    Esp32WsState m_wsState;
    char m_wsHost[SOCKET_HOST_MAX_LEN];
    uint16_t m_wsPort;
    char m_wsPath[SOCKET_PATH_MAX_LEN];
    char m_wsSendBuffer[512];
    size_t m_wsSendLen;

    // WebSocket callbacks
    Esp32WsConnectCallback m_wsConnectCallback;
    Esp32WsMessageCallback m_wsMessageCallback;
    Esp32WsDisconnectCallback m_wsDisconnectCallback;

    // Private methods
    void setState(Esp32State newState);
    void sendCommand(const char* pCmd);
    void sendCommandF(const char* pFormat, ...);
    uint32_t getElapsedMs() const;

    // Response processing
    void processResponses();
    void handleResponse(const AtResponse* pResponse);

    // State-specific handlers
    void handleInitializing();
    void handleConnectingWifi();
    void handleConnected();
    void handleBusy();

    // Init sequence
    void startInitSequence();
    void advanceInitSequence();

    // HTTP helpers
    void completeHttpRequest(bool success, uint16_t statusCode,
                            const char* pBody, size_t bodyLen);

    // Socket HTTP helpers
    size_t buildRawHttpRequest();
    void handleSocketBusy();
};

#endif // CESP32_H
