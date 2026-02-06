/**
 * @file CSX1262.cpp
 * @brief SX1262 LoRa Driver Implementation for RP2350
 */

#include "CSX1262.h"
#include "project_config.h"
#include "sx1262_config.h"
#include "../../utils/timeout/CTimeout.h"
#include <string.h>
#include <stdio.h>

CSX1262::CSX1262(CSPI* spi, uint32_t cs_pin, uint32_t busy_pin,
                 uint32_t rst_pin, uint32_t dio1_pin)
    : m_hal(spi, cs_pin, busy_pin, rst_pin, dio1_pin)
    , m_rx_callback(nullptr)
    , m_rx_user_data(nullptr)
    , m_tx_callback(nullptr)
    , m_tx_user_data(nullptr)
    , m_tx_in_progress(false)
    , m_rx_buffer_len(0)
    , m_rx_data_available(false)
    , m_last_crc_valid(true)
    , m_auto_rx_mode(true)
{
    m_initialized = false;
    m_current_mode = RF_MODE_SLEEP;
    rf_diagnostics_init(&m_diagnostics);
}

RfResult CSX1262::init(const void* config) {
    // Initialize HAL
    if (!m_hal.init()) {
        return RF_ERROR_HW_FAILURE;
    }

    // Hardware reset
    if (!m_hal.hardwareReset()) {
        return RF_ERROR_HW_FAILURE;
    }

    // Set standby mode (STDBY_RC)
    if (setStandby() != RF_OK) {
        return RF_ERROR_HW_FAILURE;
    }

    // Set packet type to LoRa
    uint8_t pkt_type = SX1262_PACKET_TYPE_LORA;
    if (!m_hal.writeCommand(SX1262_CMD_SET_PKT_TYPE, &pkt_type, 1)) {
        return RF_ERROR_HW_FAILURE;
    }

    // Configure DIO2 as RF switch (Waveshare Core1262-868M)
    uint8_t dio2_cfg = SX1262_DIO2_RF_SWITCH_ENABLE;
    if (!m_hal.writeCommand(SX1262_CMD_SET_DIO2_AS_RF_SWITCH, &dio2_cfg, 1)) {
        return RF_ERROR_HW_FAILURE;
    }

    // Configure DIO3 as TCXO power supply
    uint8_t dio3_tcxo[4] = {
        SX1262_TCXO_VOLTAGE,
        SX1262_TCXO_DELAY_MSB,
        SX1262_TCXO_DELAY_MID,
        SX1262_TCXO_DELAY_LSB
    };
    if (!m_hal.writeCommand(SX1262_CMD_SET_DIO3_AS_TCXO_CTRL, dio3_tcxo, 4)) {
        return RF_ERROR_HW_FAILURE;
    }

    // Set regulator mode to DCDC
    uint8_t reg_mode = SX1262_REGULATOR_DCDC;
    m_hal.writeCommand(SX1262_CMD_SET_REGULATOR_MODE, &reg_mode, 1);

    // Calibrate (RC, PLL, ADC, Image)
    if (calibrate() != RF_OK) {
        return RF_ERROR_HW_FAILURE;
    }

    // Set buffer base addresses
    uint8_t buf_addr[2] = {0x00, 0x00};
    m_hal.writeCommand(SX1262_CMD_SET_BUFFER_BASE_ADDR, buf_addr, 2);

    // Default LoRa config or use provided
    if (config) {
        memcpy(&m_lora_config, config, sizeof(RfLoRaConfig));
    } else {
        // Default: SF9, BW125, CR4/5 - 868 MHz EU
        m_lora_config.spreading_factor = SX1262_DEFAULT_SF;
        m_lora_config.bandwidth = SX1262_DEFAULT_BW;
        m_lora_config.coding_rate = SX1262_DEFAULT_CR;
        m_lora_config.preamble_length = SX1262_DEFAULT_PREAMBLE;
        m_lora_config.crc_enabled = true;
        m_lora_config.implicit_header = false;
        m_lora_config.iq_inverted = false;
        m_lora_config.sync_word = SX1262_DEFAULT_SYNC_WORD;
    }

    // Apply LoRa config
    if (setLoRaConfig(&m_lora_config) != RF_OK) {
        return RF_ERROR_HW_FAILURE;
    }

    // Set default frequency (868 MHz)
    setFrequency(SX1262_DEFAULT_FREQ_HZ);

    // Calibrate image rejection for 868 MHz band
    if (calibrateImage(SX1262_DEFAULT_FREQ_HZ) != RF_OK) {
        return RF_ERROR_HW_FAILURE;
    }

    // Set RX/TX fallback mode to FS (fast transitions)
    uint8_t fallback_mode = SX1262_FALLBACK_FS;
    m_hal.writeCommand(SX1262_CMD_SET_RX_TX_FALLBACK_MODE, &fallback_mode, 1);

    // Configure DIO1 IRQ
    uint16_t dio1_mask = SX1262_IRQ_RX_DONE | SX1262_IRQ_TX_DONE | SX1262_IRQ_CRC_ERROR |
                         SX1262_IRQ_PREAMBLE_DETECTED | SX1262_IRQ_SYNC_WORD_VALID |
                         SX1262_IRQ_HEADER_VALID | SX1262_IRQ_HEADER_ERROR;
    uint8_t irq_cfg[8] = {
        (uint8_t)((SX1262_IRQ_ALL >> 8) & 0xFF), (uint8_t)(SX1262_IRQ_ALL & 0xFF),
        (uint8_t)((dio1_mask >> 8) & 0xFF), (uint8_t)(dio1_mask & 0xFF),
        0x00, 0x00, 0x00, 0x00
    };
    m_hal.writeCommand(SX1262_CMD_SET_DIO_IRQ_PARAMS, irq_cfg, 8);
    clearIrqStatus(SX1262_IRQ_ALL);

    // Set RX gain to BOOSTED mode (+3 dB sensitivity)
    uint8_t rx_gain = SX1262_RX_GAIN_BOOSTED;
    m_hal.writeRegister(SX1262_REG_RX_GAIN, &rx_gain, 1);

    // Fix PA clamping (datasheet errata 15.2.2)
    uint8_t clamp_config;
    if (!m_hal.readRegister(SX1262_REG_TX_CLAMP_CONFIG, &clamp_config, 1)) {
        return RF_ERROR_HW_FAILURE;
    }
    clamp_config |= SX1262_PA_CLAMP_FIX;
    if (!m_hal.writeRegister(SX1262_REG_TX_CLAMP_CONFIG, &clamp_config, 1)) {
        return RF_ERROR_HW_FAILURE;
    }

    // Set TX power (default +14 dBm)
    setTxPower(SX1262_DEFAULT_TX_POWER_DBM);

    // Force write sync word LAST
    uint8_t sync_bytes[2] = {
        (uint8_t)((m_lora_config.sync_word >> 8) & 0xFF),
        (uint8_t)(m_lora_config.sync_word & 0xFF)
    };
    m_hal.writeRegister(SX1262_REG_LORA_SYNC_WORD_MSB, sync_bytes, 2);

    m_initialized = true;
    m_current_mode = RF_MODE_STANDBY;

    return RF_OK;
}

RfResult CSX1262::reset() {
    if (m_hal.hardwareReset()) {
        m_initialized = false;
        return RF_OK;
    }
    return RF_ERROR_HW_FAILURE;
}

bool CSX1262::isReady() const {
    return m_initialized;
}

RfHardwareType CSX1262::getHardwareType() const {
    return RF_HW_SX1262;
}

RfResult CSX1262::setMode(RfMode mode, uint32_t timeout_ms) {
    (void)timeout_ms;

    switch (mode) {
        case RF_MODE_SLEEP:
            return sleep(RF_SLEEP_WARM_START);
        case RF_MODE_STANDBY:
            return setStandby();
        case RF_MODE_RX:
            return enterRX();
        case RF_MODE_TX:
            return RF_OK;
        default:
            return RF_ERROR_INVALID_PARAM;
    }
}

RfMode CSX1262::getMode() {
    return m_current_mode;
}

RfResult CSX1262::enterRX() {
    // Set packet params for RX (0xFF = accept any length)
    setPacketParams(SX1262_RX_LENGTH_ANY);

    // Set RX continuous mode
    uint8_t rx_params[3] = {
        SX1262_TIMEOUT_MSB(SX1262_RX_TIMEOUT_CONTINUOUS),
        SX1262_TIMEOUT_MID(SX1262_RX_TIMEOUT_CONTINUOUS),
        SX1262_TIMEOUT_LSB(SX1262_RX_TIMEOUT_CONTINUOUS)
    };

    if (!m_hal.writeCommand(SX1262_CMD_SET_RX, rx_params, 3)) {
        return RF_ERROR_HW_FAILURE;
    }

    m_current_mode = RF_MODE_RX;
    return RF_OK;
}

RfResult CSX1262::sleep(RfSleepMode mode) {
    uint8_t sleep_cfg = (mode == RF_SLEEP_WARM_START) ?
                        SX1262_SLEEP_START_WARM : SX1262_SLEEP_START_COLD;

    if (!m_hal.writeCommand(SX1262_CMD_SET_SLEEP, &sleep_cfg, 1)) {
        return RF_ERROR_HW_FAILURE;
    }

    m_current_mode = RF_MODE_SLEEP;
    return RF_OK;
}

RfResult CSX1262::sendPacket(const uint8_t* data, uint8_t length, uint32_t timeout_ms) {
    if (!m_initialized) return RF_ERROR_NOT_INIT;
    (void)timeout_ms;

    if (setStandby() != RF_OK) {
        m_diagnostics.tx_packets_failed++;
        return RF_ERROR_HW_FAILURE;
    }

    if (!m_hal.writeBuffer(SX1262_BUFFER_OFFSET_ZERO, data, length)) {
        m_diagnostics.tx_packets_failed++;
        return RF_ERROR_HW_FAILURE;
    }

    if (setPacketParams(length) != RF_OK) {
        m_diagnostics.tx_packets_failed++;
        return RF_ERROR_HW_FAILURE;
    }

    clearIrqStatus(SX1262_IRQ_ALL);

    // Force sync word before TX
    uint8_t sync_bytes_tx[2] = {
        (uint8_t)((m_lora_config.sync_word >> 8) & 0xFF),
        (uint8_t)(m_lora_config.sync_word & 0xFF)
    };
    m_hal.writeRegister(SX1262_REG_LORA_SYNC_WORD_MSB, sync_bytes_tx, 2);

    // Set TX mode
    uint8_t tx_params[3] = {
        SX1262_TIMEOUT_MSB(SX1262_TX_TIMEOUT_1000MS),
        SX1262_TIMEOUT_MID(SX1262_TX_TIMEOUT_1000MS),
        SX1262_TIMEOUT_LSB(SX1262_TX_TIMEOUT_1000MS)
    };
    if (!m_hal.writeCommand(SX1262_CMD_SET_TX, tx_params, 3)) {
        m_diagnostics.tx_packets_failed++;
        return RF_ERROR_HW_FAILURE;
    }

    m_current_mode = RF_MODE_TX;
    m_tx_in_progress = true;
    return RF_OK;
}

RfResult CSX1262::sendPacketAsync(const uint8_t* data, uint8_t length) {
    if (m_tx_in_progress) return RF_ERROR_BUSY;

    setStandby();
    m_hal.writeBuffer(SX1262_BUFFER_OFFSET_ZERO, data, length);
    setPacketParams(length);
    clearIrqStatus(SX1262_IRQ_ALL);

    uint8_t tx_params[3] = {
        SX1262_TIMEOUT_MSB(SX1262_TX_TIMEOUT_NONE),
        SX1262_TIMEOUT_MID(SX1262_TX_TIMEOUT_NONE),
        SX1262_TIMEOUT_LSB(SX1262_TX_TIMEOUT_NONE)
    };
    if (!m_hal.writeCommand(SX1262_CMD_SET_TX, tx_params, 3)) {
        return RF_ERROR_HW_FAILURE;
    }

    m_current_mode = RF_MODE_TX;
    m_tx_in_progress = true;

    return RF_OK;
}

bool CSX1262::isTxDone() {
    uint16_t irq = readIrqStatus();
    if (irq & SX1262_IRQ_TX_DONE) {
        m_tx_in_progress = false;
        return true;
    }
    return false;
}

uint8_t CSX1262::available() {
    return m_rx_data_available ? 1 : 0;
}

uint8_t CSX1262::receivePacket(uint8_t* buffer, uint8_t max_length,
                               int16_t* rssi, int8_t* snr, bool* crc_valid) {
    if (!m_rx_data_available) return 0;

    // Get RX buffer status
    uint8_t buf_status[2];
    m_hal.readCommand(SX1262_CMD_GET_RX_BUFFER_STATUS, buf_status, 2);

    uint8_t payload_len = buf_status[0];
    uint8_t offset = buf_status[1];

    if (payload_len == 0 || payload_len > max_length) {
        m_rx_data_available = false;
        return 0;
    }

    // Read packet
    m_hal.readBuffer(offset, buffer, payload_len);

    // Get packet status (RSSI, SNR)
    uint8_t pkt_status[3];
    m_hal.readCommand(SX1262_CMD_GET_PKT_STATUS, pkt_status, 3);

    int16_t rssi_pkt = -(pkt_status[0] / 2);
    int8_t snr_pkt = ((int8_t)pkt_status[1]) / 4;

    if (rssi) *rssi = rssi_pkt;
    if (snr) *snr = snr_pkt;
    if (crc_valid) *crc_valid = m_last_crc_valid;

    // Update diagnostics
    m_diagnostics.rx_packets_received++;
    m_diagnostics.rx_bytes_received += payload_len;
    rf_diagnostics_update_rssi(&m_diagnostics, rssi_pkt);
    rf_diagnostics_update_snr(&m_diagnostics, snr_pkt);

    m_rx_data_available = false;
    return payload_len;
}

RfResult CSX1262::flushRx() {
    m_rx_data_available = false;
    m_rx_buffer_len = 0;
    return RF_OK;
}

RfResult CSX1262::setFrequency(uint32_t freq_hz) {
    uint32_t freq_reg = SX1262_FREQ_TO_REG(freq_hz);

    uint8_t freq_params[4] = {
        (uint8_t)((freq_reg >> 24) & 0xFF),
        (uint8_t)((freq_reg >> 16) & 0xFF),
        (uint8_t)((freq_reg >> 8) & 0xFF),
        (uint8_t)(freq_reg & 0xFF)
    };

    if (!m_hal.writeCommand(SX1262_CMD_SET_RF_FREQUENCY, freq_params, 4)) {
        return RF_ERROR_HW_FAILURE;
    }

    // Calibrate image for this frequency
    calibrateImage(freq_hz);

    return RF_OK;
}

RfResult CSX1262::setTxPower(int8_t power_dbm) {
    TxPowerLevel level = dbmToTxPowerLevel(power_dbm);

    if (level == TX_POWER_LOW) {
        return configurePa(level, power_dbm);
    }

    return configurePa(level);
}

RfResult CSX1262::setSyncWord(uint32_t sync_word, uint8_t length) {
    (void)length;
    m_lora_config.sync_word = sync_word & 0xFFFF;

    uint8_t sw_bytes[2] = {
        (uint8_t)((m_lora_config.sync_word >> 8) & 0xFF),
        (uint8_t)(m_lora_config.sync_word & 0xFF)
    };
    return m_hal.writeRegister(SX1262_REG_LORA_SYNC_WORD_MSB, sw_bytes, 2) ?
           RF_OK : RF_ERROR_HW_FAILURE;
}

RfResult CSX1262::setPreambleLength(uint16_t length) {
    m_lora_config.preamble_length = length;
    return RF_OK;
}

RfResult CSX1262::setCrcEnabled(bool enable) {
    m_lora_config.crc_enabled = enable;
    return RF_OK;
}

int16_t CSX1262::getLastRSSI() {
    return m_diagnostics.last_rssi;
}

int16_t CSX1262::getCurrentRSSI() {
    uint8_t rssi_raw;
    m_hal.readCommand(SX1262_CMD_GET_RSSI_INST, &rssi_raw, 1);
    return -(rssi_raw / 2);
}

void CSX1262::getDiagnostics(RfDiagnostics* diag) {
    if (diag) {
        memcpy(diag, &m_diagnostics, sizeof(RfDiagnostics));
    }
}

void CSX1262::resetStatistics() {
    rf_diagnostics_init(&m_diagnostics);
}

RfResult CSX1262::selfTest() {
    uint8_t status = m_hal.getStatus();
    return ((status & SX1262_STATUS_CMD_MASK) == SX1262_STATUS_CMD_OK) ? RF_OK : RF_ERROR_HW_FAILURE;
}

void CSX1262::setRxCallback(RfCallback callback, void* user_data) {
    m_rx_callback = callback;
    m_rx_user_data = user_data;
}

void CSX1262::setTxCallback(RfCallback callback, void* user_data) {
    m_tx_callback = callback;
    m_tx_user_data = user_data;
}

void CSX1262::handleIrq() {
    uint16_t irq = readIrqStatus();
    clearIrqStatus(irq);

    if (irq & SX1262_IRQ_RX_DONE) {
        m_rx_data_available = true;
        m_last_crc_valid = !(irq & SX1262_IRQ_CRC_ERROR);
        if (m_rx_callback) {
            m_rx_callback(m_rx_user_data);
        }
    }

    if (irq & SX1262_IRQ_TX_DONE) {
        m_tx_in_progress = false;
        m_diagnostics.tx_packets_sent++;

        // Force sync word after TX
        uint8_t sync_bytes_post_tx[2] = {
            (uint8_t)((m_lora_config.sync_word >> 8) & 0xFF),
            (uint8_t)(m_lora_config.sync_word & 0xFF)
        };
        m_hal.writeRegister(SX1262_REG_LORA_SYNC_WORD_MSB, sync_bytes_post_tx, 2);

        if (m_auto_rx_mode) {
            enterRX();
        }

        if (m_tx_callback) {
            m_tx_callback(m_tx_user_data);
        }
    }

    if (irq & SX1262_IRQ_CRC_ERROR) {
        m_diagnostics.rx_packets_crc_error++;
    }
}

bool CSX1262::performCAD(uint32_t timeout_ms) {
    uint8_t cad_params[7] = {
        SX1262_CAD_ON_8_SYMB,
        (uint8_t)(m_lora_config.spreading_factor + SX1262_CAD_PEAK_SF_OFFSET),
        SX1262_CAD_MIN_THRESHOLD,
        SX1262_CAD_GOTO_STDBY,
        0x00, 0x00, 0x00
    };

    m_hal.writeCommand(SX1262_CMD_SET_CAD_PARAMS, cad_params, 7);
    clearIrqStatus(SX1262_IRQ_ALL);

    m_hal.writeCommand(SX1262_CMD_SET_CAD);

    CTimeout timeout(timeout_ms);
    while (!timeout.isExpired()) {
        uint16_t irq = readIrqStatus();

        if (irq & SX1262_IRQ_CAD_DONE) {
            clearIrqStatus(SX1262_IRQ_CAD_DONE | SX1262_IRQ_CAD_DETECTED);

            bool busy = (irq & SX1262_IRQ_CAD_DETECTED) != 0;
            if (busy) {
                m_diagnostics.cad_detections++;
            } else {
                m_diagnostics.cad_clears++;
            }
            return busy;
        }

        CTimeout::delay_ms(SX1262_CAD_POLL_DELAY_MS);
    }

    return false;
}

uint8_t CSX1262::getRandomByte() {
    uint8_t random;
    m_hal.readRegister(SX1262_REG_RANDOM_NUMBER_GEN, &random, 1);
    return random;
}

uint16_t CSX1262::readIrqStatus() {
    uint8_t irq_bytes[2];
    m_hal.readCommand(SX1262_CMD_GET_IRQ_STATUS, irq_bytes, 2);
    return ((uint16_t)irq_bytes[0] << 8) | irq_bytes[1];
}

uint8_t CSX1262::getStatus() {
    return m_hal.getStatus();
}

uint16_t CSX1262::readSyncWordRegister() {
    uint8_t l_data[2] = {0, 0};
    m_hal.readRegister(0x0740, l_data, 2);
    return ((uint16_t)l_data[0] << 8) | l_data[1];
}

void CSX1262::clearIrqStatus(uint16_t mask) {
    uint8_t irq_bytes[2] = {
        (uint8_t)((mask >> 8) & 0xFF),
        (uint8_t)(mask & 0xFF)
    };
    m_hal.writeCommand(SX1262_CMD_CLR_IRQ_STATUS, irq_bytes, 2);
}

RfResult CSX1262::setLoRaConfig(const RfLoRaConfig* config) {
    if (!config) return RF_ERROR_INVALID_PARAM;

    memcpy(&m_lora_config, config, sizeof(RfLoRaConfig));
    setModulationParams();

    return RF_OK;
}

void CSX1262::getLoRaConfig(RfLoRaConfig* config) {
    if (config) {
        memcpy(config, &m_lora_config, sizeof(RfLoRaConfig));
    }
}

// Private helpers

RfResult CSX1262::setStandby() {
    uint8_t standby_cfg = SX1262_STDBY_RC;

    if (!m_hal.writeCommand(SX1262_CMD_SET_STANDBY, &standby_cfg, 1)) {
        return RF_ERROR_HW_FAILURE;
    }

    m_current_mode = RF_MODE_STANDBY;
    return RF_OK;
}

RfResult CSX1262::setStandbyXosc() {
    uint8_t standby_cfg = SX1262_STDBY_XOSC;
    if (!m_hal.writeCommand(SX1262_CMD_SET_STANDBY, &standby_cfg, 1)) {
        return RF_ERROR_HW_FAILURE;
    }
    m_current_mode = RF_MODE_STANDBY;
    return RF_OK;
}

RfResult CSX1262::setFS() {
    if (!m_hal.writeCommand(SX1262_CMD_SET_FS)) {
        return RF_ERROR_HW_FAILURE;
    }
    m_current_mode = RF_MODE_FS;
    return RF_OK;
}

RfResult CSX1262::calibrate() {
    uint8_t calib_param = SX1262_CALIBRATE_ALL;
    if (!m_hal.writeCommand(SX1262_CMD_CALIBRATE, &calib_param, 1)) {
        return RF_ERROR_HW_FAILURE;
    }
    CTimeout::delay_ms(SX1262_CALIBRATION_DELAY_MS);
    return RF_OK;
}

RfResult CSX1262::calibrateImage(uint32_t freq_hz) {
    uint8_t freq_band[2];

    if (freq_hz >= SX1262_US_BAND_MIN_HZ && freq_hz <= SX1262_US_BAND_MAX_HZ) {
        freq_band[0] = SX1262_US_CAL_FREQ1;
        freq_band[1] = SX1262_US_CAL_FREQ2;
    } else if (freq_hz >= SX1262_EU_BAND_MIN_HZ && freq_hz <= SX1262_EU_BAND_MAX_HZ) {
        freq_band[0] = SX1262_EU_CAL_FREQ1;
        freq_band[1] = SX1262_EU_CAL_FREQ2;
    } else {
        return RF_ERROR_INVALID_PARAM;
    }

    return m_hal.writeCommand(SX1262_CMD_CALIBRATE_IMAGE, freq_band, 2) ?
           RF_OK : RF_ERROR_HW_FAILURE;
}

RfResult CSX1262::configurePa(TxPowerLevel level, int8_t power_dbm_override) {
    uint8_t pa_config[4];
    uint8_t tx_params[2];
    uint8_t ocp_config;

    int8_t set_tx_power;

    switch (level) {
        case TX_POWER_LOW:
            pa_config[0] = SX1262_PA_14DBM_DUTY_CYCLE;
            pa_config[1] = SX1262_PA_14DBM_HP_MAX;
            ocp_config = SX1262_OCP_60MA;
            if (power_dbm_override != 0) {
                set_tx_power = power_dbm_override;
                if (set_tx_power > 14) set_tx_power = 14;
                if (set_tx_power < SX1262_POWER_MIN_DBM) set_tx_power = SX1262_POWER_MIN_DBM;
            } else {
                set_tx_power = 10;
            }
            break;

        case TX_POWER_14:
            pa_config[0] = SX1262_PA_14DBM_DUTY_CYCLE;
            pa_config[1] = SX1262_PA_14DBM_HP_MAX;
            ocp_config = SX1262_OCP_60MA;
            set_tx_power = SX1262_POWER_MAX_DBM;
            break;

        case TX_POWER_17:
            pa_config[0] = SX1262_PA_17DBM_DUTY_CYCLE;
            pa_config[1] = SX1262_PA_17DBM_HP_MAX;
            ocp_config = SX1262_OCP_60MA;
            set_tx_power = SX1262_POWER_MAX_DBM;
            break;

        case TX_POWER_20:
            pa_config[0] = SX1262_PA_20DBM_DUTY_CYCLE;
            pa_config[1] = SX1262_PA_20DBM_HP_MAX;
            ocp_config = SX1262_OCP_140MA;
            set_tx_power = SX1262_POWER_MAX_DBM;
            break;

        case TX_POWER_22:
        default:
            pa_config[0] = SX1262_PA_22DBM_DUTY_CYCLE;
            pa_config[1] = SX1262_PA_22DBM_HP_MAX;
            ocp_config = SX1262_OCP_140MA;
            set_tx_power = SX1262_POWER_MAX_DBM;
            break;
    }

    pa_config[2] = SX1262_PA_HIGH_DEVICE_SEL;
    pa_config[3] = SX1262_PA_HIGH_PA_LUT;

    tx_params[0] = (uint8_t)set_tx_power;
    tx_params[1] = SX1262_RAMP_TIME_40US;

    if (!m_hal.writeRegister(SX1262_REG_OCP_CONFIG, &ocp_config, 1)) {
        return RF_ERROR_HW_FAILURE;
    }

    if (!m_hal.writeCommand(SX1262_CMD_SET_PA_CONFIG, pa_config, 4)) {
        return RF_ERROR_HW_FAILURE;
    }
    if (!m_hal.writeCommand(SX1262_CMD_SET_TX_PARAMS, tx_params, 2)) {
        return RF_ERROR_HW_FAILURE;
    }

    return RF_OK;
}

RfResult CSX1262::setPacketParams(uint8_t payload_len) {
    uint8_t pkt_params[6] = {
        (uint8_t)((m_lora_config.preamble_length >> 8) & 0xFF),
        (uint8_t)(m_lora_config.preamble_length & 0xFF),
        (uint8_t)(m_lora_config.implicit_header ? 0x01 : 0x00),
        payload_len,
        (uint8_t)(m_lora_config.crc_enabled ? 0x01 : 0x00),
        (uint8_t)(m_lora_config.iq_inverted ? 0x01 : 0x00)
    };

    return m_hal.writeCommand(SX1262_CMD_SET_PACKET_PARAMS, pkt_params, 6) ?
           RF_OK : RF_ERROR_HW_FAILURE;
}

RfResult CSX1262::setModulationParams() {
    uint8_t mod_params[4] = {
        sfToRegValue(m_lora_config.spreading_factor),
        bwToRegValue(m_lora_config.bandwidth),
        crToRegValue(m_lora_config.coding_rate),
        0x00  // Low data rate optimize (auto)
    };

    return m_hal.writeCommand(SX1262_CMD_SET_MODULATION_PARAMS, mod_params, 4) ?
           RF_OK : RF_ERROR_HW_FAILURE;
}

uint8_t CSX1262::sfToRegValue(uint8_t sf) {
    if (sf < 5) sf = 5;
    if (sf > 12) sf = 12;
    return sf;
}

uint8_t CSX1262::bwToRegValue(uint32_t bw_hz) {
    return sx1262_bw_to_reg(bw_hz);
}

uint8_t CSX1262::crToRegValue(uint8_t cr) {
    if (cr < 1) cr = 1;
    if (cr > 4) cr = 4;
    return cr;
}

bool CSX1262::isTxComplete() {
    uint16_t irq = readIrqStatus();
    return (irq & SX1262_IRQ_TX_DONE) != 0;
}

void CSX1262::setAutoRxMode(bool enable_auto_rx) {
    m_auto_rx_mode = enable_auto_rx;
}

RfResult CSX1262::setRxGain(bool boosted) {
    uint8_t rx_gain = boosted ? SX1262_RX_GAIN_BOOSTED : SX1262_RX_GAIN_POWER_SAVING;
    return m_hal.writeRegister(SX1262_REG_RX_GAIN, &rx_gain, 1) ? RF_OK : RF_ERROR_HW_FAILURE;
}
