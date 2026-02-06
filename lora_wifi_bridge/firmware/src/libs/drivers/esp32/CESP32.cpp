/**
 * @file CESP32.cpp
 * @brief ESP32-WROOM WiFi module driver implementation (refactored)
 *
 * Uses interrupt-driven UART reception and centralized AT parsing.
 */

#include "CESP32.h"
#include "pico/stdlib.h"
#include "libs/utils/debug/debug_config.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>

// Timing constants now defined in config.h

// =============================================================================
// Constructor / Destructor
// =============================================================================
CESP32::CESP32(uart_inst_t* pUart, uint8_t pinTx, uint8_t pinRx,
               uint8_t pinPwr, uint8_t pinEn, uint8_t pinIo0,
               uint32_t baudRate)
    : m_pinPwr(pinPwr)
    , m_pinEn(pinEn)
    , m_pinIo0(pinIo0)
    , m_uartRx(pUart, pinTx, pinRx, baudRate)
    , m_atParser()
    , m_state(Esp32State::POWERED_OFF)
    , m_lastError(Esp32Error::NONE)
    , m_stateStartTime(0)
    , m_currentCmd(Esp32CmdType::NONE)
    , m_initStep(0)
    , m_retryCount(0)
    , m_httpCallback(nullptr)
    , m_wsState(Esp32WsState::DISCONNECTED)
    , m_wsPort(0)
    , m_wsSendLen(0)
    , m_wsConnectCallback(nullptr)
    , m_wsMessageCallback(nullptr)
    , m_wsDisconnectCallback(nullptr)
{
    memset(m_ssid, 0, sizeof(m_ssid));
    memset(m_password, 0, sizeof(m_password));
    memset(&m_wifiInfo, 0, sizeof(m_wifiInfo));
    memset(m_fwVersion, 0, sizeof(m_fwVersion));
    memset(&m_httpResponse, 0, sizeof(m_httpResponse));
    memset(&m_socketRequest, 0, sizeof(m_socketRequest));
    memset(m_socketHttpBuffer, 0, sizeof(m_socketHttpBuffer));
    m_socketHttpLen = 0;
    memset(m_wsHost, 0, sizeof(m_wsHost));
    memset(m_wsPath, 0, sizeof(m_wsPath));
    memset(m_wsSendBuffer, 0, sizeof(m_wsSendBuffer));
}

CESP32::~CESP32() {
    powerOff();
}

// =============================================================================
// Initialization
// =============================================================================
bool CESP32::init() {
    // Initialize power control pins
    gpio_init(m_pinPwr);
    gpio_set_dir(m_pinPwr, GPIO_OUT);
    gpio_put(m_pinPwr, 1);  // Power OFF (P-MOSFET, active low)

    gpio_init(m_pinEn);
    gpio_set_dir(m_pinEn, GPIO_OUT);
    gpio_put(m_pinEn, 0);   // EN low

    gpio_init(m_pinIo0);
    gpio_set_dir(m_pinIo0, GPIO_OUT);
    gpio_put(m_pinIo0, 1);  // IO0 high (normal boot mode)

    // Initialize UART with IRQ
    if (!m_uartRx.init()) {
        DEBUG_PRINTF("ESP32: UART init failed\r\n");
        return false;
    }

    // DEBUG_PRINTF("ESP32: initialized (IRQ-driven UART)\r\n");  // Verbose
    return true;
}

// =============================================================================
// Power Control
// =============================================================================
void CESP32::powerOn() {
    if (m_state != Esp32State::POWERED_OFF) {
        return;
    }

    // DEBUG_PRINTF("ESP32: powering on...\r\n");  // Verbose

    // Clear state
    m_uartRx.clear();
    m_atParser.reset();
    m_lastError = Esp32Error::NONE;
    memset(&m_wifiInfo, 0, sizeof(m_wifiInfo));

    // Power on sequence
    gpio_put(m_pinIo0, 1);  // IO0 high (normal boot)
    gpio_put(m_pinEn, 0);   // EN low initially
    gpio_put(m_pinPwr, 0);  // Power ON (P-MOSFET active low)

    sleep_ms(ESP32_POWER_STABILIZE_MS);

    gpio_put(m_pinEn, 1);   // EN high (run)

    setState(Esp32State::INITIALIZING);
    m_initStep = 0;
    m_currentCmd = Esp32CmdType::NONE;
    m_stateStartTime = to_ms_since_boot(get_absolute_time());
}

void CESP32::powerOff() {
    // DEBUG_PRINTF("ESP32: powering off\r\n");  // Verbose

    gpio_put(m_pinEn, 0);   // EN low
    gpio_put(m_pinPwr, 1);  // Power OFF

    m_uartRx.clear();
    m_atParser.reset();

    setState(Esp32State::POWERED_OFF);
    memset(&m_wifiInfo, 0, sizeof(m_wifiInfo));
}

void CESP32::reset() {
    // DEBUG_PRINTF("ESP32: resetting...\r\n");  // Verbose

    // Pulse EN low
    gpio_put(m_pinEn, 0);
    sleep_ms(ESP32_RESET_PULSE_MS);
    gpio_put(m_pinEn, 1);

    // Clear state
    m_uartRx.clear();
    m_atParser.reset();

    setState(Esp32State::INITIALIZING);
    m_initStep = 0;
    m_currentCmd = Esp32CmdType::NONE;
    m_stateStartTime = to_ms_since_boot(get_absolute_time());
}

// =============================================================================
// State Management
// =============================================================================
void CESP32::setState(Esp32State newState) {
    if (m_state != newState) {
        // DEBUG_PRINTF("ESP32: state %d -> %d\r\n", (int)m_state, (int)newState);  // Verbose
        m_state = newState;
        m_stateStartTime = to_ms_since_boot(get_absolute_time());
    }
}

uint32_t CESP32::getElapsedMs() const {
    return to_ms_since_boot(get_absolute_time()) - m_stateStartTime;
}

// =============================================================================
// Command Sending
// =============================================================================
void CESP32::sendCommand(const char* pCmd) {
    if (pCmd == nullptr) return;

    // DEBUG_PRINTF("ESP32 TX: %s\r\n", pCmd);  // Verbose

    m_uartRx.writeStr(pCmd);
    m_uartRx.writeStr("\r\n");

    m_stateStartTime = to_ms_since_boot(get_absolute_time());
}

void CESP32::sendCommandF(const char* pFormat, ...) {
    char l_buffer[1024];
    va_list l_args;
    va_start(l_args, pFormat);
    vsnprintf(l_buffer, sizeof(l_buffer), pFormat, l_args);
    va_end(l_args);

    sendCommand(l_buffer);
}

// =============================================================================
// Main Update Loop
// =============================================================================
Esp32State CESP32::update() {
    if (m_state == Esp32State::POWERED_OFF) {
        return m_state;
    }

    // Feed UART data to parser
    char l_lineBuffer[AT_LINE_BUFFER_SIZE];
    while (m_uartRx.hasLine()) {
        // If parser is in binary mode, stop line-based reading
        // Binary data may contain \r\n which would corrupt the stream
        if (m_atParser.isInBinaryMode()) {
            break;
        }
        size_t l_len = m_uartRx.getLine(l_lineBuffer, sizeof(l_lineBuffer));
        if (l_len > 0) {
            // DEBUG_PRINTF("ESP32 RX: %s\r\n", l_lineBuffer);  // Verbose
            // Add newline back for parser
            l_lineBuffer[l_len] = '\n';
            m_atParser.feed(l_lineBuffer, l_len + 1);
        }
    }

    // If parser is in binary mode, feed raw bytes (preserves \r)
    while (m_atParser.isInBinaryMode() && m_uartRx.available() > 0) {
        char l_byte;
        if (m_uartRx.read(&l_byte, 1) > 0) {
            m_atParser.feedByte(l_byte);
        }
    }

    // Special case: check for ">" prompt without newline when waiting for it
    // The ">" prompt doesn't end with \r\n, so hasLine() won't detect it
    if ((m_currentCmd == Esp32CmdType::SOCKET_SEND_REQ ||
         m_currentCmd == Esp32CmdType::WS_SEND_REQ) && m_uartRx.available() > 0) {
        char l_peekBuf[1];
        if (m_uartRx.peek(l_peekBuf, 1) > 0 && l_peekBuf[0] == '>') {
            m_uartRx.read(l_peekBuf, 1);  // Consume the ">"
            // DEBUG_PRINTF("ESP32 RX: > (prompt)\r\n");  // Verbose
            AtResponse l_promptResponse;
            memset(&l_promptResponse, 0, sizeof(l_promptResponse));
            l_promptResponse.type = AtResponseType::PROMPT;
            handleResponse(&l_promptResponse);
        }
    }

    // Process parsed responses
    processResponses();

    // Handle state-specific logic
    switch (m_state) {
        case Esp32State::INITIALIZING:
            handleInitializing();
            break;

        case Esp32State::CONNECTING_WIFI:
            handleConnectingWifi();
            break;

        case Esp32State::CONNECTED:
            handleConnected();
            break;

        case Esp32State::BUSY:
            handleBusy();
            break;

        default:
            break;
    }

    return m_state;
}

// =============================================================================
// Response Processing
// =============================================================================
void CESP32::processResponses() {
    AtResponse l_response;
    while (m_atParser.getResponse(&l_response)) {
        handleResponse(&l_response);
    }
}

void CESP32::handleResponse(const AtResponse* pResponse) {
    if (pResponse == nullptr) return;

    switch (pResponse->type) {
        case AtResponseType::READY:
            // DEBUG_PRINTF("ESP32: ready received\r\n");  // Verbose
            if (m_state == Esp32State::INITIALIZING && m_initStep == 0) {
                // ESP32 booted, start init sequence
                startInitSequence();
            }
            break;

        case AtResponseType::OK:
            // Handle OK based on current command
            if (m_currentCmd != Esp32CmdType::NONE) {
                switch (m_currentCmd) {
                    case Esp32CmdType::INIT_AT_TEST:
                    case Esp32CmdType::INIT_ECHO_OFF:
                    case Esp32CmdType::INIT_SYSLOG:
                    case Esp32CmdType::INIT_GET_VERSION:
                    case Esp32CmdType::INIT_SET_MODE:
                    case Esp32CmdType::INIT_SSL_CONFIG:
                        advanceInitSequence();
                        break;

                    case Esp32CmdType::WIFI_CONNECT:
                        // WiFi connected, now set SNTP
                        // DEBUG_PRINTF("ESP32: WiFi connect OK\r\n");  // Verbose
                        m_currentCmd = Esp32CmdType::WIFI_SNTP;
                        sendCommand("AT+CIPSNTPCFG=1,0,\"pool.ntp.org\"");
                        break;

                    case Esp32CmdType::WIFI_SNTP:
                        // SNTP configured, query IP
                        // DEBUG_PRINTF("ESP32: SNTP OK\r\n");  // Verbose
                        m_currentCmd = Esp32CmdType::WIFI_GET_IP;
                        sendCommand("AT+CIFSR");
                        break;

                    case Esp32CmdType::WIFI_GET_IP:
                        // IP query done (IP parsed in CIFSR_STAIP handler)
                        if (m_wifiInfo.ip[0] != '\0') {
                            m_currentCmd = Esp32CmdType::NONE;
                            setState(Esp32State::CONNECTED);
                        }
                        break;

                    case Esp32CmdType::HTTP_CLIENT:
                        // HTTP complete (response already handled via HTTPCLIENT_DATA)
                        if (m_httpResponse.bodyLen == 0) {
                            // OK without data = empty response
                            completeHttpRequest(true, 200, "", 0);
                        }
                        break;

                    case Esp32CmdType::SOCKET_CLOSE:
                        // Socket closed OK, finalize HTTP request
                        // DEBUG_PRINTF("ESP32: socket closed OK\r\n");  // Verbose
                        // DEBUG_PRINTF("ESP32: HTTP complete (success=%d, status=%d, len=%d)\r\n",
                        //              m_httpResponse.success, m_httpResponse.statusCode,
                        //              (int)m_httpResponse.bodyLen);  // Verbose
                        m_currentCmd = Esp32CmdType::NONE;
                        setState(Esp32State::CONNECTED);
                        if (m_httpCallback != nullptr) {
                            m_httpCallback(&m_httpResponse);
                        }
                        break;

                    case Esp32CmdType::SOCKET_SEND_REQ:
                    case Esp32CmdType::SOCKET_SEND_DATA:
                        // AT+CIPSEND OK received, or data being sent
                        // Keep command state - don't reset to NONE
                        // (OK may arrive after PROMPT changes state to SOCKET_SEND_DATA)
                        break;

                    // WebSocket commands
                    case Esp32CmdType::WS_OPEN:
                        // WS_OPEN OK means we're waiting for +WSCONNECTED
                        // Don't reset command - wait for URC
                        break;

                    case Esp32CmdType::WS_SEND_REQ:
                    case Esp32CmdType::WS_SEND_DATA:
                        // Keep command state for WebSocket send
                        break;

                    case Esp32CmdType::WS_CLOSE:
                        // WebSocket close OK
                        m_wsState = Esp32WsState::DISCONNECTED;
                        m_currentCmd = Esp32CmdType::NONE;
                        setState(Esp32State::CONNECTED);
                        break;

                    default:
                        m_currentCmd = Esp32CmdType::NONE;
                        break;
                }
            }
            break;

        case AtResponseType::ERROR:
            // Only log ERROR if we're expecting a response
            if (m_currentCmd != Esp32CmdType::NONE) {
                DEBUG_PRINTF("ESP32: ERROR received (cmd=%d)\r\n", (int)m_currentCmd);
            }
            if (m_currentCmd == Esp32CmdType::HTTP_CLIENT) {
                completeHttpRequest(false, 0, nullptr, 0);
            } else if (m_currentCmd == Esp32CmdType::SOCKET_CLOSE) {
                // AT+CIPCLOSE error = socket already closed by server
                // This is normal, finalize HTTP request
                // DEBUG_PRINTF("ESP32: socket already closed, finalizing\r\n");  // Verbose
                if (m_httpResponse.success) {
                    DEBUG_PRINTF("ESP32: data sent OK\r\n");
                }
                m_currentCmd = Esp32CmdType::NONE;
                setState(Esp32State::CONNECTED);
                if (m_httpCallback != nullptr) {
                    m_httpCallback(&m_httpResponse);
                }
            } else if (m_currentCmd >= Esp32CmdType::SOCKET_START &&
                       m_currentCmd <= Esp32CmdType::SOCKET_WAIT_RESPONSE) {
                // Socket error - close and fail
                sendCommand("AT+CIPCLOSE");
                completeHttpRequest(false, 0, nullptr, 0);
            } else if (m_currentCmd >= Esp32CmdType::WS_OPEN &&
                       m_currentCmd <= Esp32CmdType::WS_CLOSE) {
                // WebSocket error
                DEBUG_PRINTF("ESP32: WebSocket error\r\n");
                bool l_wasConnecting = (m_currentCmd == Esp32CmdType::WS_OPEN);
                m_wsState = Esp32WsState::ERROR_STATE;
                m_currentCmd = Esp32CmdType::NONE;
                setState(Esp32State::CONNECTED);
                if (l_wasConnecting && m_wsConnectCallback != nullptr) {
                    m_wsConnectCallback(false);
                }
            } else if (m_state == Esp32State::CONNECTING_WIFI) {
                m_lastError = Esp32Error::WIFI_CONNECT_FAILED;
                m_currentCmd = Esp32CmdType::NONE;
                setState(Esp32State::READY);
            } else if (m_currentCmd == Esp32CmdType::INIT_SYSLOG ||
                       m_currentCmd == Esp32CmdType::INIT_SSL_CONFIG) {
                // SYSLOG or SSL config not supported, skip
                advanceInitSequence();
            } else {
                m_currentCmd = Esp32CmdType::NONE;
            }
            break;

        case AtResponseType::BUSY:
            // ESP32 is busy processing - wait and retry current command
            DEBUG_PRINTF("ESP32: busy, will retry\r\n");
            // Reset timeout to give more time
            m_stateStartTime = to_ms_since_boot(get_absolute_time());
            break;

        case AtResponseType::WIFI_CONNECTED:
            DEBUG_PRINTF("ESP32: WiFi connected\r\n");
            m_wifiInfo.connected = true;
            break;

        case AtResponseType::WIFI_GOT_IP:
            // DEBUG_PRINTF("ESP32: WiFi got IP\r\n");  // Verbose (IP shown separately)
            break;

        case AtResponseType::WIFI_DISCONNECT:
            DEBUG_PRINTF("ESP32: WiFi disconnected\r\n");
            m_wifiInfo.connected = false;
            m_wifiInfo.ip[0] = '\0';
            if (m_state == Esp32State::CONNECTED || m_state == Esp32State::BUSY) {
                m_lastError = Esp32Error::WIFI_DISCONNECT;
                if (m_state == Esp32State::BUSY && m_httpCallback != nullptr) {
                    // Notify HTTP failure
                    completeHttpRequest(false, 0, nullptr, 0);
                }
                setState(Esp32State::READY);
            }
            break;

        case AtResponseType::CIFSR_STAIP:
            // IP address received
            strncpy(m_wifiInfo.ip, pResponse->data, sizeof(m_wifiInfo.ip) - 1);
            DEBUG_PRINTF("ESP32: IP = %s\r\n", m_wifiInfo.ip);
            // State transition happens when we get OK
            break;

        case AtResponseType::HTTPCLIENT_DATA:
            // HTTP response received via AT+HTTPCLIENT
            // Note: AT+HTTPCLIENT only returns body data, not HTTP headers.
            // Status code is assumed 200 (success) - errors return ERROR instead.
            // DEBUG_PRINTF("ESP32: HTTP data received (%d bytes)\r\n", (int)pResponse->dataLen);  // Verbose
            if (m_currentCmd == Esp32CmdType::HTTP_CLIENT) {
                completeHttpRequest(true, 200, pResponse->data, pResponse->dataLen);
            }
            break;

        case AtResponseType::AT_VERSION:
            // Store firmware version
            strncpy(m_fwVersion, pResponse->data, sizeof(m_fwVersion) - 1);
            // DEBUG_PRINTF("ESP32: AT version: %s\r\n", m_fwVersion);  // Verbose
            break;

        // =====================================================================
        // Socket responses for HTTP
        // =====================================================================
        case AtResponseType::CONNECT:
            // DEBUG_PRINTF("ESP32: socket CONNECT\r\n");  // Verbose
            if (m_currentCmd == Esp32CmdType::SOCKET_START) {
                // Socket connected, build and send HTTP request
                buildRawHttpRequest();
                sendCommandF("AT+CIPSEND=%d", (int)m_socketHttpLen);
                m_currentCmd = Esp32CmdType::SOCKET_SEND_REQ;
            }
            break;

        case AtResponseType::PROMPT:
            // DEBUG_PRINTF("ESP32: PROMPT (>)\r\n");  // Verbose
            if (m_currentCmd == Esp32CmdType::SOCKET_SEND_REQ) {
                // Ready to send data - send raw HTTP request
                m_uartRx.write(m_socketHttpBuffer, m_socketHttpLen);
                m_currentCmd = Esp32CmdType::SOCKET_SEND_DATA;
                m_stateStartTime = to_ms_since_boot(get_absolute_time());
            } else if (m_currentCmd == Esp32CmdType::WS_SEND_REQ) {
                // Ready to send WebSocket data
                m_uartRx.write(m_wsSendBuffer, m_wsSendLen);
                m_currentCmd = Esp32CmdType::WS_SEND_DATA;
                m_stateStartTime = to_ms_since_boot(get_absolute_time());
            }
            break;

        case AtResponseType::SEND_OK:
            // DEBUG_PRINTF("ESP32: SEND OK\r\n");  // Verbose
            if (m_currentCmd == Esp32CmdType::SOCKET_SEND_DATA) {
                // Data sent, wait for response (+IPD)
                m_currentCmd = Esp32CmdType::SOCKET_WAIT_RESPONSE;
                m_stateStartTime = to_ms_since_boot(get_absolute_time());
            } else if (m_currentCmd == Esp32CmdType::WS_SEND_DATA) {
                // WebSocket data sent successfully
                DEBUG_PRINTF("ESP32: WS data sent OK\r\n");
                m_currentCmd = Esp32CmdType::NONE;
                setState(Esp32State::CONNECTED);
            }
            break;

        case AtResponseType::SEND_FAIL:
            DEBUG_PRINTF("ESP32: socket SEND FAIL\r\n");
            if (m_currentCmd == Esp32CmdType::SOCKET_SEND_DATA ||
                m_currentCmd == Esp32CmdType::SOCKET_SEND_REQ) {
                sendCommand("AT+CIPCLOSE");
                completeHttpRequest(false, 0, nullptr, 0);
            }
            break;

        case AtResponseType::IPD_DATA:
            if (m_currentCmd == Esp32CmdType::SOCKET_WAIT_RESPONSE ||
                m_currentCmd == Esp32CmdType::SOCKET_SEND_DATA) {
                // Parse HTTP response from raw data (IPD can arrive before SEND_OK)
                // Handle multiple IPD packets (SSL may fragment headers and body)

                // First IPD: should contain HTTP headers
                if (m_httpResponse.statusCode == 0 && pResponse->dataLen > 12 &&
                    strncmp(pResponse->data, "HTTP/1.", 7) == 0) {
                    // Parse status code (position 9-11)
                    m_httpResponse.statusCode = (uint16_t)atoi(pResponse->data + 9);
                    m_httpResponse.success = (m_httpResponse.statusCode >= 200 &&
                                              m_httpResponse.statusCode < 300);

                    // Find body (after \r\n\r\n)
                    const char* l_pBodyStart = strstr(pResponse->data, "\r\n\r\n");
                    if (l_pBodyStart != nullptr) {
                        l_pBodyStart += 4;  // Skip \r\n\r\n
                        size_t l_bodyLen = pResponse->dataLen - (l_pBodyStart - pResponse->data);
                        if (l_bodyLen > 0) {
                            size_t l_copyLen = (l_bodyLen < sizeof(m_httpResponse.body) - 1) ?
                                               l_bodyLen : sizeof(m_httpResponse.body) - 1;
                            memcpy(m_httpResponse.body, l_pBodyStart, l_copyLen);
                            m_httpResponse.body[l_copyLen] = '\0';
                            m_httpResponse.bodyLen = l_copyLen;
                        }
                    }

                    // If we got body, close socket. Otherwise wait for more IPD.
                    if (m_httpResponse.bodyLen > 0) {
                        sendCommand("AT+CIPCLOSE");
                        m_currentCmd = Esp32CmdType::SOCKET_CLOSE;
                    } else {
                        // Wait for body in next IPD
                        m_currentCmd = Esp32CmdType::SOCKET_WAIT_RESPONSE;
                    }
                }
                // Subsequent IPD: should be body data
                else if (m_httpResponse.statusCode != 0 && m_httpResponse.bodyLen == 0) {
                    // This IPD contains the body
                    size_t l_copyLen = (pResponse->dataLen < sizeof(m_httpResponse.body) - 1) ?
                                       pResponse->dataLen : sizeof(m_httpResponse.body) - 1;
                    memcpy(m_httpResponse.body, pResponse->data, l_copyLen);
                    m_httpResponse.body[l_copyLen] = '\0';
                    m_httpResponse.bodyLen = l_copyLen;

                    // Now close socket
                    sendCommand("AT+CIPCLOSE");
                    m_currentCmd = Esp32CmdType::SOCKET_CLOSE;
                }
            }
            break;

        case AtResponseType::CLOSED:
            // DEBUG_PRINTF("ESP32: socket CLOSED\r\n");  // Verbose
            if (m_currentCmd == Esp32CmdType::SOCKET_CLOSE) {
                // Socket closed while waiting for AT+CIPCLOSE response
                // This is normal - server closed first, finalize HTTP request
                if (m_httpResponse.success) {
                    DEBUG_PRINTF("ESP32: data sent OK\r\n");
                }
                m_currentCmd = Esp32CmdType::NONE;
                setState(Esp32State::CONNECTED);
                if (m_httpCallback != nullptr) {
                    m_httpCallback(&m_httpResponse);
                }
            } else if (m_currentCmd >= Esp32CmdType::SOCKET_START &&
                       m_currentCmd <= Esp32CmdType::SOCKET_WAIT_RESPONSE) {
                // Unexpected close - fail the request
                completeHttpRequest(false, 0, nullptr, 0);
                m_currentCmd = Esp32CmdType::NONE;
                if (m_state == Esp32State::BUSY) {
                    setState(Esp32State::CONNECTED);
                }
            }
            break;

        // =====================================================================
        // WebSocket responses
        // =====================================================================
        case AtResponseType::WS_CONNECTED:
            DEBUG_PRINTF("ESP32: WebSocket connected (link=%d)\r\n", pResponse->linkId);
            if (m_currentCmd == Esp32CmdType::WS_OPEN) {
                m_wsState = Esp32WsState::CONNECTED;
                m_currentCmd = Esp32CmdType::NONE;
                setState(Esp32State::CONNECTED);
                if (m_wsConnectCallback != nullptr) {
                    m_wsConnectCallback(true);
                }
            }
            break;

        case AtResponseType::WS_CLOSED:
            DEBUG_PRINTF("ESP32: WebSocket closed (link=%d)\r\n", pResponse->linkId);
            m_wsState = Esp32WsState::DISCONNECTED;
            if (m_currentCmd == Esp32CmdType::WS_CLOSE) {
                m_currentCmd = Esp32CmdType::NONE;
            }
            if (m_state == Esp32State::BUSY) {
                setState(Esp32State::CONNECTED);
            }
            if (m_wsDisconnectCallback != nullptr) {
                m_wsDisconnectCallback();
            }
            break;

        case AtResponseType::WS_DATA:
            DEBUG_PRINTF("ESP32: WS_DATA received (len=%d)\r\n", (int)pResponse->dataLen);
            if (m_wsMessageCallback != nullptr) {
                Esp32WsMessage l_wsMsg;
                memset(&l_wsMsg, 0, sizeof(l_wsMsg));
                l_wsMsg.linkId = pResponse->linkId;
                l_wsMsg.dataLen = pResponse->dataLen;
                size_t l_copyLen = (pResponse->dataLen < sizeof(l_wsMsg.data) - 1) ?
                                   pResponse->dataLen : sizeof(l_wsMsg.data) - 1;
                memcpy(l_wsMsg.data, pResponse->data, l_copyLen);
                l_wsMsg.data[l_copyLen] = '\0';
                m_wsMessageCallback(&l_wsMsg);
            }
            break;

        case AtResponseType::UNKNOWN_LINE:
            // Debug: show unrecognized AT responses
            DEBUG_PRINTF("ESP32 UNKNOWN: '%s'\r\n", pResponse->data);
            break;

        default:
            // Unknown or unhandled response
            break;
    }
}

// =============================================================================
// Init Sequence
// =============================================================================
void CESP32::startInitSequence() {
    m_initStep = 1;
    m_retryCount = 0;
    m_currentCmd = Esp32CmdType::INIT_AT_TEST;
    sendCommand("AT");
}

void CESP32::advanceInitSequence() {
    m_retryCount = 0;

    switch (m_initStep) {
        case 1:  // AT test passed
            m_initStep = 2;
            m_currentCmd = Esp32CmdType::INIT_ECHO_OFF;
            sendCommand("ATE0");
            break;

        case 2:  // Echo off done
            m_initStep = 3;
            m_currentCmd = Esp32CmdType::INIT_SYSLOG;
            sendCommand("AT+SYSLOG=1");
            break;

        case 3:  // Syslog done (or skipped)
            m_initStep = 4;
            m_currentCmd = Esp32CmdType::INIT_GET_VERSION;
            sendCommand("AT+GMR");
            break;

        case 4:  // Version done
            m_initStep = 5;
            m_currentCmd = Esp32CmdType::INIT_SET_MODE;
            sendCommand("AT+CWMODE=1");
            break;

        case 5:  // Mode set done
            m_initStep = 6;
            m_currentCmd = Esp32CmdType::INIT_SSL_CONFIG;
            // Disable SSL certificate verification for self-signed certs
            // Single connection mode (CIPMUX=0): auth_mode=0 = no cert verification
            sendCommand("AT+CIPSSLCCONF=0");
            break;

        case 6:  // SSL config done
            // DEBUG_PRINTF("ESP32: init complete\r\n");  // Verbose
            m_initStep = 0;
            m_currentCmd = Esp32CmdType::NONE;
            setState(Esp32State::READY);
            break;
    }
}

void CESP32::handleInitializing() {
    // Wait for "ready" or timeout
    if (m_initStep == 0) {
        if (getElapsedMs() > ESP32_POWER_ON_DELAY_MS + 1000) {
            // No "ready" received, try AT command anyway
            // DEBUG_PRINTF("ESP32: no 'ready', trying AT...\r\n");  // Verbose
            startInitSequence();
        }
        return;
    }

    // Check timeout for current command
    if (m_currentCmd != Esp32CmdType::NONE && getElapsedMs() > ESP32_CMD_TIMEOUT_MS) {
        m_retryCount++;
        if (m_retryCount >= 3) {
            DEBUG_PRINTF("ESP32: init failed (step %d)\r\n", m_initStep);
            m_lastError = Esp32Error::TIMEOUT;
            setState(Esp32State::ERROR_STATE);
        } else {
            // Retry current step
            // DEBUG_PRINTF("ESP32: init retry %d (step %d)\r\n", m_retryCount, m_initStep);  // Verbose
            switch (m_currentCmd) {
                case Esp32CmdType::INIT_AT_TEST:
                    sendCommand("AT");
                    break;
                case Esp32CmdType::INIT_ECHO_OFF:
                    sendCommand("ATE0");
                    break;
                case Esp32CmdType::INIT_SYSLOG:
                case Esp32CmdType::INIT_SSL_CONFIG:
                    // Skip syslog/ssl on timeout
                    advanceInitSequence();
                    break;
                case Esp32CmdType::INIT_GET_VERSION:
                    sendCommand("AT+GMR");
                    break;
                case Esp32CmdType::INIT_SET_MODE:
                    sendCommand("AT+CWMODE=1");
                    break;
                default:
                    break;
            }
        }
    }
}

// =============================================================================
// WiFi Connection
// =============================================================================
bool CESP32::connectWifi(const char* pSsid, const char* pPassword) {
    if (m_state != Esp32State::READY && m_state != Esp32State::CONNECTED) {
        DEBUG_PRINTF("ESP32: cannot connect, state=%d\r\n", (int)m_state);
        return false;
    }

    if (pSsid == nullptr || strlen(pSsid) == 0) {
        return false;
    }

    // Store credentials
    strncpy(m_ssid, pSsid, sizeof(m_ssid) - 1);
    if (pPassword != nullptr) {
        strncpy(m_password, pPassword, sizeof(m_password) - 1);
    } else {
        m_password[0] = '\0';
    }

    // DEBUG_PRINTF("ESP32: connecting to '%s'\r\n", m_ssid);  // Verbose

    setState(Esp32State::CONNECTING_WIFI);
    m_currentCmd = Esp32CmdType::WIFI_CONNECT;
    m_retryCount = 0;

    sendCommandF("AT+CWJAP=\"%s\",\"%s\"", m_ssid, m_password);

    return true;
}

void CESP32::disconnectWifi() {
    sendCommand("AT+CWQAP");
    m_wifiInfo.connected = false;
    m_wifiInfo.ip[0] = '\0';
    setState(Esp32State::READY);
}

void CESP32::handleConnectingWifi() {
    // Check for timeout
    if (getElapsedMs() > ESP32_WIFI_TIMEOUT_MS) {
        DEBUG_PRINTF("ESP32: WiFi connect timeout\r\n");
        m_lastError = Esp32Error::WIFI_CONNECT_FAILED;
        m_currentCmd = Esp32CmdType::NONE;
        setState(Esp32State::READY);
    }
}

void CESP32::handleConnected() {
    // Monitor for disconnection (handled in handleResponse)
    // Ready for HTTP requests
}

// =============================================================================
// HTTP Methods
// =============================================================================
bool CESP32::httpGet(const char* pHost, uint16_t port, const char* pPath,
                     const char* pAuthToken) {
    if (m_state != Esp32State::CONNECTED) {
        DEBUG_PRINTF("ESP32: cannot HTTP, not connected\r\n");
        return false;
    }

    // Clear previous response
    memset(&m_httpResponse, 0, sizeof(m_httpResponse));

    // Build AT+HTTPCLIENT command
    // opt: 1=HEAD, 2=GET, 3=POST, 4=PUT, 5=DELETE
    // content-type: 0=application/x-www-form-urlencoded, 1=application/json
    // transport_type: 1=HTTP, 2=HTTPS

    int l_transportType = (port == 443) ? 2 : 1;
    const char* l_protocol = (port == 443) ? "https" : "http";

    if (pAuthToken != nullptr && strlen(pAuthToken) > 0) {
        sendCommandF("AT+HTTPCLIENT=2,0,\"%s://%s:%d%s\",,,%d,\"Authorization: Bearer %s\"",
                     l_protocol, pHost, port, pPath, l_transportType, pAuthToken);
    } else {
        sendCommandF("AT+HTTPCLIENT=2,0,\"%s://%s:%d%s\",,,%d",
                     l_protocol, pHost, port, pPath, l_transportType);
    }

    setState(Esp32State::BUSY);
    m_currentCmd = Esp32CmdType::HTTP_CLIENT;
    m_retryCount = 0;

    return true;
}

bool CESP32::httpPost(const char* pHost, uint16_t port, const char* pPath,
                      const char* pBody, const char* pAuthToken) {
    if (m_state != Esp32State::CONNECTED) {
        DEBUG_PRINTF("ESP32: cannot HTTP, not connected\r\n");
        return false;
    }

    // Clear previous response and socket request
    memset(&m_httpResponse, 0, sizeof(m_httpResponse));
    memset(&m_socketRequest, 0, sizeof(m_socketRequest));

    // Store request info for socket-based HTTP
    strncpy(m_socketRequest.host, pHost, sizeof(m_socketRequest.host) - 1);
    m_socketRequest.port = port;
    strncpy(m_socketRequest.path, pPath, sizeof(m_socketRequest.path) - 1);
    if (pBody != nullptr) {
        strncpy(m_socketRequest.body, pBody, sizeof(m_socketRequest.body) - 1);
    }
    if (pAuthToken != nullptr) {
        strncpy(m_socketRequest.authToken, pAuthToken, sizeof(m_socketRequest.authToken) - 1);
    }
    m_socketRequest.isPost = true;
    m_socketRequest.useSsl = (port == 443);

    // Start socket connection
    const char* l_connType = m_socketRequest.useSsl ? "SSL" : "TCP";
    sendCommandF("AT+CIPSTART=\"%s\",\"%s\",%d", l_connType, pHost, port);

    setState(Esp32State::BUSY);
    m_currentCmd = Esp32CmdType::SOCKET_START;
    m_retryCount = 0;

    // DEBUG_PRINTF("ESP32: socket POST to %s:%d%s\r\n", pHost, port, pPath);  // Verbose
    return true;
}

void CESP32::handleBusy() {
    // Check timeout
    if (getElapsedMs() > ESP32_HTTP_TIMEOUT_MS) {
        // HTTP socket timeout
        if (m_currentCmd >= Esp32CmdType::SOCKET_START &&
            m_currentCmd <= Esp32CmdType::SOCKET_WAIT_RESPONSE) {
            DEBUG_PRINTF("ESP32: HTTP timeout (cmd=%d)\r\n", (int)m_currentCmd);
            sendCommand("AT+CIPCLOSE");
            completeHttpRequest(false, 0, nullptr, 0);
            m_lastError = Esp32Error::TIMEOUT;
        }
        // WebSocket timeout
        else if (m_currentCmd >= Esp32CmdType::WS_OPEN &&
                 m_currentCmd <= Esp32CmdType::WS_SEND_DATA) {
            DEBUG_PRINTF("ESP32: WebSocket timeout (cmd=%d)\r\n", (int)m_currentCmd);
            bool l_wasConnecting = (m_currentCmd == Esp32CmdType::WS_OPEN);
            if (m_wsState == Esp32WsState::CONNECTING) {
                // Try to close in case partially connected
                sendCommand("AT+WSCLOSE=0");
            }
            m_wsState = Esp32WsState::ERROR_STATE;
            m_currentCmd = Esp32CmdType::NONE;
            setState(Esp32State::CONNECTED);
            m_lastError = Esp32Error::TIMEOUT;
            if (l_wasConnecting && m_wsConnectCallback != nullptr) {
                m_wsConnectCallback(false);
            }
        }
        // HTTP client timeout
        else if (m_currentCmd == Esp32CmdType::HTTP_CLIENT) {
            DEBUG_PRINTF("ESP32: HTTP timeout (cmd=%d)\r\n", (int)m_currentCmd);
            completeHttpRequest(false, 0, nullptr, 0);
            m_lastError = Esp32Error::TIMEOUT;
        }
    }
}

// =============================================================================
// Socket HTTP Helpers
// =============================================================================
size_t CESP32::buildRawHttpRequest() {
    // Build raw HTTP request in m_socketHttpBuffer
    int l_offset = 0;

    // Request line
    const char* l_method = m_socketRequest.isPost ? "POST" : "GET";
    l_offset = snprintf(m_socketHttpBuffer, sizeof(m_socketHttpBuffer),
                        "%s %s HTTP/1.1\r\n", l_method, m_socketRequest.path);

    // Host header
    l_offset += snprintf(m_socketHttpBuffer + l_offset,
                         sizeof(m_socketHttpBuffer) - l_offset,
                         "Host: %s:%d\r\n",
                         m_socketRequest.host, m_socketRequest.port);

    // Content-Type and Content-Length for POST
    if (m_socketRequest.isPost && m_socketRequest.body[0] != '\0') {
        size_t l_bodyLen = strlen(m_socketRequest.body);
        l_offset += snprintf(m_socketHttpBuffer + l_offset,
                             sizeof(m_socketHttpBuffer) - l_offset,
                             "Content-Type: application/json\r\n"
                             "Content-Length: %d\r\n",
                             (int)l_bodyLen);
    }

    // Authorization header if token present
    if (m_socketRequest.authToken[0] != '\0') {
        l_offset += snprintf(m_socketHttpBuffer + l_offset,
                             sizeof(m_socketHttpBuffer) - l_offset,
                             "Authorization: Bearer %s\r\n",
                             m_socketRequest.authToken);
    }

    // Connection close
    l_offset += snprintf(m_socketHttpBuffer + l_offset,
                         sizeof(m_socketHttpBuffer) - l_offset,
                         "Connection: close\r\n");

    // Empty line (end of headers)
    l_offset += snprintf(m_socketHttpBuffer + l_offset,
                         sizeof(m_socketHttpBuffer) - l_offset,
                         "\r\n");

    // Body for POST
    if (m_socketRequest.isPost && m_socketRequest.body[0] != '\0') {
        l_offset += snprintf(m_socketHttpBuffer + l_offset,
                             sizeof(m_socketHttpBuffer) - l_offset,
                             "%s", m_socketRequest.body);
    }

    m_socketHttpLen = (size_t)l_offset;
    // DEBUG_PRINTF("ESP32: HTTP request built (%d bytes)\r\n", (int)m_socketHttpLen);  // Verbose
    return m_socketHttpLen;
}

void CESP32::completeHttpRequest(bool success, uint16_t statusCode,
                                  const char* pBody, size_t bodyLen) {
    m_httpResponse.success = success;
    m_httpResponse.statusCode = statusCode;

    if (pBody != nullptr && bodyLen > 0) {
        size_t l_copyLen = (bodyLen < sizeof(m_httpResponse.body) - 1) ?
                           bodyLen : sizeof(m_httpResponse.body) - 1;
        memcpy(m_httpResponse.body, pBody, l_copyLen);
        m_httpResponse.body[l_copyLen] = '\0';
        m_httpResponse.bodyLen = l_copyLen;
    } else {
        m_httpResponse.body[0] = '\0';
        m_httpResponse.bodyLen = 0;
    }

    if (success) {
        DEBUG_PRINTF("ESP32: data sent OK\r\n");
    }

    m_currentCmd = Esp32CmdType::NONE;
    setState(Esp32State::CONNECTED);

    // Invoke callback
    if (m_httpCallback != nullptr) {
        m_httpCallback(&m_httpResponse);
    }
}

// =============================================================================
// WebSocket Methods
// =============================================================================
bool CESP32::wsConnect(const char* pHost, uint16_t port, const char* pPath) {
    if (m_state != Esp32State::CONNECTED) {
        DEBUG_PRINTF("ESP32: cannot WS connect, not connected\r\n");
        return false;
    }

    if (m_wsState == Esp32WsState::CONNECTED) {
        DEBUG_PRINTF("ESP32: WebSocket already connected\r\n");
        return false;
    }

    if (pHost == nullptr || pPath == nullptr) {
        return false;
    }

    // Store connection info
    strncpy(m_wsHost, pHost, sizeof(m_wsHost) - 1);
    m_wsPort = port;
    strncpy(m_wsPath, pPath, sizeof(m_wsPath) - 1);

    // Build WebSocket URL
    // AT+WSOPEN=<link_id>,<url>
    // link_id: 0-4
    const char* l_protocol = (port == 443) ? "wss" : "ws";

    DEBUG_PRINTF("ESP32: WS connecting to %s://%s:%d%s\r\n",
                 l_protocol, pHost, port, pPath);

    sendCommandF("AT+WSOPEN=0,\"%s://%s:%d%s\"", l_protocol, pHost, port, pPath);

    m_wsState = Esp32WsState::CONNECTING;
    setState(Esp32State::BUSY);
    m_currentCmd = Esp32CmdType::WS_OPEN;
    m_stateStartTime = to_ms_since_boot(get_absolute_time());

    return true;
}

bool CESP32::wsSend(const char* pData, size_t len) {
    if (m_wsState != Esp32WsState::CONNECTED) {
        DEBUG_PRINTF("ESP32: cannot WS send, not connected\r\n");
        return false;
    }

    if (m_state == Esp32State::BUSY) {
        DEBUG_PRINTF("ESP32: cannot WS send, busy\r\n");
        return false;
    }

    if (pData == nullptr || len == 0) {
        return false;
    }

    // Limit to buffer size
    if (len > sizeof(m_wsSendBuffer) - 1) {
        len = sizeof(m_wsSendBuffer) - 1;
    }

    // Copy data to send buffer
    memcpy(m_wsSendBuffer, pData, len);
    m_wsSendBuffer[len] = '\0';
    m_wsSendLen = len;

    // AT+WSSEND=<link_id>,<length>
    sendCommandF("AT+WSSEND=0,%d", (int)len);

    setState(Esp32State::BUSY);
    m_currentCmd = Esp32CmdType::WS_SEND_REQ;
    m_stateStartTime = to_ms_since_boot(get_absolute_time());

    return true;
}

void CESP32::wsClose() {
    if (m_wsState == Esp32WsState::DISCONNECTED) {
        return;
    }

    DEBUG_PRINTF("ESP32: closing WebSocket\r\n");

    // AT+WSCLOSE=<link_id>
    sendCommand("AT+WSCLOSE=0");

    m_currentCmd = Esp32CmdType::WS_CLOSE;
    m_stateStartTime = to_ms_since_boot(get_absolute_time());
}
