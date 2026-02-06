/**
 * @file CAtParser.h
 * @brief AT command response parser with binary mode support
 *
 * Centralized parsing of ESP-AT responses. Handles both line-based
 * responses and binary data modes (+IPD, +HTTPCLIENT).
 */

#ifndef CATPARSER_H
#define CATPARSER_H

#include <stdint.h>
#include <stddef.h>

// =============================================================================
// Configuration
// =============================================================================
#define AT_RESPONSE_DATA_SIZE   512     // Max response data size
#define AT_LINE_BUFFER_SIZE     256     // Line buffer size
#define AT_RESPONSE_QUEUE_SIZE  16      // Max queued responses (increased for safety)

// =============================================================================
// Response Types
// =============================================================================
enum class AtResponseType : uint8_t {
    NONE = 0,

    // Standard responses
    OK,                     // "OK"
    ERROR,                  // "ERROR" or "+CME ERROR:"
    READY,                  // "ready"
    BUSY,                   // "busy p..."

    // WiFi events
    WIFI_CONNECTED,         // "WIFI CONNECTED"
    WIFI_GOT_IP,            // "WIFI GOT IP"
    WIFI_DISCONNECT,        // "WIFI DISCONNECT"

    // IP information
    CIFSR_STAIP,            // +CIFSR:STAIP,"x.x.x.x"
    CIFSR_STAMAC,           // +CIFSR:STAMAC,"..."

    // Socket events
    CONNECT,                // "CONNECT" or "x,CONNECT"
    CLOSED,                 // "CLOSED" or "x,CLOSED"
    SEND_OK,                // "SEND OK"
    SEND_FAIL,              // "SEND FAIL"
    PROMPT,                 // ">" (ready to send data)

    // Data responses
    IPD_DATA,               // +IPD,<len>:<data>
    HTTPCLIENT_DATA,        // +HTTPCLIENT:<len>,<data>

    // WebSocket events
    WS_CONNECTED,           // +WS_CONNECTED:<link_id>
    WS_CLOSED,              // +WS_CLOSED:<link_id>
    WS_DATA,                // +WS_DATA:<link_id>,<len>:<data>

    // Version info
    AT_VERSION,             // AT version:...
    SDK_VERSION,            // SDK version:...

    // Unknown line (stored in data)
    UNKNOWN_LINE
};

// =============================================================================
// Response Structure
// =============================================================================
struct AtResponse {
    AtResponseType type;
    char data[AT_RESPONSE_DATA_SIZE];   // Response data (IP, body, etc.)
    size_t dataLen;                     // Data length
    uint16_t statusCode;                // HTTP status code (for HTTPCLIENT)
    int8_t linkId;                      // Link ID for multi-connection
};

// =============================================================================
// Parser Mode
// =============================================================================
enum class AtParserMode : uint8_t {
    LINE_MODE,              // Normal line-by-line parsing
    BINARY_IPD,             // Receiving +IPD binary data
    BINARY_HTTPCLIENT,      // Receiving +HTTPCLIENT binary data
    BINARY_WSDATA           // Receiving +WSDATA binary data
};

// =============================================================================
// CAtParser Class
// =============================================================================
class CAtParser {
public:
    /**
     * @brief Constructor
     */
    CAtParser();

    /**
     * @brief Reset parser state
     */
    void reset();

    /**
     * @brief Feed raw data to the parser
     * @param pData Data bytes
     * @param len Number of bytes
     *
     * Call this with data received from UART. Parser will
     * extract complete responses and queue them.
     */
    void feed(const char* pData, size_t len);

    /**
     * @brief Feed a single byte
     * @param byte The byte to feed
     */
    void feedByte(char byte);

    /**
     * @brief Check if responses are available
     * @return true if at least one response is queued
     */
    bool hasResponse() const;

    /**
     * @brief Get the next response
     * @param pResponse Output response structure
     * @return true if a response was retrieved, false if queue empty
     */
    bool getResponse(AtResponse* pResponse);

    /**
     * @brief Peek at the next response without removing it
     * @param pResponse Output response structure
     * @return true if a response is available
     */
    bool peekResponse(AtResponse* pResponse) const;

    /**
     * @brief Get current parser mode
     */
    AtParserMode getMode() const { return m_mode; }

    /**
     * @brief Check if in binary mode
     */
    bool isInBinaryMode() const {
        return m_mode == AtParserMode::BINARY_IPD ||
               m_mode == AtParserMode::BINARY_HTTPCLIENT ||
               m_mode == AtParserMode::BINARY_WSDATA;
    }

    /**
     * @brief Get binary mode progress
     * @param pExpected Output: expected bytes
     * @param pReceived Output: received bytes
     */
    void getBinaryProgress(size_t* pExpected, size_t* pReceived) const;

    /**
     * @brief Get and clear overflow count
     * @return Number of dropped responses since last call
     */
    uint32_t getAndClearOverflowCount();

private:
    // Parser mode
    AtParserMode m_mode;

    // Line buffer
    char m_lineBuffer[AT_LINE_BUFFER_SIZE];
    size_t m_lineIndex;

    // Binary mode state
    size_t m_binaryExpected;
    size_t m_binaryReceived;
    uint16_t m_binaryStatusCode;    // HTTP status code for HTTPCLIENT

    // Response queue (circular)
    AtResponse m_responseQueue[AT_RESPONSE_QUEUE_SIZE];
    uint8_t m_queueHead;
    uint8_t m_queueTail;
    uint32_t m_overflowCount;       // Count of dropped responses

    // Current response being built (for binary data)
    AtResponse m_currentResponse;

    // Private methods
    void processLineBuffer();
    void parseLine(const char* pLine, size_t len);
    void enterBinaryMode(AtParserMode mode, size_t expectedLen, uint16_t statusCode = 0);
    void exitBinaryMode();
    void processBinaryByte(char byte);
    void queueResponse(const AtResponse* pResponse);

    // Line parsing helpers
    bool parseIpdHeader(const char* pLine, size_t len);
    bool parseHttpClientHeader(const char* pLine, size_t len);
    bool parseCifsrStaip(const char* pLine, size_t len);
    bool parseCifsrStamac(const char* pLine, size_t len);
    bool parseWsConnected(const char* pLine, size_t len);
    bool parseWsClosed(const char* pLine, size_t len);
    bool parseWsDataHeader(const char* pLine, size_t len);
};

#endif // CATPARSER_H
