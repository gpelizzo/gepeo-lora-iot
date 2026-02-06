/**
 * @file CSX1262.h
 * @brief SX1262 LoRa Transceiver Driver for RP2350
 *
 * Professional driver implementing IRfTransceiver interface.
 * Supports LoRa modulation with full state machine and error handling.
 */

#ifndef CSX1262_H
#define CSX1262_H

#include "../rf/IRfTransceiver.h"
#include "sx1262_hal.h"
#include "sx1262_defs.h"
#include "../rf/rf_types.h"
#include "../rf/rf_diagnostics.h"

/**
 * @brief SX1262 LoRa Transceiver Driver
 *
 * Implements IRfTransceiver interface for SX1262 LoRa chip.
 */
class CSX1262 : public IRfTransceiver {
public:
    /**
     * @brief Constructor
     * @param spi SPI driver instance
     * @param cs_pin Chip select pin
     * @param busy_pin BUSY status pin
     * @param rst_pin Reset pin (0xFF if not used)
     * @param dio1_pin DIO1 interrupt pin
     */
    CSX1262(CSPI* spi, uint32_t cs_pin, uint32_t busy_pin,
            uint32_t rst_pin, uint32_t dio1_pin);

    // ========================================================================
    // IRfTransceiver Implementation
    // ========================================================================

    RfResult init(const void* config = nullptr) override;
    RfResult reset() override;
    bool isReady() const override;
    RfHardwareType getHardwareType() const override;

    RfResult setMode(RfMode mode, uint32_t timeout_ms = 1000) override;
    RfMode getMode() override;
    RfResult enterRX() override;
    RfResult sleep(RfSleepMode mode = RF_SLEEP_WARM_START) override;

    RfResult sendPacket(const uint8_t* data, uint8_t length, uint32_t timeout_ms = 5000) override;
    RfResult sendPacketAsync(const uint8_t* data, uint8_t length) override;
    bool isTxDone() override;

    uint8_t available() override;
    uint8_t receivePacket(uint8_t* buffer, uint8_t max_length,
                          int16_t* rssi = nullptr, int8_t* snr = nullptr,
                          bool* crc_valid = nullptr) override;
    RfResult flushRx() override;

    RfResult setFrequency(uint32_t freq_hz) override;
    RfResult setTxPower(int8_t power_dbm) override;
    RfResult setSyncWord(uint32_t sync_word, uint8_t length) override;
    RfResult setPreambleLength(uint16_t length) override;
    RfResult setCrcEnabled(bool enable) override;

    int16_t getLastRSSI() override;
    int16_t getCurrentRSSI() override;
    void getDiagnostics(RfDiagnostics* diag) override;
    void resetStatistics() override;
    RfResult selfTest() override;

    void setRxCallback(RfCallback callback, void* user_data = nullptr) override;
    void setTxCallback(RfCallback callback, void* user_data = nullptr) override;
    void handleIrq() override;

    bool performCAD(uint32_t timeout_ms = 100) override;
    uint8_t getRandomByte() override;
    uint16_t readIrqStatus() override;
    void clearIrqStatus(uint16_t mask) override;

    /**
     * @brief Get SX1262 status register
     */
    uint8_t getStatus();

    /**
     * @brief Read sync word directly from register (for SPI verification)
     * @return Sync word value read from register 0x0740
     */
    uint16_t readSyncWordRegister();

    /**
     * @brief Enter STANDBY mode with XOSC
     */
    RfResult setStandbyXosc();

    /**
     * @brief Enter FS (Frequency Synthesizer) mode
     */
    RfResult setFS();

    // ========================================================================
    // SX1262-Specific Methods
    // ========================================================================

    RfResult setLoRaConfig(const RfLoRaConfig* config);
    void getLoRaConfig(RfLoRaConfig* config);
    bool isTxComplete();
    bool isTxInProgress() const { return m_tx_in_progress; }
    void setAutoRxMode(bool enable_auto_rx);
    RfResult setRxGain(bool boosted);

private:
    CSX1262HAL m_hal;
    RfLoRaConfig m_lora_config;

    // Callbacks
    RfCallback m_rx_callback;
    void* m_rx_user_data;
    RfCallback m_tx_callback;
    void* m_tx_user_data;

    // State tracking
    bool m_tx_in_progress;
    uint8_t m_rx_buffer[256];
    uint8_t m_rx_buffer_len;
    bool m_rx_data_available;
    bool m_last_crc_valid;
    bool m_auto_rx_mode;

    // Internal helpers
    RfResult setStandby();
    RfResult calibrate();
    RfResult calibrateImage(uint32_t freq_hz);
    RfResult configurePa(TxPowerLevel level, int8_t power_dbm_override = 0);
    RfResult setPacketParams(uint8_t payload_len);
    RfResult setModulationParams();

    uint8_t sfToRegValue(uint8_t sf);
    uint8_t bwToRegValue(uint32_t bw_hz);
    uint8_t crToRegValue(uint8_t cr);
};

#endif // CSX1262_H
