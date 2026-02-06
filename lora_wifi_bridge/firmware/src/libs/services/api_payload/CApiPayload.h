/**
 * @file CApiPayload.h
 * @brief API Payload builder for sensor data and authentication
 *
 * Builds JSON payloads for the LoRa Gateway API.
 */

#ifndef CAPIPAYLOAD_H
#define CAPIPAYLOAD_H

#include <stdint.h>
#include <stddef.h>

// =============================================================================
// Configuration
// =============================================================================
#define API_PAYLOAD_MAX_LEN     512     // Max JSON payload length

/**
 * @class CApiPayload
 * @brief Static methods to build API JSON payloads
 */
class CApiPayload {
public:
    /**
     * @brief Build temperature/humidity sensor data payload
     * @param pBuffer Output buffer
     * @param bufferSize Buffer size
     * @param pGatewayName Gateway name
     * @param srcAddress Source device address
     * @param rssi RSSI value
     * @param snr SNR value
     * @param temperature Temperature in Celsius
     * @param humidity Humidity in %
     * @return Length of payload, 0 on error
     */
    static size_t buildTempHum(char* pBuffer, size_t bufferSize,
                               const char* pGatewayName,
                               uint8_t srcAddress,
                               int16_t rssi, int8_t snr,
                               float temperature, float humidity);

    /**
     * @brief Build door open sensor data payload
     * @param pBuffer Output buffer
     * @param bufferSize Buffer size
     * @param pGatewayName Gateway name
     * @param srcAddress Source device address
     * @param rssi RSSI value
     * @param snr SNR value
     * @param batteryLevel Battery level (0=critical, 1=low, 2=ok)
     * @return Length of payload, 0 on error
     */
    static size_t buildDoorOpen(char* pBuffer, size_t bufferSize,
                                const char* pGatewayName,
                                uint8_t srcAddress,
                                int16_t rssi, int8_t snr,
                                uint8_t batteryLevel);

    /**
     * @brief Build generic sensor data payload
     * @param pBuffer Output buffer
     * @param bufferSize Buffer size
     * @param pGatewayName Gateway name
     * @param srcAddress Source device address
     * @param rssi RSSI value
     * @param snr SNR value
     * @param pRawData Raw payload data (hex string)
     * @return Length of payload, 0 on error
     */
    static size_t buildSensorData(char* pBuffer, size_t bufferSize,
                                  const char* pGatewayName,
                                  uint8_t srcAddress,
                                  int8_t rssi, int8_t snr,
                                  const char* pRawData);

    /**
     * @brief Build authentication payload
     * @param pBuffer Output buffer
     * @param bufferSize Buffer size
     * @param pUsername Username
     * @param pPassword Password
     * @return Length of payload, 0 on error
     */
    static size_t buildAuth(char* pBuffer, size_t bufferSize,
                            const char* pUsername, const char* pPassword);

    /**
     * @brief Parse token from auth response
     * @param pResponse Response JSON string
     * @param pTokenOut Output buffer for token
     * @param tokenMaxLen Max token length
     * @return true if token found
     */
    static bool parseAuthToken(const char* pResponse,
                               char* pTokenOut, size_t tokenMaxLen);

    /**
     * @brief Convert bytes to hex string
     * @param pData Input data
     * @param dataLen Data length
     * @param pHexOut Output hex string
     * @param hexMaxLen Max output length
     * @return Length of hex string
     */
    static size_t bytesToHex(const uint8_t* pData, size_t dataLen,
                             char* pHexOut, size_t hexMaxLen);
};

#endif // CAPIPAYLOAD_H
