/**
 * @file IRfTransceiver.h
 * @brief RF Transceiver abstraction layer
 *
 * Professional interface for RF transceivers (SX1262, etc.)
 * Provides hardware abstraction for RF tasks.
 */

#ifndef IRF_TRANSCEIVER_H
#define IRF_TRANSCEIVER_H

#include <stdint.h>
#include <stdbool.h>
#include "rf_types.h"
#include "rf_diagnostics.h"

/**
 * @brief RF Transceiver abstract interface
 *
 * All RF drivers (SX1262, etc.) must implement this interface.
 */
class IRfTransceiver {
public:
    virtual ~IRfTransceiver() {}

    // ========================================================================
    // Lifecycle Management
    // ========================================================================

    virtual RfResult init(const void* config = nullptr) = 0;
    virtual RfResult reset() = 0;
    virtual bool isReady() const = 0;
    virtual RfHardwareType getHardwareType() const = 0;

    // ========================================================================
    // State Management
    // ========================================================================

    virtual RfResult setMode(RfMode mode, uint32_t timeout_ms = 1000) = 0;
    virtual RfMode getMode() = 0;
    virtual RfResult enterRX() = 0;
    virtual RfResult sleep(RfSleepMode mode = RF_SLEEP_WARM_START) = 0;

    // ========================================================================
    // Packet Transmission
    // ========================================================================

    virtual RfResult sendPacket(const uint8_t* data, uint8_t length, uint32_t timeout_ms = 5000) = 0;
    virtual RfResult sendPacketAsync(const uint8_t* data, uint8_t length) = 0;
    virtual bool isTxDone() = 0;

    // ========================================================================
    // Packet Reception
    // ========================================================================

    virtual uint8_t available() = 0;
    virtual uint8_t receivePacket(uint8_t* buffer, uint8_t max_length,
                                   int16_t* rssi = nullptr,
                                   int8_t* snr = nullptr,
                                   bool* crc_valid = nullptr) = 0;
    virtual RfResult flushRx() = 0;

    // ========================================================================
    // Configuration
    // ========================================================================

    virtual RfResult setFrequency(uint32_t freq_hz) = 0;
    virtual RfResult setTxPower(int8_t power_dbm) = 0;
    virtual RfResult setSyncWord(uint32_t sync_word, uint8_t length) = 0;
    virtual RfResult setPreambleLength(uint16_t length) = 0;
    virtual RfResult setCrcEnabled(bool enable) = 0;

    // ========================================================================
    // Diagnostics and Monitoring
    // ========================================================================

    virtual int16_t getLastRSSI() = 0;
    virtual int16_t getCurrentRSSI() = 0;
    virtual void getDiagnostics(RfDiagnostics* diag) = 0;
    virtual void resetStatistics() = 0;
    virtual RfResult selfTest() = 0;

    // ========================================================================
    // Interrupt Management
    // ========================================================================

    virtual void setRxCallback(RfCallback callback, void* user_data = nullptr) = 0;
    virtual void setTxCallback(RfCallback callback, void* user_data = nullptr) = 0;
    virtual void handleIrq() = 0;

    // ========================================================================
    // Advanced Features (optional)
    // ========================================================================

    virtual bool performCAD(uint32_t timeout_ms = 100) {
        (void)timeout_ms;
        return false;
    }

    virtual uint8_t getRandomByte() {
        return 0xFF;
    }

    virtual uint16_t readIrqStatus() {
        return 0;
    }

    virtual void clearIrqStatus(uint16_t mask) {
        (void)mask;
    }

protected:
    RfMode m_current_mode;
    bool m_initialized;
    RfDiagnostics m_diagnostics;
};

#endif // IRF_TRANSCEIVER_H
