/**
 * @file CAtParser.cpp
 * @brief AT command response parser implementation
 */

#include "CAtParser.h"
#include "libs/utils/debug/debug_config.h"
#include <string.h>
#include <stdlib.h>

// =============================================================================
// Constructor
// =============================================================================
CAtParser::CAtParser()
    : m_mode(AtParserMode::LINE_MODE)
    , m_lineIndex(0)
    , m_binaryExpected(0)
    , m_binaryReceived(0)
    , m_binaryStatusCode(0)
    , m_queueHead(0)
    , m_queueTail(0)
    , m_overflowCount(0)
{
    memset(m_lineBuffer, 0, sizeof(m_lineBuffer));
    memset(&m_currentResponse, 0, sizeof(m_currentResponse));
    memset(m_responseQueue, 0, sizeof(m_responseQueue));
}

// =============================================================================
// Reset
// =============================================================================
void CAtParser::reset() {
    m_mode = AtParserMode::LINE_MODE;
    m_lineIndex = 0;
    m_binaryExpected = 0;
    m_binaryReceived = 0;
    m_binaryStatusCode = 0;
    m_queueHead = 0;
    m_queueTail = 0;
    m_overflowCount = 0;
    memset(m_lineBuffer, 0, sizeof(m_lineBuffer));
    memset(&m_currentResponse, 0, sizeof(m_currentResponse));
}

// =============================================================================
// Feed Data
// =============================================================================
void CAtParser::feed(const char* pData, size_t len) {
    if (pData == nullptr || len == 0) {
        return;
    }

    for (size_t i = 0; i < len; i++) {
        feedByte(pData[i]);
    }
}

void CAtParser::feedByte(char byte) {
    // Binary mode handling
    if (m_mode != AtParserMode::LINE_MODE) {
        processBinaryByte(byte);
        return;
    }

    // Line mode handling
    if (byte == '\n') {
        // End of line - process it
        m_lineBuffer[m_lineIndex] = '\0';
        if (m_lineIndex > 0) {
            // Remove trailing \r if present
            if (m_lineIndex > 0 && m_lineBuffer[m_lineIndex - 1] == '\r') {
                m_lineBuffer[m_lineIndex - 1] = '\0';
                m_lineIndex--;
            }
            parseLine(m_lineBuffer, m_lineIndex);
        }
        m_lineIndex = 0;
    } else if (byte == '>') {
        // Special case: '>' prompt (no newline)
        AtResponse l_response;
        memset(&l_response, 0, sizeof(l_response));
        l_response.type = AtResponseType::PROMPT;
        queueResponse(&l_response);
        m_lineIndex = 0;
    } else if (byte != '\r') {
        // Add to line buffer
        if (m_lineIndex < AT_LINE_BUFFER_SIZE - 1) {
            m_lineBuffer[m_lineIndex++] = byte;
        }
    }
}

// =============================================================================
// Response Queue Access
// =============================================================================
bool CAtParser::hasResponse() const {
    return m_queueHead != m_queueTail;
}

bool CAtParser::getResponse(AtResponse* pResponse) {
    if (pResponse == nullptr || m_queueHead == m_queueTail) {
        return false;
    }

    *pResponse = m_responseQueue[m_queueTail];
    m_queueTail = (m_queueTail + 1) % AT_RESPONSE_QUEUE_SIZE;
    return true;
}

bool CAtParser::peekResponse(AtResponse* pResponse) const {
    if (pResponse == nullptr || m_queueHead == m_queueTail) {
        return false;
    }

    *pResponse = m_responseQueue[m_queueTail];
    return true;
}

void CAtParser::getBinaryProgress(size_t* pExpected, size_t* pReceived) const {
    if (pExpected != nullptr) {
        *pExpected = m_binaryExpected;
    }
    if (pReceived != nullptr) {
        *pReceived = m_binaryReceived;
    }
}

uint32_t CAtParser::getAndClearOverflowCount() {
    uint32_t l_count = m_overflowCount;
    m_overflowCount = 0;
    return l_count;
}

// =============================================================================
// Queue Response
// =============================================================================
void CAtParser::queueResponse(const AtResponse* pResponse) {
    if (pResponse == nullptr) {
        return;
    }

    // Check if queue is full
    uint8_t l_nextHead = (m_queueHead + 1) % AT_RESPONSE_QUEUE_SIZE;
    if (l_nextHead == m_queueTail) {
        // Queue full - drop oldest and count overflow
        m_overflowCount++;
        DEBUG_PRINTF("AT: queue FULL (%lu dropped)\r\n", (unsigned long)m_overflowCount);
        m_queueTail = (m_queueTail + 1) % AT_RESPONSE_QUEUE_SIZE;
    }

    m_responseQueue[m_queueHead] = *pResponse;
    m_queueHead = l_nextHead;
}

// =============================================================================
// Line Parsing
// =============================================================================
void CAtParser::parseLine(const char* pLine, size_t len) {
    if (pLine == nullptr || len == 0) {
        return;
    }

    AtResponse l_response;
    memset(&l_response, 0, sizeof(l_response));

    // Check for standard responses
    if (strcmp(pLine, "OK") == 0) {
        l_response.type = AtResponseType::OK;
        queueResponse(&l_response);
        return;
    }

    if (strcmp(pLine, "ERROR") == 0 || strncmp(pLine, "+CME ERROR:", 11) == 0) {
        l_response.type = AtResponseType::ERROR;
        if (len > 11) {
            strncpy(l_response.data, pLine + 11, sizeof(l_response.data) - 1);
            l_response.dataLen = len - 11;
        }
        queueResponse(&l_response);
        return;
    }

    if (strcmp(pLine, "ready") == 0) {
        l_response.type = AtResponseType::READY;
        queueResponse(&l_response);
        return;
    }

    if (strncmp(pLine, "busy ", 5) == 0) {
        l_response.type = AtResponseType::BUSY;
        queueResponse(&l_response);
        return;
    }

    // WiFi events
    if (strcmp(pLine, "WIFI CONNECTED") == 0) {
        l_response.type = AtResponseType::WIFI_CONNECTED;
        queueResponse(&l_response);
        return;
    }

    if (strcmp(pLine, "WIFI GOT IP") == 0) {
        l_response.type = AtResponseType::WIFI_GOT_IP;
        queueResponse(&l_response);
        return;
    }

    if (strcmp(pLine, "WIFI DISCONNECT") == 0) {
        l_response.type = AtResponseType::WIFI_DISCONNECT;
        queueResponse(&l_response);
        return;
    }

    // Socket events
    if (strcmp(pLine, "CONNECT") == 0 || (len > 2 && pLine[1] == ',' && strncmp(pLine + 2, "CONNECT", 7) == 0)) {
        l_response.type = AtResponseType::CONNECT;
        if (pLine[0] >= '0' && pLine[0] <= '4') {
            l_response.linkId = pLine[0] - '0';
        } else {
            l_response.linkId = -1;
        }
        queueResponse(&l_response);
        return;
    }

    if (strcmp(pLine, "CLOSED") == 0 || (len > 2 && pLine[1] == ',' && strncmp(pLine + 2, "CLOSED", 6) == 0)) {
        l_response.type = AtResponseType::CLOSED;
        if (pLine[0] >= '0' && pLine[0] <= '4') {
            l_response.linkId = pLine[0] - '0';
        } else {
            l_response.linkId = -1;
        }
        queueResponse(&l_response);
        return;
    }

    if (strcmp(pLine, "SEND OK") == 0) {
        l_response.type = AtResponseType::SEND_OK;
        queueResponse(&l_response);
        return;
    }

    if (strcmp(pLine, "SEND FAIL") == 0) {
        l_response.type = AtResponseType::SEND_FAIL;
        queueResponse(&l_response);
        return;
    }

    // +CIFSR responses
    if (parseCifsrStaip(pLine, len)) {
        return;
    }

    if (parseCifsrStamac(pLine, len)) {
        return;
    }

    // +IPD binary data header
    if (parseIpdHeader(pLine, len)) {
        return;
    }

    // +HTTPCLIENT binary data header
    if (parseHttpClientHeader(pLine, len)) {
        return;
    }

    // WebSocket events
    if (parseWsConnected(pLine, len)) {
        return;
    }

    if (parseWsClosed(pLine, len)) {
        return;
    }

    if (parseWsDataHeader(pLine, len)) {
        return;
    }

    // Version info
    if (strncmp(pLine, "AT version:", 11) == 0) {
        l_response.type = AtResponseType::AT_VERSION;
        strncpy(l_response.data, pLine + 11, sizeof(l_response.data) - 1);
        l_response.dataLen = len - 11;
        queueResponse(&l_response);
        return;
    }

    if (strncmp(pLine, "SDK version:", 12) == 0) {
        l_response.type = AtResponseType::SDK_VERSION;
        strncpy(l_response.data, pLine + 12, sizeof(l_response.data) - 1);
        l_response.dataLen = len - 12;
        queueResponse(&l_response);
        return;
    }

    // Unknown line - store it
    l_response.type = AtResponseType::UNKNOWN_LINE;
    strncpy(l_response.data, pLine, sizeof(l_response.data) - 1);
    l_response.dataLen = len;
    queueResponse(&l_response);
}

// =============================================================================
// Binary Mode
// =============================================================================
void CAtParser::enterBinaryMode(AtParserMode mode, size_t expectedLen, uint16_t statusCode) {
    m_mode = mode;
    m_binaryExpected = expectedLen;
    m_binaryReceived = 0;
    m_binaryStatusCode = statusCode;

    // Initialize current response
    memset(&m_currentResponse, 0, sizeof(m_currentResponse));
    if (mode == AtParserMode::BINARY_IPD) {
        m_currentResponse.type = AtResponseType::IPD_DATA;
    } else if (mode == AtParserMode::BINARY_HTTPCLIENT) {
        m_currentResponse.type = AtResponseType::HTTPCLIENT_DATA;
    } else if (mode == AtParserMode::BINARY_WSDATA) {
        m_currentResponse.type = AtResponseType::WS_DATA;
    }
    m_currentResponse.statusCode = statusCode;
}

void CAtParser::exitBinaryMode() {
    // Queue the completed response
    m_currentResponse.dataLen = m_binaryReceived;
    queueResponse(&m_currentResponse);

    // Reset to line mode
    m_mode = AtParserMode::LINE_MODE;
    m_binaryExpected = 0;
    m_binaryReceived = 0;
    m_lineIndex = 0;
}

void CAtParser::processBinaryByte(char byte) {
    // Store byte if we have room
    if (m_binaryReceived < AT_RESPONSE_DATA_SIZE - 1) {
        m_currentResponse.data[m_binaryReceived] = byte;
    }
    m_binaryReceived++;

    // Check if we've received all expected bytes
    if (m_binaryReceived >= m_binaryExpected) {
        exitBinaryMode();
    }
}

// =============================================================================
// Header Parsing Helpers
// =============================================================================
bool CAtParser::parseIpdHeader(const char* pLine, size_t len) {
    // Format: +IPD,<len>:<data> or +IPD,<link_id>,<len>:<data>
    if (strncmp(pLine, "+IPD,", 5) != 0) {
        return false;
    }

    const char* pStart = pLine + 5;
    const char* pColon = strchr(pStart, ':');
    if (pColon == nullptr) {
        return false;
    }

    // Parse length (may have link_id before it)
    const char* pComma = strchr(pStart, ',');
    const char* pLenStart;
    int8_t l_linkId = -1;

    if (pComma != nullptr && pComma < pColon) {
        // Format: +IPD,<link_id>,<len>:<data>
        l_linkId = (int8_t)atoi(pStart);
        pLenStart = pComma + 1;
    } else {
        // Format: +IPD,<len>:<data>
        pLenStart = pStart;
    }

    size_t l_len = (size_t)atoi(pLenStart);
    if (l_len == 0 || l_len > AT_RESPONSE_DATA_SIZE) {
        return false;
    }

    // Enter binary mode
    enterBinaryMode(AtParserMode::BINARY_IPD, l_len);
    m_currentResponse.linkId = l_linkId;

    // Process any data after the colon (on same line)
    const char* pData = pColon + 1;
    size_t l_inlineLen = len - (pData - pLine);
    for (size_t i = 0; i < l_inlineLen && m_mode != AtParserMode::LINE_MODE; i++) {
        processBinaryByte(pData[i]);
    }

    // Add back the \r\n that was stripped by line-based reading.
    // The ESP32's +IPD byte count includes the trailing \r\n from the first line.
    // Note: This works for HTTP responses where the first \r\n is in the status line.
    // For binary data with multiple \r\n, the line-based reading may split incorrectly.
    // This is a known limitation - full fix would require byte-by-byte IPD detection.
    if (m_mode != AtParserMode::LINE_MODE) {
        processBinaryByte('\r');
        processBinaryByte('\n');
    }

    return true;
}

bool CAtParser::parseHttpClientHeader(const char* pLine, size_t len) {
    // Format: +HTTPCLIENT:<len>,<data>
    if (strncmp(pLine, "+HTTPCLIENT:", 12) != 0) {
        return false;
    }

    const char* pStart = pLine + 12;
    const char* pComma = strchr(pStart, ',');
    if (pComma == nullptr) {
        return false;
    }

    size_t l_len = (size_t)atoi(pStart);
    if (l_len == 0 || l_len > AT_RESPONSE_DATA_SIZE) {
        return false;
    }

    // Enter binary mode with status 200 (assumed success)
    enterBinaryMode(AtParserMode::BINARY_HTTPCLIENT, l_len, 200);

    // Process any data after the comma (on same line)
    const char* pData = pComma + 1;
    size_t l_inlineLen = len - (pData - pLine);
    for (size_t i = 0; i < l_inlineLen && m_mode != AtParserMode::LINE_MODE; i++) {
        processBinaryByte(pData[i]);
    }

    return true;
}

bool CAtParser::parseCifsrStaip(const char* pLine, size_t len) {
    // Format: +CIFSR:STAIP,"192.168.1.100"
    // Also handle without quotes: +CIFSR:STAIP,192.168.1.100

    // Check for +CIFSR:STAIP prefix (12 chars)
    if (strncmp(pLine, "+CIFSR:STAIP,", 13) != 0) {
        return false;
    }

    AtResponse l_response;
    memset(&l_response, 0, sizeof(l_response));
    l_response.type = AtResponseType::CIFSR_STAIP;

    // Extract IP address (skip comma, handle optional quotes)
    const char* pIpStart = pLine + 13;

    // Skip leading quote if present
    if (*pIpStart == '"') {
        pIpStart++;
    }

    // Find end of IP (quote or end of line)
    const char* pIpEnd = pIpStart;
    while (*pIpEnd != '\0' && *pIpEnd != '"' && *pIpEnd != '\r' && *pIpEnd != '\n') {
        pIpEnd++;
    }

    size_t l_ipLen = pIpEnd - pIpStart;
    if (l_ipLen > 0 && l_ipLen < sizeof(l_response.data)) {
        strncpy(l_response.data, pIpStart, l_ipLen);
        l_response.data[l_ipLen] = '\0';
        l_response.dataLen = l_ipLen;
    }

    queueResponse(&l_response);
    return true;
}

bool CAtParser::parseCifsrStamac(const char* pLine, size_t len) {
    // Format: +CIFSR:STAMAC,"xx:xx:xx:xx:xx:xx"
    if (strncmp(pLine, "+CIFSR:STAMAC,\"", 15) != 0) {
        return false;
    }

    AtResponse l_response;
    memset(&l_response, 0, sizeof(l_response));
    l_response.type = AtResponseType::CIFSR_STAMAC;

    // Extract MAC address
    const char* pMacStart = pLine + 15;
    const char* pMacEnd = strchr(pMacStart, '"');
    if (pMacEnd != nullptr) {
        size_t l_macLen = pMacEnd - pMacStart;
        if (l_macLen < sizeof(l_response.data)) {
            strncpy(l_response.data, pMacStart, l_macLen);
            l_response.data[l_macLen] = '\0';
            l_response.dataLen = l_macLen;
        }
    }

    queueResponse(&l_response);
    return true;
}

// =============================================================================
// WebSocket Parsing
// =============================================================================
bool CAtParser::parseWsConnected(const char* pLine, size_t len) {
    // Format: +WS_CONNECTED:<link_id>
    if (strncmp(pLine, "+WS_CONNECTED:", 14) != 0) {
        return false;
    }

    AtResponse l_response;
    memset(&l_response, 0, sizeof(l_response));
    l_response.type = AtResponseType::WS_CONNECTED;
    l_response.linkId = (int8_t)atoi(pLine + 14);

    queueResponse(&l_response);
    return true;
}

bool CAtParser::parseWsClosed(const char* pLine, size_t len) {
    // Format: +WS_CLOSED:<link_id> or +WS_DISCONNECTED:<link_id>
    int8_t l_linkId = -1;

    if (strncmp(pLine, "+WS_CLOSED:", 11) == 0) {
        l_linkId = (int8_t)atoi(pLine + 11);
    } else if (strncmp(pLine, "+WS_DISCONNECTED:", 17) == 0) {
        l_linkId = (int8_t)atoi(pLine + 17);
    } else {
        return false;
    }

    AtResponse l_response;
    memset(&l_response, 0, sizeof(l_response));
    l_response.type = AtResponseType::WS_CLOSED;
    l_response.linkId = l_linkId;

    queueResponse(&l_response);
    return true;
}

bool CAtParser::parseWsDataHeader(const char* pLine, size_t len) {
    // Format: +WS_DATA:<link_id>,<len>,<data>
    // Note: ESP-AT uses comma (not colon) before data
    if (strncmp(pLine, "+WS_DATA:", 9) != 0) {
        return false;
    }

    const char* pStart = pLine + 9;
    const char* pComma1 = strchr(pStart, ',');
    if (pComma1 == nullptr) {
        return false;
    }

    int8_t l_linkId = (int8_t)atoi(pStart);

    const char* pLenStart = pComma1 + 1;

    // Find second comma (before data) or colon (alternate format)
    const char* pComma2 = strchr(pLenStart, ',');
    const char* pColon = strchr(pLenStart, ':');
    const char* pDataSep = nullptr;

    // Use whichever comes first (comma or colon)
    if (pComma2 != nullptr && (pColon == nullptr || pComma2 < pColon)) {
        pDataSep = pComma2;
    } else if (pColon != nullptr) {
        pDataSep = pColon;
    }

    if (pDataSep == nullptr) {
        return false;
    }

    size_t l_len = (size_t)atoi(pLenStart);
    if (l_len == 0 || l_len > AT_RESPONSE_DATA_SIZE) {
        return false;
    }

    // Enter binary mode
    enterBinaryMode(AtParserMode::BINARY_WSDATA, l_len);
    m_currentResponse.linkId = l_linkId;

    // Process any data after the separator (on same line)
    const char* pData = pDataSep + 1;
    size_t l_inlineLen = len - (pData - pLine);
    for (size_t i = 0; i < l_inlineLen && m_mode != AtParserMode::LINE_MODE; i++) {
        processBinaryByte(pData[i]);
    }

    return true;
}
