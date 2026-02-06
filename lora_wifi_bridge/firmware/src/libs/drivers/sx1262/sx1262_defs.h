/**
 * @file sx1262_defs.h
 * @brief SX1262 register addresses and command definitions
 *
 * Based on SX1262 datasheet Rev. 2.1
 * All values extracted from official Semtech documentation.
 */

#ifndef SX1262_DEFS_H
#define SX1262_DEFS_H

#include <stdint.h>

//==============================================================================
// SX1262 Commands (Datasheet Section 13.1)
//==============================================================================

// Operational Modes
#define SX1262_CMD_SET_SLEEP              0x84
#define SX1262_CMD_SET_STANDBY            0x80
#define SX1262_CMD_SET_FS                 0xC1
#define SX1262_CMD_SET_TX                 0x83
#define SX1262_CMD_SET_RX                 0x82
#define SX1262_CMD_STOP_TIMER_ON_PREAMBLE 0x9F
#define SX1262_CMD_SET_RX_DUTY_CYCLE      0x94
#define SX1262_CMD_SET_CAD                0xC5
#define SX1262_CMD_SET_TX_CONTINUOUS_WAVE 0xD1
#define SX1262_CMD_SET_TX_INFINITE_PREAMBLE 0xD2
#define SX1262_CMD_SET_REGULATOR_MODE     0x96
#define SX1262_CMD_CALIBRATE              0x89
#define SX1262_CMD_CALIBRATE_IMAGE        0x98
#define SX1262_CMD_SET_PA_CONFIG          0x95
#define SX1262_CMD_SET_RX_TX_FALLBACK_MODE 0x93

// Register and buffer Access
#define SX1262_CMD_WRITE_REGISTER         0x0D
#define SX1262_CMD_READ_REGISTER          0x1D
#define SX1262_CMD_WRITE_BUFFER           0x0E
#define SX1262_CMD_READ_BUFFER            0x1E

// DIO and IRQ Control
#define SX1262_CMD_SET_DIO_IRQ_PARAMS     0x08
#define SX1262_CMD_GET_IRQ_STATUS         0x12
#define SX1262_CMD_CLR_IRQ_STATUS         0x02
#define SX1262_CMD_SET_DIO2_AS_RF_SWITCH  0x9D
#define SX1262_CMD_SET_DIO3_AS_TCXO_CTRL  0x97

// RF Modulation and Packet
#define SX1262_CMD_SET_RF_FREQUENCY       0x86
#define SX1262_CMD_SET_PKT_TYPE           0x8A
#define SX1262_CMD_GET_PKT_TYPE           0x11
#define SX1262_CMD_SET_TX_PARAMS          0x8E
#define SX1262_CMD_SET_MODULATION_PARAMS  0x8B
#define SX1262_CMD_SET_PACKET_PARAMS      0x8C
#define SX1262_CMD_SET_CAD_PARAMS         0x88
#define SX1262_CMD_SET_BUFFER_BASE_ADDR   0x8F
#define SX1262_CMD_SET_LORA_SYMB_NUM_TIMEOUT 0xA0

// Communication Status
#define SX1262_CMD_GET_STATUS             0xC0
#define SX1262_CMD_GET_RX_BUFFER_STATUS   0x13
#define SX1262_CMD_GET_PKT_STATUS         0x14
#define SX1262_CMD_GET_RSSI_INST          0x15
#define SX1262_CMD_GET_STATS              0x10
#define SX1262_CMD_RESET_STATS            0x00

//==============================================================================
// IRQ Masks (Datasheet Section 13.1.4)
//==============================================================================

#define SX1262_IRQ_TX_DONE                (1 << 0)
#define SX1262_IRQ_RX_DONE                (1 << 1)
#define SX1262_IRQ_PREAMBLE_DETECTED      (1 << 2)
#define SX1262_IRQ_SYNC_WORD_VALID        (1 << 3)
#define SX1262_IRQ_HEADER_VALID           (1 << 4)
#define SX1262_IRQ_HEADER_ERROR           (1 << 5)
#define SX1262_IRQ_CRC_ERROR              (1 << 6)
#define SX1262_IRQ_CAD_DONE               (1 << 7)
#define SX1262_IRQ_CAD_DETECTED           (1 << 8)
#define SX1262_IRQ_TIMEOUT                (1 << 9)

#define SX1262_IRQ_ALL                    0x03FF

//==============================================================================
// Register Addresses (Datasheet Section 13.4)
//==============================================================================

#define SX1262_REG_WHITENING_INIT_MSB     0x06B8
#define SX1262_REG_CRC_INIT_MSB           0x06BC
#define SX1262_REG_CRC_POLY_MSB           0x06BE
#define SX1262_REG_SYNC_WORD_0            0x06C0
#define SX1262_REG_NODE_ADDRESS           0x06CD
#define SX1262_REG_BROADCAST_ADDRESS      0x06CE
#define SX1262_REG_LORA_SYNC_WORD_MSB     0x0740
#define SX1262_REG_RANDOM_NUMBER_GEN      0x0819
#define SX1262_REG_TX_MODULATION          0x0889
#define SX1262_REG_RX_GAIN                0x08AC
#define SX1262_REG_TX_CLAMP_CONFIG        0x08D8
#define SX1262_REG_OCP_CONFIG             0x08E7
#define SX1262_REG_XTA_TRIM               0x0911
#define SX1262_REG_XTB_TRIM               0x0912

//==============================================================================
// LoRa Sync Words
//==============================================================================

#define SX1262_LORA_SYNC_WORD_PRIVATE     0x1442  // Private network
#define SX1262_LORA_SYNC_WORD_PUBLIC      0x3444  // LoRaWAN public

//==============================================================================
// Packet Types
//==============================================================================

#define SX1262_PACKET_TYPE_GFSK           0x00
#define SX1262_PACKET_TYPE_LORA           0x01

//==============================================================================
// Spreading Factors
//==============================================================================

#define SX1262_LORA_SF5                   0x05
#define SX1262_LORA_SF6                   0x06
#define SX1262_LORA_SF7                   0x07
#define SX1262_LORA_SF8                   0x08
#define SX1262_LORA_SF9                   0x09
#define SX1262_LORA_SF10                  0x0A
#define SX1262_LORA_SF11                  0x0B
#define SX1262_LORA_SF12                  0x0C

//==============================================================================
// Bandwidths
//==============================================================================

#define SX1262_LORA_BW_7p8                0x00  // 7.8 kHz
#define SX1262_LORA_BW_10p4               0x08  // 10.4 kHz
#define SX1262_LORA_BW_15p6               0x01  // 15.6 kHz
#define SX1262_LORA_BW_20p8               0x09  // 20.8 kHz
#define SX1262_LORA_BW_31p25              0x02  // 31.25 kHz
#define SX1262_LORA_BW_41p7               0x0A  // 41.7 kHz
#define SX1262_LORA_BW_62p5               0x03  // 62.5 kHz
#define SX1262_LORA_BW_125                0x04  // 125 kHz
#define SX1262_LORA_BW_250                0x05  // 250 kHz
#define SX1262_LORA_BW_500                0x06  // 500 kHz

//==============================================================================
// Coding Rates
//==============================================================================

#define SX1262_LORA_CR_4_5                0x01  // 4/5
#define SX1262_LORA_CR_4_6                0x02  // 4/6
#define SX1262_LORA_CR_4_7                0x03  // 4/7
#define SX1262_LORA_CR_4_8                0x04  // 4/8

//==============================================================================
// Status Byte (returned by all commands)
//==============================================================================

#define SX1262_STATUS_MODE_MASK           0xE0
#define SX1262_STATUS_MODE_STDBY_RC       0x20
#define SX1262_STATUS_MODE_STDBY_XOSC     0x30
#define SX1262_STATUS_MODE_FS             0x40
#define SX1262_STATUS_MODE_RX             0x50
#define SX1262_STATUS_MODE_TX             0x60

#define SX1262_STATUS_CMD_MASK            0x1C
#define SX1262_STATUS_CMD_OK              0x04
#define SX1262_STATUS_CMD_DATA_AVAILABLE  0x08
#define SX1262_STATUS_CMD_TIMEOUT         0x0C
#define SX1262_STATUS_CMD_ERROR           0x10
#define SX1262_STATUS_CMD_EXEC_FAILURE    0x14

//==============================================================================
// Standby Modes
//==============================================================================

#define SX1262_STDBY_RC                   0x00  // Standby with RC oscillator
#define SX1262_STDBY_XOSC                 0x01  // Standby with XOSC

//==============================================================================
// Regulator Modes
//==============================================================================

#define SX1262_REGULATOR_LDO              0x00  // LDO only
#define SX1262_REGULATOR_DCDC             0x01  // DC-DC + LDO (more efficient)

//==============================================================================
// RX/TX Fallback Modes
//==============================================================================

#define SX1262_FALLBACK_STDBY_RC          0x20
#define SX1262_FALLBACK_STDBY_XOSC        0x30
#define SX1262_FALLBACK_FS                0x40

//==============================================================================
// CAD Parameters
//==============================================================================

#define SX1262_CAD_ON_1_SYMB              0x00
#define SX1262_CAD_ON_2_SYMB              0x01
#define SX1262_CAD_ON_4_SYMB              0x02
#define SX1262_CAD_ON_8_SYMB              0x03
#define SX1262_CAD_ON_16_SYMB             0x04

#define SX1262_CAD_GOTO_STDBY             0x00
#define SX1262_CAD_GOTO_RX                0x01

//==============================================================================
// Sleep Modes
//==============================================================================

#define SX1262_SLEEP_START_COLD           0x00  // Configuration lost
#define SX1262_SLEEP_START_WARM           0x04  // Configuration retained

//==============================================================================
// PA Configuration
//==============================================================================

#define SX1262_PA_CONFIG_SX1262           0x00  // SX1262 (up to +22 dBm)
#define SX1262_PA_CONFIG_SX1261           0x01  // SX1261 (up to +15 dBm)

#define SX1262_DEVICE_SEL_SX1262          0x00
#define SX1262_DEVICE_SEL_SX1261          0x01

//==============================================================================
// RX Gain
//==============================================================================

#define SX1262_RX_GAIN_POWER_SAVING       0x94  // Power saving gain
#define SX1262_RX_GAIN_BOOSTED            0x96  // Boosted gain (+3 dB)

//==============================================================================
// Calibration Parameters
//==============================================================================

#define SX1262_CALIBRATE_RC64K            (1 << 0)
#define SX1262_CALIBRATE_RC13M            (1 << 1)
#define SX1262_CALIBRATE_PLL              (1 << 2)
#define SX1262_CALIBRATE_ADC_PULSE        (1 << 3)
#define SX1262_CALIBRATE_ADC_BULK_N       (1 << 4)
#define SX1262_CALIBRATE_ADC_BULK_P       (1 << 5)
#define SX1262_CALIBRATE_IMAGE            (1 << 6)
#define SX1262_CALIBRATE_ALL              0x7F

//==============================================================================
// TCXO Voltages (for DIO3 control)
//==============================================================================

#define SX1262_TCXO_CTRL_1V6              0x00
#define SX1262_TCXO_CTRL_1V7              0x01
#define SX1262_TCXO_CTRL_1V8              0x02
#define SX1262_TCXO_CTRL_2V2              0x03
#define SX1262_TCXO_CTRL_2V4              0x04
#define SX1262_TCXO_CTRL_2V7              0x05
#define SX1262_TCXO_CTRL_3V0              0x06
#define SX1262_TCXO_CTRL_3V3              0x07

//==============================================================================
// Helper Macros
//==============================================================================

// Convert frequency (Hz) to register value (Frf = Fxosc * FREQ / 2^25)
#define SX1262_FREQ_TO_REG(freq_hz) ((uint32_t)(((uint64_t)(freq_hz) << 25) / 32000000UL))

// Convert timeout (ms) to register value (timeout = value * 15.625 us)
#define SX1262_TIMEOUT_MS_TO_REG(timeout_ms) ((uint32_t)((timeout_ms) * 64))

// Convert bandwidth (Hz) to register value
static inline uint8_t sx1262_bw_to_reg(uint32_t bw_hz) {
    if (bw_hz <= 7800) return SX1262_LORA_BW_7p8;
    if (bw_hz <= 10400) return SX1262_LORA_BW_10p4;
    if (bw_hz <= 15600) return SX1262_LORA_BW_15p6;
    if (bw_hz <= 20800) return SX1262_LORA_BW_20p8;
    if (bw_hz <= 31250) return SX1262_LORA_BW_31p25;
    if (bw_hz <= 41700) return SX1262_LORA_BW_41p7;
    if (bw_hz <= 62500) return SX1262_LORA_BW_62p5;
    if (bw_hz <= 125000) return SX1262_LORA_BW_125;
    if (bw_hz <= 250000) return SX1262_LORA_BW_250;
    return SX1262_LORA_BW_500;
}

#endif // SX1262_DEFS_H
