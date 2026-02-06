/**
 * @file    CLoRa.hpp
 * @brief   LoRa singleton wrapper class (SX1262/SubGHz)
 */

#ifndef CLORA_HPP
#define CLORA_HPP

#include <cstdint>

extern "C" {
#include "radio.h"
}

/**
 * @brief LoRa singleton class - wraps SX1262 driver
 */
class CLoRa {
public:
    /**
     * @brief Get singleton instance
     * @return Reference to CLoRa instance
     */
    static CLoRa& getInstance();

    /**
     * @brief Initialize radio hardware
     * @return true on success
     */
    bool init();

    /**
     * @brief Deinitialize radio
     * @return true on success
     */
    bool deinit();

    /**
     * @brief Check if radio is initialized
     * @return true if initialized
     */
    bool isInitialized() const { return m_initialized; }

    /**
     * @brief Configure radio parameters
     * @param config Radio configuration
     * @return true on success
     */
    bool setConfig(const RadioConfig_t& config);

    /**
     * @brief Set RF frequency
     * @param frequencyHz Frequency in Hz
     * @return true on success
     */
    bool setFrequency(uint32_t frequencyHz);

    /**
     * @brief Set TX power
     * @param powerDbm Power in dBm
     * @return true on success
     */
    bool setTxPower(int8_t powerDbm);

    /**
     * @brief Set LoRa sync word
     * @param syncWord Sync word (0x1424=public, 0x1442=private)
     * @return true on success
     */
    bool setSyncWord(uint16_t syncWord);

    /**
     * @brief Send data
     * @param data Data buffer
     * @param len Data length
     * @param timeoutMs Timeout in milliseconds
     * @return true on success
     */
    bool send(const uint8_t* data, uint8_t len, uint32_t timeoutMs);

    /**
     * @brief Receive data (blocking)
     * @param data Buffer to store received data
     * @param len Output: received length
     * @param timeoutMs Timeout in milliseconds
     * @return true if data received, false on timeout/error
     */
    bool receive(uint8_t* data, uint8_t& len, uint32_t timeoutMs);

    /**
     * @brief Start RX mode (non-blocking)
     * @param timeoutMs Timeout in milliseconds (0 = continuous)
     * @return true on success
     */
    bool startRx(uint32_t timeoutMs);

    /**
     * @brief Process radio IRQ - call after ISR notification
     * @note  Updates internal status (rxDone, txDone, timeout, crcError)
     */
    void processIrq();

    /**
     * @brief Get received data after RX_DONE IRQ (non-blocking)
     * @param data Buffer to store received data
     * @param len  Output: received length
     * @return true if data available, false if no data or CRC error
     * @note  Call processIrq() first to update status
     */
    bool getRxData(uint8_t* data, uint8_t& len);

    /**
     * @brief Put radio to sleep
     * @return true on success
     */
    bool sleep();

    /**
     * @brief Put radio to standby
     * @return true on success
     */
    bool standby();

    /**
     * @brief Get radio status
     * @return RadioStatus_t structure
     */
    RadioStatus_t getStatus() const;

    /**
     * @brief Get last RSSI
     * @return RSSI in dBm
     */
    int16_t getRssi() const;

    /**
     * @brief Get last SNR
     * @return SNR in dB
     */
    int8_t getSnr() const;

    /**
     * @brief Get current configuration
     * @return Current radio configuration
     */
    const RadioConfig_t& getConfig() const { return m_config; }

    /* Delete copy constructor and assignment */
    CLoRa(const CLoRa&) = delete;
    CLoRa& operator=(const CLoRa&) = delete;

private:
    CLoRa() = default;

    bool m_initialized = false;
    RadioConfig_t m_config{};
};

#endif /* CLORA_HPP */
