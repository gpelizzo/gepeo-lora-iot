/**
 * @file rf_types.h
 * @brief Common types and enums for RF transceivers
 *
 * Provides hardware-agnostic types for RF communication.
 * Used by IRfTransceiver interface and all RF drivers.
 */

#ifndef RF_TYPES_H
#define RF_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

//==============================================================================
// Hardware Type Identification
//==============================================================================

typedef enum {
    RF_HW_UNKNOWN = 0,
    RF_HW_SX1262  = 1,      // LoRa transceiver (868 MHz)
    RF_HW_SX1276  = 2,      // LoRa transceiver (future support)
    RF_HW_SX1280  = 3       // 2.4 GHz LoRa (future support)
} RfHardwareType;

//==============================================================================
// Result Codes
//==============================================================================

typedef enum {
    RF_OK                  = 0,   // Success
    RF_ERROR_INVALID_PARAM = -1,  // Invalid parameter
    RF_ERROR_TIMEOUT       = -2,  // Operation timeout
    RF_ERROR_HW_FAILURE    = -3,  // Hardware fault (SPI, registers)
    RF_ERROR_BUSY          = -4,  // Resource busy (TX in progress)
    RF_ERROR_NO_DATA       = -5,  // No packet available
    RF_ERROR_CRC           = -6,  // CRC check failed
    RF_ERROR_NOT_INIT      = -7,  // Not initialized
    RF_ERROR_FIFO_OVERFLOW = -8,  // FIFO overflow
    RF_ERROR_FIFO_EMPTY    = -9,  // FIFO empty
    RF_ERROR_CAD_BUSY      = -10  // Channel busy (CAD detected activity)
} RfResult;

//==============================================================================
// Operating Modes
//==============================================================================

typedef enum {
    RF_MODE_SLEEP     = 0,  // Deep sleep (lowest power)
    RF_MODE_STANDBY   = 1,  // Standby (fast wake)
    RF_MODE_FS        = 2,  // Frequency synthesis (PLL locked)
    RF_MODE_TX        = 3,  // Transmitting
    RF_MODE_RX        = 4,  // Receiving
    RF_MODE_CAD       = 5   // Channel Activity Detection (LoRa only)
} RfMode;

//==============================================================================
// TX Power Levels (SX1262 Datasheet Table 13-21 Optimal Settings)
//==============================================================================

/**
 * @brief Discrete TX power levels for optimal PA efficiency
 *
 * These levels correspond to the datasheet Table 13-21 "PA Operating Modes
 * with Optimal Settings". Each level has specific paDutyCycle and hpMax
 * values for maximum efficiency at that power output.
 */
typedef enum {
    TX_POWER_LOW  = 0,  // < +14 dBm (uses +14 PA config, SetTxParams varies)
    TX_POWER_14   = 1,  // +14 dBm (paDutyCycle=0x02, hpMax=0x02)
    TX_POWER_17   = 2,  // +17 dBm (paDutyCycle=0x02, hpMax=0x03)
    TX_POWER_20   = 3,  // +20 dBm (paDutyCycle=0x03, hpMax=0x05)
    TX_POWER_22   = 4,  // +22 dBm (paDutyCycle=0x04, hpMax=0x07)
    TX_POWER_COUNT = 5  // Number of power levels
} TxPowerLevel;

/** @brief Default TX power level */
#define TX_POWER_DEFAULT    TX_POWER_14

/**
 * @brief Convert TxPowerLevel enum to dBm value
 */
static inline int8_t txPowerLevelToDbm(TxPowerLevel level) {
    switch (level) {
        case TX_POWER_LOW:  return 10;
        case TX_POWER_14:   return 14;
        case TX_POWER_17:   return 17;
        case TX_POWER_20:   return 20;
        case TX_POWER_22:   return 22;
        default:            return 14;
    }
}

/**
 * @brief Convert dBm value to nearest TxPowerLevel
 */
static inline TxPowerLevel dbmToTxPowerLevel(int8_t power_dbm) {
    if (power_dbm < 14)  return TX_POWER_LOW;
    if (power_dbm < 17)  return TX_POWER_14;
    if (power_dbm < 20)  return TX_POWER_17;
    if (power_dbm < 22)  return TX_POWER_20;
    return TX_POWER_22;
}

//==============================================================================
// Sleep Modes
//==============================================================================

typedef enum {
    RF_SLEEP_COLD_START = 0,  // Deepest sleep, slow wake (config lost)
    RF_SLEEP_WARM_START = 1   // Fast wake (config retained)
} RfSleepMode;

//==============================================================================
// Modulation Types
//==============================================================================

typedef enum {
    RF_MODULATION_FSK   = 0,  // FSK (SX1262 GFSK mode)
    RF_MODULATION_GFSK  = 1,  // Gaussian FSK (SX1262)
    RF_MODULATION_LORA  = 2,  // LoRa (SX1262)
    RF_MODULATION_FLRC  = 3   // Fast Long Range (SX1280 future)
} RfModulation;

//==============================================================================
// Callback Types
//==============================================================================

typedef void (*RfCallback)(void* user_data);

//==============================================================================
// Configuration Structures
//==============================================================================

// LoRa specific configuration
typedef struct {
    uint8_t spreading_factor;   // 5-12 (SF5-SF12)
    uint32_t bandwidth;          // Hz (125000, 250000, 500000)
    uint8_t coding_rate;         // 1-4 (4/5, 4/6, 4/7, 4/8)
    uint16_t preamble_length;    // Symbols
    bool crc_enabled;
    bool implicit_header;        // false = explicit header (variable length)
    bool iq_inverted;            // IQ inversion
    uint16_t sync_word;          // 0x1424 = private, 0x3444 = LoRaWAN public
} RfLoRaConfig;

// Packet structure
#define RF_MAX_PAYLOAD_SIZE  255  // SX1262 max

typedef struct {
    uint8_t data[RF_MAX_PAYLOAD_SIZE];
    uint8_t length;
    int16_t rssi;           // RSSI in dBm
    int8_t snr;             // SNR in dB (LoRa only)
    bool crc_valid;         // CRC check result
    uint32_t timestamp_ms;  // Reception timestamp
} RfPacket;

#endif // RF_TYPES_H
