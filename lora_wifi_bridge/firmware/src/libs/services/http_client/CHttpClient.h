/**
 * @file CHttpClient.h
 * @brief HTTP Client for ESP32 AT commands
 *
 * Queue-based async HTTP client using CESP32 driver.
 * Supports Bearer token authentication.
 */

#ifndef CHTTPCLIENT_H
#define CHTTPCLIENT_H

#include <stdint.h>
#include <stddef.h>
#include "CESP32.h"
#include "FreeRTOS.h"
#include "queue.h"

// =============================================================================
// Configuration
// =============================================================================
#define HTTP_REQUEST_QUEUE_SIZE     8       // Max pending requests
#define HTTP_AUTH_TOKEN_MAX_LEN     256     // Max Bearer token length
#define HTTP_URL_MAX_LEN            128     // Max URL path length
#define HTTP_BODY_MAX_LEN           512     // Max request body length

// =============================================================================
// HTTP Methods
// =============================================================================
enum class HttpMethod : uint8_t {
    GET = 0,
    POST,
    PUT,
    DELETE_METHOD
};

// =============================================================================
// HTTP Request Structure (for queue)
// =============================================================================
struct HttpRequest {
    char host[64];              ///< Target host
    uint16_t port;              ///< Target port
    bool useSsl;                ///< Use HTTPS
    HttpMethod method;          ///< HTTP method
    char path[HTTP_URL_MAX_LEN];       ///< URL path
    char body[HTTP_BODY_MAX_LEN];      ///< Request body (for POST)
    size_t bodyLen;                    ///< Body length
    void (*callback)(const Esp32HttpResponse*);  ///< Response callback
};

// =============================================================================
// HTTP Client State
// =============================================================================
enum class HttpClientState : uint8_t {
    IDLE = 0,           ///< Ready for requests
    CONNECTING,         ///< Opening socket
    SENDING,            ///< Sending request
    WAITING_RESPONSE,   ///< Waiting for response
    PROCESSING,         ///< Processing response
    ERROR_STATE         ///< Error occurred
};

/**
 * @class CHttpClient
 * @brief Queue-based HTTP client using ESP32
 */
class CHttpClient {
public:
    /**
     * @brief Constructor
     * @param pEsp32 Pointer to ESP32 driver
     */
    explicit CHttpClient(CESP32* pEsp32);

    /**
     * @brief Initialize the HTTP client
     * @return true if successful
     */
    bool init();

    /**
     * @brief Update function - call periodically from task
     */
    void update();

    /**
     * @brief Check if client is idle
     */
    bool isIdle() const { return m_state == HttpClientState::IDLE; }

    /**
     * @brief Check if client is busy
     */
    bool isBusy() const { return m_state != HttpClientState::IDLE; }

    // =========================================================================
    // Token Authentication
    // =========================================================================

    /**
     * @brief Set Bearer token for authentication
     * @param pToken Token string
     */
    void setAuthToken(const char* pToken);

    /**
     * @brief Get current auth token
     */
    const char* getAuthToken() const { return m_authToken; }

    /**
     * @brief Check if authenticated (has token)
     */
    bool isAuthenticated() const { return m_authToken[0] != '\0'; }

    /**
     * @brief Clear auth token
     */
    void clearAuthToken();

    // =========================================================================
    // HTTP Methods
    // =========================================================================

    /**
     * @brief Queue a GET request
     * @param pHost Target host
     * @param port Target port
     * @param pPath URL path
     * @param callback Response callback
     * @param useSsl Use HTTPS
     * @return true if queued successfully
     */
    bool get(const char* pHost, uint16_t port, const char* pPath,
             void (*callback)(const Esp32HttpResponse*), bool useSsl = true);

    /**
     * @brief Queue a POST request
     * @param pHost Target host
     * @param port Target port
     * @param pPath URL path
     * @param pBody Request body (JSON)
     * @param callback Response callback
     * @param useSsl Use HTTPS
     * @return true if queued successfully
     */
    bool post(const char* pHost, uint16_t port, const char* pPath,
              const char* pBody, void (*callback)(const Esp32HttpResponse*),
              bool useSsl = true);

    /**
     * @brief Authenticate with username/password
     * @param pHost API host
     * @param port API port
     * @param pUsername Username
     * @param pPassword Password
     * @param callback Response callback (will receive token in body)
     * @param useSsl Use HTTPS
     * @return true if auth request queued
     */
    bool authenticate(const char* pHost, uint16_t port,
                      const char* pUsername, const char* pPassword,
                      void (*callback)(const Esp32HttpResponse*),
                      bool useSsl = true);

    /**
     * @brief Get number of pending requests
     */
    size_t getPendingCount() const;

private:
    CESP32* m_pEsp32;
    HttpClientState m_state;
    QueueHandle_t m_requestQueue;

    // Static queue allocation
    StaticQueue_t m_requestQueueBuffer;
    uint8_t m_requestQueueStorage[HTTP_REQUEST_QUEUE_SIZE * sizeof(HttpRequest)];

    // Current request
    HttpRequest m_currentRequest;
    bool m_hasCurrentRequest;

    // Auth token
    char m_authToken[HTTP_AUTH_TOKEN_MAX_LEN];

    // HTTP request buffer
    char m_httpRequestBuffer[ESP32_HTTP_BUFFER_SIZE];

    // Private methods
    bool queueRequest(const HttpRequest* pRequest);
    void processNextRequest();
    void buildHttpRequest();
    void onSocketResponse(const Esp32HttpResponse* pResponse);

    // Static callback wrapper
    static CHttpClient* s_pInstance;
    static void staticHttpCallback(const Esp32HttpResponse* pResponse);
};

#endif // CHTTPCLIENT_H
