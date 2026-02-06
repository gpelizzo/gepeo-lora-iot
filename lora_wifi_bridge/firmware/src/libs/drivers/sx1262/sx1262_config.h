/**
 * @file sx1262_config.h
 * @brief SX1262 Driver Configuration - All Magic Numbers Centralized
 *
 * This file centralizes ALL hardcoded values for maintainability.
 * All values are based on SX1262 datasheet Rev. 2.1.
 *
 * References:
 * - SX1262 Datasheet Rev. 2.1 (Semtech)
 * - RadioLib SX126x.cpp (jgromes/RadioLib)
 */

#ifndef SX1262_CONFIG_H
#define SX1262_CONFIG_H

#include <stdint.h>

//==============================================================================
// TX/RX Timeout Values (Datasheet Section 13.1.7)
//==============================================================================

#define SX1262_TX_TIMEOUT_1000MS               0x00FA00
#define SX1262_TX_TIMEOUT_NONE                 0xFFFFFF
#define SX1262_RX_TIMEOUT_CONTINUOUS           0xFFFFFF
#define SX1262_RX_LENGTH_ANY                   0xFF

#define SX1262_TIMEOUT_MSB(val)                ((uint8_t)(((val) >> 16) & 0xFF))
#define SX1262_TIMEOUT_MID(val)                ((uint8_t)(((val) >> 8) & 0xFF))
#define SX1262_TIMEOUT_LSB(val)                ((uint8_t)((val) & 0xFF))

//==============================================================================
// Buffer Configuration
//==============================================================================

#define SX1262_MAX_PACKET_LENGTH               255
#define SX1262_BUFFER_BASE_TX                  0x00
#define SX1262_BUFFER_BASE_RX                  0x00
#define SX1262_BUFFER_OFFSET_ZERO              0

//==============================================================================
// RSSI/SNR Conversion Factors (Datasheet Section 5.5)
//==============================================================================

#define SX1262_RSSI_DIVISION_FACTOR            2
#define SX1262_SNR_DIVISION_FACTOR             4

//==============================================================================
// Power Configuration (Datasheet Section 13.1.13)
//==============================================================================

#define SX1262_POWER_MAX_DBM                   22
#define SX1262_POWER_MIN_DBM                   -9
#define SX1262_POWER_THRESHOLD_DBM             14

//==============================================================================
// PA Configuration - +14 dBm Mode
//==============================================================================

#define SX1262_PA_14DBM_DUTY_CYCLE             0x02
#define SX1262_PA_14DBM_HP_MAX                 0x02
#define SX1262_PA_LOW_DUTY_CYCLE               SX1262_PA_14DBM_DUTY_CYCLE
#define SX1262_PA_LOW_HP_MAX                   SX1262_PA_14DBM_HP_MAX
#define SX1262_PA_LOW_DEVICE_SEL               0x00
#define SX1262_PA_LOW_PA_LUT                   0x01

//==============================================================================
// PA Configuration - High Power Mode (up to +22 dBm)
//==============================================================================

#define SX1262_PA_22DBM_DUTY_CYCLE             0x04
#define SX1262_PA_22DBM_HP_MAX                 0x07
#define SX1262_PA_20DBM_DUTY_CYCLE             0x03
#define SX1262_PA_20DBM_HP_MAX                 0x05
#define SX1262_PA_17DBM_DUTY_CYCLE             0x02
#define SX1262_PA_17DBM_HP_MAX                 0x03
#define SX1262_PA_HIGH_DEVICE_SEL              0x00
#define SX1262_PA_HIGH_PA_LUT                  0x01

//==============================================================================
// Ramp Time Configuration (Datasheet Section 13.1.14)
//==============================================================================

#define SX1262_RAMP_TIME_40US                  0x04

//==============================================================================
// Calibration Timing (Datasheet Section 9.3)
//==============================================================================

#define SX1262_CALIBRATION_DELAY_MS            10

//==============================================================================
// Frequency Band Calibration - EU Band (863-870 MHz)
//==============================================================================

#define SX1262_EU_BAND_MIN_HZ                  863000000
#define SX1262_EU_BAND_MAX_HZ                  870000000
#define SX1262_EU_CAL_FREQ1                    0xD7
#define SX1262_EU_CAL_FREQ2                    0xDB

//==============================================================================
// Frequency Band Calibration - US Band (902-928 MHz)
//==============================================================================

#define SX1262_US_BAND_MIN_HZ                  902000000
#define SX1262_US_BAND_MAX_HZ                  928000000
#define SX1262_US_CAL_FREQ1                    0xE1
#define SX1262_US_CAL_FREQ2                    0xE9

//==============================================================================
// Spreading Factor Limits
//==============================================================================

#define SX1262_SF_MIN                          5
#define SX1262_SF_MAX                          12

//==============================================================================
// Coding Rate Limits
//==============================================================================

#define SX1262_CR_MIN                          1
#define SX1262_CR_MAX                          4

//==============================================================================
// CAD Configuration
//==============================================================================

#define SX1262_CAD_PEAK_SF_OFFSET              13
#define SX1262_CAD_MIN_THRESHOLD               10
#define SX1262_CAD_POLL_DELAY_MS               1

//==============================================================================
// DIO Configuration
//==============================================================================

#define SX1262_DIO2_RF_SWITCH_ENABLE           0x01

//==============================================================================
// TCXO Configuration
//==============================================================================

#define SX1262_TCXO_VOLTAGE                    0x07  // 3.3V
#define SX1262_TCXO_DELAY_5MS                  0x000140
#define SX1262_TCXO_DELAY_MSB                  0x00
#define SX1262_TCXO_DELAY_MID                  0x01
#define SX1262_TCXO_DELAY_LSB                  0x40

//==============================================================================
// Sync Word Configuration
//==============================================================================

#define SX1262_SYNC_WORD_LENGTH_BYTES          2

//==============================================================================
// Register Configuration Values
//==============================================================================

#define SX1262_PA_CLAMP_FIX                    0x1E
#define SX1262_OCP_60MA                        0x18
#define SX1262_OCP_140MA                       0x38

#endif // SX1262_CONFIG_H
