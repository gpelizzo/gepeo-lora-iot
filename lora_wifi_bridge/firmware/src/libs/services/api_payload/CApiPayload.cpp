/**
 * @file CApiPayload.cpp
 * @brief API Payload builder implementation
 */

#include "CApiPayload.h"
#include <stdio.h>
#include <string.h>

// =============================================================================
// Temperature/Humidity Sensor Payload (HTU21D)
// =============================================================================
size_t CApiPayload::buildTempHum(char* pBuffer, size_t bufferSize,
                                 const char* pGatewayName,
                                 uint8_t srcAddress,
                                 int16_t rssi, int8_t snr,
                                 float temperature, float humidity) {
    if (pBuffer == nullptr || bufferSize == 0) {
        return 0;
    }

    // Build JSON: {"gw":"name","src":"0x02","rssi":-58,"snr":11,"type":"HTU21D","payload":{"temp":23.5,"humidity":65}}
    int l_len = snprintf(pBuffer, bufferSize,
        "{\"gw\":\"%s\",\"src\":\"0x%02X\",\"rssi\":%d,\"snr\":%d,"
        "\"type\":\"HTU21D\",\"payload\":{\"temp\":%.1f,\"humidity\":%.1f}}",
        pGatewayName ? pGatewayName : "",
        srcAddress,
        (int)rssi, (int)snr,
        temperature, humidity);

    if (l_len < 0 || (size_t)l_len >= bufferSize) {
        return 0;
    }

    return (size_t)l_len;
}

// =============================================================================
// Door Open Sensor Payload
// =============================================================================
size_t CApiPayload::buildDoorOpen(char* pBuffer, size_t bufferSize,
                                  const char* pGatewayName,
                                  uint8_t srcAddress,
                                  int16_t rssi, int8_t snr,
                                  uint8_t batteryLevel) {
    if (pBuffer == nullptr || bufferSize == 0) {
        return 0;
    }

    // Build JSON: {"gw":"name","src":"0x02","rssi":-58,"snr":11,"type":"DOOR","payload":{"battery":1}}
    int l_len = snprintf(pBuffer, bufferSize,
        "{\"gw\":\"%s\",\"src\":\"0x%02X\",\"rssi\":%d,\"snr\":%d,"
        "\"type\":\"DOOR\",\"payload\":{\"battery\":%u}}",
        pGatewayName ? pGatewayName : "",
        srcAddress,
        (int)rssi, (int)snr,
        (unsigned int)batteryLevel);

    if (l_len < 0 || (size_t)l_len >= bufferSize) {
        return 0;
    }

    return (size_t)l_len;
}

// =============================================================================
// Generic Sensor Data Payload
// =============================================================================
size_t CApiPayload::buildSensorData(char* pBuffer, size_t bufferSize,
                                    const char* pGatewayName,
                                    uint8_t srcAddress,
                                    int8_t rssi, int8_t snr,
                                    const char* pRawData) {
    if (pBuffer == nullptr || bufferSize == 0) {
        return 0;
    }

    // Build JSON: {"gw":"name","src":"0x02","rssi":-58,"snr":11,"data":"AABBCC"}
    int l_len = snprintf(pBuffer, bufferSize,
        "{\"gw\":\"%s\",\"src\":\"0x%02X\",\"rssi\":%d,\"snr\":%d,\"data\":\"%s\"}",
        pGatewayName ? pGatewayName : "",
        srcAddress,
        (int)rssi, (int)snr,
        pRawData ? pRawData : "");

    if (l_len < 0 || (size_t)l_len >= bufferSize) {
        return 0;
    }

    return (size_t)l_len;
}

// =============================================================================
// Authentication Payload
// =============================================================================
size_t CApiPayload::buildAuth(char* pBuffer, size_t bufferSize,
                              const char* pUsername, const char* pPassword) {
    if (pBuffer == nullptr || bufferSize == 0) {
        return 0;
    }

    // Build JSON: {"username":"user","password":"pass"}
    int l_len = snprintf(pBuffer, bufferSize,
        "{\"username\":\"%s\",\"password\":\"%s\"}",
        pUsername ? pUsername : "",
        pPassword ? pPassword : "");

    if (l_len < 0 || (size_t)l_len >= bufferSize) {
        return 0;
    }

    return (size_t)l_len;
}

// =============================================================================
// Parse Auth Token
// =============================================================================
bool CApiPayload::parseAuthToken(const char* pResponse,
                                 char* pTokenOut, size_t tokenMaxLen) {
    if (pResponse == nullptr || pTokenOut == nullptr || tokenMaxLen == 0) {
        return false;
    }

    pTokenOut[0] = '\0';

    // Look for "token":"<value>"
    const char* l_pTokenKey = strstr(pResponse, "\"token\"");
    if (l_pTokenKey == nullptr) {
        // Try "access_token" format
        l_pTokenKey = strstr(pResponse, "\"access_token\"");
        if (l_pTokenKey == nullptr) {
            return false;
        }
    }

    // Find the colon
    const char* l_pColon = strchr(l_pTokenKey, ':');
    if (l_pColon == nullptr) {
        return false;
    }

    // Skip whitespace and find opening quote
    const char* l_pStart = l_pColon + 1;
    while (*l_pStart == ' ' || *l_pStart == '\t') {
        l_pStart++;
    }

    if (*l_pStart != '"') {
        return false;
    }
    l_pStart++;  // Skip opening quote

    // Find closing quote
    const char* l_pEnd = strchr(l_pStart, '"');
    if (l_pEnd == nullptr) {
        return false;
    }

    // Copy token
    size_t l_tokenLen = l_pEnd - l_pStart;
    if (l_tokenLen >= tokenMaxLen) {
        l_tokenLen = tokenMaxLen - 1;
    }

    memcpy(pTokenOut, l_pStart, l_tokenLen);
    pTokenOut[l_tokenLen] = '\0';

    return l_tokenLen > 0;
}

// =============================================================================
// Bytes to Hex String
// =============================================================================
size_t CApiPayload::bytesToHex(const uint8_t* pData, size_t dataLen,
                               char* pHexOut, size_t hexMaxLen) {
    if (pData == nullptr || pHexOut == nullptr || hexMaxLen == 0) {
        return 0;
    }

    size_t l_hexLen = 0;
    for (size_t i = 0; i < dataLen && l_hexLen + 2 < hexMaxLen; i++) {
        l_hexLen += snprintf(pHexOut + l_hexLen, hexMaxLen - l_hexLen, "%02X", pData[i]);
    }

    return l_hexLen;
}
