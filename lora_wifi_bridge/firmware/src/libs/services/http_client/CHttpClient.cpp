/**
 * @file CHttpClient.cpp
 * @brief HTTP Client implementation
 */

#include "CHttpClient.h"
#include "config.h"
#include "libs/utils/debug/debug_config.h"
#include <string.h>
#include <stdio.h>

// Static instance for callback
CHttpClient* CHttpClient::s_pInstance = nullptr;

// =============================================================================
// Constructor
// =============================================================================
CHttpClient::CHttpClient(CESP32* pEsp32)
    : m_pEsp32(pEsp32)
    , m_state(HttpClientState::IDLE)
    , m_requestQueue(nullptr)
    , m_hasCurrentRequest(false)
{
    memset(&m_currentRequest, 0, sizeof(m_currentRequest));
    memset(m_authToken, 0, sizeof(m_authToken));
    memset(m_httpRequestBuffer, 0, sizeof(m_httpRequestBuffer));
    s_pInstance = this;
}

// =============================================================================
// Initialization
// =============================================================================
bool CHttpClient::init() {
    // Create request queue (static allocation)
    m_requestQueue = xQueueCreateStatic(
        HTTP_REQUEST_QUEUE_SIZE,
        sizeof(HttpRequest),
        m_requestQueueStorage,
        &m_requestQueueBuffer
    );
    if (m_requestQueue == nullptr) {
        DEBUG_PRINTF("HTTP: queue create failed\r\n");
        return false;
    }

    // Set callback on ESP32
    m_pEsp32->setHttpCallback(staticHttpCallback);

    DEBUG_PRINTF("HTTP: client initialized\r\n");
    return true;
}

// =============================================================================
// Update
// =============================================================================
void CHttpClient::update() {
    switch (m_state) {
        case HttpClientState::IDLE:
            // Check for pending requests
            processNextRequest();
            break;

#if ESP32_USE_HTTPCLIENT
        case HttpClientState::WAITING_RESPONSE:
            // Response is handled by ESP32 callback (onSocketResponse)
            // Check if HTTP request completed
            if (!m_pEsp32->isHttpBusy()) {
                // Back to idle after response
                m_state = HttpClientState::IDLE;
                m_hasCurrentRequest = false;
            }
            break;

        case HttpClientState::CONNECTING:
        case HttpClientState::SENDING:
            // Not used with AT+HTTPCLIENT
            break;
#else
        case HttpClientState::CONNECTING:
            // Waiting for socket to open
            if (m_pEsp32->isSocketOpen()) {
                DEBUG_PRINTF("HTTP: socket open, sending request\r\n");
                buildHttpRequest();
                m_pEsp32->socketSend(m_httpRequestBuffer, strlen(m_httpRequestBuffer));
                m_state = HttpClientState::SENDING;
            } else if (!m_pEsp32->isSocketBusy()) {
                // Socket failed to open
                DEBUG_PRINTF("HTTP: socket connect failed\r\n");
                m_state = HttpClientState::ERROR_STATE;

                // Invoke callback with error
                if (m_currentRequest.callback != nullptr) {
                    Esp32HttpResponse l_errorResponse;
                    memset(&l_errorResponse, 0, sizeof(l_errorResponse));
                    l_errorResponse.success = false;
                    l_errorResponse.statusCode = 0;
                    m_currentRequest.callback(&l_errorResponse);
                }
                m_hasCurrentRequest = false;
                m_state = HttpClientState::IDLE;
            }
            break;

        case HttpClientState::SENDING:
            // Waiting for send complete (handled by ESP32 state machine)
            if (m_pEsp32->getState() == Esp32State::WAITING_RESPONSE) {
                m_state = HttpClientState::WAITING_RESPONSE;
            } else if (!m_pEsp32->isSocketBusy() && !m_pEsp32->isSocketOpen()) {
                // Send failed - invoke callback with error
                DEBUG_PRINTF("HTTP: send failed\r\n");
                if (m_currentRequest.callback != nullptr) {
                    Esp32HttpResponse l_errorResponse;
                    memset(&l_errorResponse, 0, sizeof(l_errorResponse));
                    l_errorResponse.success = false;
                    l_errorResponse.statusCode = 0;
                    m_currentRequest.callback(&l_errorResponse);
                }
                m_state = HttpClientState::IDLE;
                m_hasCurrentRequest = false;
            }
            break;

        case HttpClientState::WAITING_RESPONSE:
            // Response is handled by callback
            // Check if socket closed (response received)
            if (!m_pEsp32->isSocketBusy() && !m_pEsp32->isSocketOpen()) {
                // Back to idle after response
                m_state = HttpClientState::IDLE;
                m_hasCurrentRequest = false;
            }
            break;
#endif

        case HttpClientState::PROCESSING:
        case HttpClientState::ERROR_STATE:
            m_state = HttpClientState::IDLE;
            m_hasCurrentRequest = false;
            break;
    }
}

// =============================================================================
// Token Management
// =============================================================================
void CHttpClient::setAuthToken(const char* pToken) {
    if (pToken == nullptr) {
        m_authToken[0] = '\0';
        return;
    }

    strncpy(m_authToken, pToken, sizeof(m_authToken) - 1);
    m_authToken[sizeof(m_authToken) - 1] = '\0';
    DEBUG_PRINTF("HTTP: token set (%d chars)\r\n", (int)strlen(m_authToken));
}

void CHttpClient::clearAuthToken() {
    memset(m_authToken, 0, sizeof(m_authToken));
}

// =============================================================================
// HTTP Methods
// =============================================================================
bool CHttpClient::get(const char* pHost, uint16_t port, const char* pPath,
                      void (*callback)(const Esp32HttpResponse*), bool useSsl) {
    HttpRequest l_request;
    memset(&l_request, 0, sizeof(l_request));

    strncpy(l_request.host, pHost, sizeof(l_request.host) - 1);
    l_request.port = port;
    l_request.useSsl = useSsl;
    l_request.method = HttpMethod::GET;
    strncpy(l_request.path, pPath, sizeof(l_request.path) - 1);
    l_request.bodyLen = 0;
    l_request.callback = callback;

    return queueRequest(&l_request);
}

bool CHttpClient::post(const char* pHost, uint16_t port, const char* pPath,
                       const char* pBody, void (*callback)(const Esp32HttpResponse*),
                       bool useSsl) {
    HttpRequest l_request;
    memset(&l_request, 0, sizeof(l_request));

    strncpy(l_request.host, pHost, sizeof(l_request.host) - 1);
    l_request.port = port;
    l_request.useSsl = useSsl;
    l_request.method = HttpMethod::POST;
    strncpy(l_request.path, pPath, sizeof(l_request.path) - 1);

    if (pBody != nullptr) {
        strncpy(l_request.body, pBody, sizeof(l_request.body) - 1);
        l_request.bodyLen = strlen(l_request.body);
    }

    l_request.callback = callback;

    return queueRequest(&l_request);
}

bool CHttpClient::authenticate(const char* pHost, uint16_t port,
                               const char* pUsername, const char* pPassword,
                               void (*callback)(const Esp32HttpResponse*),
                               bool useSsl) {
    // Build auth JSON body
    char l_authBody[256];
    snprintf(l_authBody, sizeof(l_authBody),
             "{\"username\":\"%s\",\"password\":\"%s\"}",
             pUsername, pPassword);

    DEBUG_PRINTF("HTTP: authenticating as '%s'\r\n", pUsername);

    return post(pHost, port, API_AUTH_PATH, l_authBody, callback, useSsl);
}

// =============================================================================
// Private Methods
// =============================================================================
bool CHttpClient::queueRequest(const HttpRequest* pRequest) {
    if (m_requestQueue == nullptr) {
        return false;
    }

    if (xQueueSend(m_requestQueue, pRequest, 0) != pdTRUE) {
        DEBUG_PRINTF("HTTP: queue full\r\n");
        return false;
    }

    DEBUG_PRINTF("HTTP: request queued (%s %s)\r\n",
                 pRequest->method == HttpMethod::GET ? "GET" : "POST",
                 pRequest->path);
    return true;
}

void CHttpClient::processNextRequest() {
    if (m_hasCurrentRequest) {
        return;  // Already processing a request
    }

    if (!m_pEsp32->isConnected()) {
        return;  // WiFi not connected
    }

    // Try to get next request from queue
    if (xQueueReceive(m_requestQueue, &m_currentRequest, 0) != pdTRUE) {
        return;  // No pending requests
    }

    m_hasCurrentRequest = true;
    DEBUG_PRINTF("HTTP: processing request to %s:%d%s\r\n",
                 m_currentRequest.host, m_currentRequest.port, m_currentRequest.path);

#if ESP32_USE_HTTPCLIENT
    // Use AT+HTTPCLIENT directly
    bool l_result = false;
    const char* l_pToken = (m_authToken[0] != '\0') ? m_authToken : nullptr;

    if (m_currentRequest.method == HttpMethod::GET) {
        l_result = m_pEsp32->httpGet(m_currentRequest.host, m_currentRequest.port,
                                      m_currentRequest.path, l_pToken);
    } else if (m_currentRequest.method == HttpMethod::POST) {
        const char* l_pBody = (m_currentRequest.bodyLen > 0) ? m_currentRequest.body : nullptr;
        l_result = m_pEsp32->httpPost(m_currentRequest.host, m_currentRequest.port,
                                       m_currentRequest.path, l_pBody, l_pToken);
    }

    if (l_result) {
        m_state = HttpClientState::WAITING_RESPONSE;
    } else {
        DEBUG_PRINTF("HTTP: failed to start HTTP request\r\n");
        m_state = HttpClientState::ERROR_STATE;
        m_hasCurrentRequest = false;

        // Invoke callback with error
        if (m_currentRequest.callback != nullptr) {
            Esp32HttpResponse l_errorResponse;
            memset(&l_errorResponse, 0, sizeof(l_errorResponse));
            l_errorResponse.success = false;
            m_currentRequest.callback(&l_errorResponse);
        }
    }
#else
    // Use socket-based connection
    if (m_pEsp32->socketConnect(m_currentRequest.host, m_currentRequest.port,
                                 m_currentRequest.useSsl)) {
        m_state = HttpClientState::CONNECTING;
    } else {
        DEBUG_PRINTF("HTTP: failed to start connection\r\n");
        m_state = HttpClientState::ERROR_STATE;
        m_hasCurrentRequest = false;

        // Invoke callback with error
        if (m_currentRequest.callback != nullptr) {
            Esp32HttpResponse l_errorResponse;
            memset(&l_errorResponse, 0, sizeof(l_errorResponse));
            l_errorResponse.success = false;
            m_currentRequest.callback(&l_errorResponse);
        }
    }
#endif
}

void CHttpClient::buildHttpRequest() {
    // Build HTTP request
    const char* l_methodStr = "GET";
    switch (m_currentRequest.method) {
        case HttpMethod::GET: l_methodStr = "GET"; break;
        case HttpMethod::POST: l_methodStr = "POST"; break;
        case HttpMethod::PUT: l_methodStr = "PUT"; break;
        case HttpMethod::DELETE_METHOD: l_methodStr = "DELETE"; break;
    }

    // Start with request line
    int l_offset = snprintf(m_httpRequestBuffer, sizeof(m_httpRequestBuffer),
                            "%s %s HTTP/1.1\r\n",
                            l_methodStr, m_currentRequest.path);

    // Host header
    l_offset += snprintf(m_httpRequestBuffer + l_offset,
                         sizeof(m_httpRequestBuffer) - l_offset,
                         "Host: %s:%d\r\n",
                         m_currentRequest.host, m_currentRequest.port);

    // Content-Type for POST
    if (m_currentRequest.method == HttpMethod::POST && m_currentRequest.bodyLen > 0) {
        l_offset += snprintf(m_httpRequestBuffer + l_offset,
                             sizeof(m_httpRequestBuffer) - l_offset,
                             "Content-Type: application/json\r\n");
        l_offset += snprintf(m_httpRequestBuffer + l_offset,
                             sizeof(m_httpRequestBuffer) - l_offset,
                             "Content-Length: %d\r\n",
                             (int)m_currentRequest.bodyLen);
    }

    // Authorization header if token present
    if (m_authToken[0] != '\0') {
        l_offset += snprintf(m_httpRequestBuffer + l_offset,
                             sizeof(m_httpRequestBuffer) - l_offset,
                             "Authorization: Bearer %s\r\n",
                             m_authToken);
    }

    // Connection close
    l_offset += snprintf(m_httpRequestBuffer + l_offset,
                         sizeof(m_httpRequestBuffer) - l_offset,
                         "Connection: close\r\n");

    // Empty line (end of headers)
    l_offset += snprintf(m_httpRequestBuffer + l_offset,
                         sizeof(m_httpRequestBuffer) - l_offset,
                         "\r\n");

    // Body for POST
    if (m_currentRequest.method == HttpMethod::POST && m_currentRequest.bodyLen > 0) {
        l_offset += snprintf(m_httpRequestBuffer + l_offset,
                             sizeof(m_httpRequestBuffer) - l_offset,
                             "%s", m_currentRequest.body);
    }

    DEBUG_PRINTF("HTTP: request built (%d bytes)\r\n", l_offset);
}

void CHttpClient::onSocketResponse(const Esp32HttpResponse* pResponse) {
    DEBUG_PRINTF("HTTP: response received (status=%d)\r\n",
                 pResponse ? pResponse->statusCode : 0);

    // Invoke user callback
    if (m_currentRequest.callback != nullptr) {
        m_currentRequest.callback(pResponse);
    }

    m_state = HttpClientState::IDLE;
    m_hasCurrentRequest = false;
}

// Static callback wrapper
void CHttpClient::staticHttpCallback(const Esp32HttpResponse* pResponse) {
    if (s_pInstance != nullptr) {
        s_pInstance->onSocketResponse(pResponse);
    }
}

size_t CHttpClient::getPendingCount() const {
    if (m_requestQueue == nullptr) {
        return 0;
    }
    return uxQueueMessagesWaiting(m_requestQueue);
}
