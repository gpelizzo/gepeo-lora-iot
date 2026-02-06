/**
 * @file vtask_rf.cpp
 * @brief RF Task - Protocol-based RX with ACK support
 *
 * Architecture:
 * - ISR (GPIO IRQ) notifies task via Task Notification
 * - Task wakes up, reads packet via SPI, parses protocol
 * - Sends ACK for DATA packets, notifies protocol layer for ACKs
 *
 * @see docs/RF_IMPLEMENTATION.md
 */

#include "vtask_rf.h"
#include "config.h"
#include "libs/drivers/sx1262/CSX1262.h"
#include "libs/rf_protocol/rf_protocol.h"
#include "libs/rf_protocol/rf_messages.h"
// #include "libs/crypto/CCryptoSoftware.h"  // Replaced by ATECC608
#include "libs/crypto/CCryptoAtecc608.h"
#include "libs/drivers/atecc608/CATECC608.h"
#include "shared_resources.h"
#include "libs/storage/settings/CAppSettings.h"
#include "libs/utils/debug/debug_config.h"
#include "hardware/gpio.h"
#include <string.h>

#if HARDWARE_TYPE == 1
#include "vtask_net.h"
#endif

// Static instances
static CSX1262* s_pLoRa = nullptr;
static TaskHandle_t s_taskHandle = nullptr;
static CCryptoAtecc608* s_pCrypto = nullptr;
static CAppSettings* s_pSettings = nullptr;

// IRQ handler for DIO1
static void vTaskRF_IrqHandler(uint gpio, uint32_t events) {
    if (gpio == PIN_SX1262_DIO1 && s_pLoRa != nullptr) {
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;

        // Notify task from ISR
        if (s_taskHandle != nullptr) {
            vTaskNotifyGiveFromISR(s_taskHandle, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}

void vTaskRF_Init(CSPI* pSpi, CAppSettings* pSettings) {
    // Store settings reference
    s_pSettings = pSettings;

    // Create SX1262 instance
    s_pLoRa = new CSX1262(pSpi, PIN_SX1262_CS, PIN_SX1262_BUSY,
                          PIN_SX1262_RESET, PIN_SX1262_DIO1);
}

TaskHandle_t vTaskRF_GetHandle(void) {
    return s_taskHandle;
}

/**
 * @brief Process received DATA packet
 */
static void process_data_packet(const RfPacket_t* pPacket, int16_t rssi, int8_t snr) {
    // Extract UUID
    RfUuid_t uuid;
    if (!rf_protocol_extract_uuid(pPacket, &uuid)) {
        return;
    }

    // Get user data (after UUID)
    const uint8_t* pUserData = &pPacket->payload[RF_PROTOCOL_UUID_SIZE];
    uint8_t userDataLen = 0;
    if (pPacket->header.payload_len > RF_PROTOCOL_UUID_SIZE) {
        userDataLen = pPacket->header.payload_len - RF_PROTOCOL_UUID_SIZE;
    }

    // Parse user data if present
    if (userDataLen > 0) {
        RfMessageId_t msgId = rf_msg_get_id(pUserData, userDataLen);

        if (msgId == RF_MSG_ID_TEMPERATURE) {
            RfMsg_Temperature_t tempMsg;
            if (rf_msg_parse_temperature(pUserData, userDataLen, &tempMsg)) {
                float temp_c = tempMsg.temp_x100 / 100.0f;
                DEBUG_PRINTF("[RX] 0x%02X TEMP=%.2fC (RSSI:%d)\r\n",
                            pPacket->header.src_addr, temp_c, rssi);
            }
        } else if (msgId == RF_MSG_ID_TEMP_HUM) {
            RfMsg_TempHum_t tempHumMsg;
            if (rf_msg_parse_temp_hum(pUserData, userDataLen, &tempHumMsg)) {
                float temp_c = tempHumMsg.temp_x100 / 100.0f;
                float hum_pct = tempHumMsg.humidity_x100 / 100.0f;
                DEBUG_PRINTF("[RX] 0x%02X T=%.1fC H=%.0f%% (RSSI:%d)\r\n",
                            pPacket->header.src_addr, temp_c, hum_pct, rssi);

#if HARDWARE_TYPE == 1
                // Send data to server via WebSocket
                if (vTaskNet_IsAuthenticated()) {
                    if (vTaskNet_SendSensor(pPacket->header.src_addr, temp_c, hum_pct, 0.0f, rssi, snr)) {
                        DEBUG_PRINTF("[NET] Queued 0x%02X HTU21D\r\n", pPacket->header.src_addr);
                    }
                }
#endif
            }
        } else if (msgId == RF_MSG_ID_DEVICE_BOOT) {
            RfMsg_DeviceBoot_t bootMsg;
            if (rf_msg_parse_device_boot(pUserData, userDataLen, &bootMsg)) {
                const char* l_battStr = (bootMsg.battery_level == RF_BATTERY_CRITICAL) ? "CRIT" :
                                        (bootMsg.battery_level == RF_BATTERY_LOW) ? "LOW" : "OK";
                DEBUG_PRINTF("[RX] 0x%02X DEV_BOOT BAT=%s (RSSI:%d)\r\n",
                            pPacket->header.src_addr, l_battStr, rssi);

#if HARDWARE_TYPE == 1
                // Send data to server via WebSocket
                if (vTaskNet_IsAuthenticated()) {
                    if (vTaskNet_SendDeviceBoot(pPacket->header.src_addr, bootMsg.battery_level, rssi, snr)) {
                        DEBUG_PRINTF("[NET] Queued 0x%02X DEV_BOOT\r\n", pPacket->header.src_addr);
                    }
                }
#endif
            }
        } else if (msgId == RF_MSG_ID_SENSOR_EVENT) {
            RfMsg_SensorEvent_t sensorMsg;
            if (rf_msg_parse_sensor_event(pUserData, userDataLen, &sensorMsg)) {
                const char* l_stateStr = sensorMsg.state ? "CLOSED" : "OPEN";
                DEBUG_PRINTF("[RX] 0x%02X SENSOR PC%d=%s (RSSI:%d)\r\n",
                            pPacket->header.src_addr, sensorMsg.sensor_id, l_stateStr, rssi);

#if HARDWARE_TYPE == 1
                // Send data to server via WebSocket
                if (vTaskNet_IsAuthenticated()) {
                    if (vTaskNet_SendSensorEvent(pPacket->header.src_addr, sensorMsg.sensor_id,
                                                  sensorMsg.state, rssi, snr)) {
                        DEBUG_PRINTF("[NET] Queued 0x%02X SENSOR_EVENT\r\n", pPacket->header.src_addr);
                    }
                }
#endif
            }
        }
    }

    // Queue data for application
    rf_protocol_queue_rx_data(pPacket, rssi, snr);

    // Send ACK back to sender (unicast only)
    uint8_t myAddr = rf_protocol_get_my_address();
    if (pPacket->header.dst_addr == myAddr) {
        rf_send_ack(pPacket->header.src_addr, &uuid);
    }
}

/**
 * @brief Process received ACK packet
 */
static void process_ack_packet(const RfPacket_t* pPacket, int16_t rssi) {
    (void)rssi;
    RfUuid_t uuid;
    if (!rf_protocol_extract_uuid(pPacket, &uuid)) {
        return;
    }
    rf_protocol_notify_ack_received(&uuid, pPacket->header.src_addr);
}

void vTaskRF(void* pvParameters) {
    (void)pvParameters;

    // Store task handle for IRQ notifications
    s_taskHandle = xTaskGetCurrentTaskHandle();

    // Initialize SX1262 hardware
    if (s_pLoRa == nullptr) {
        DEBUG_PRINTLN("[RF] ERROR: SX1262 not initialized");
        vTaskSuspend(nullptr);
        return;
    }

    RfResult result = s_pLoRa->init();
    if (result != RF_OK) {
        DEBUG_PRINTF("[RF] ERROR: SX1262 init failed (%d)\r\n", result);
        vTaskSuspend(nullptr);
        return;
    }

    // Initialize ATECC608 crypto provider
    s_pCrypto = new CCryptoAtecc608(g_pAtecc, g_mutexI2c);
    if (!s_pCrypto->init(nullptr, 0)) {  // PSK already in ATECC608 slot 10
        DEBUG_PRINTLN("[RF] ERROR: Crypto init failed");
        vTaskSuspend(nullptr);
        return;
    }
    DEBUG_PRINTLN("[RF] Using ATECC608 crypto (PSK in slot 10)");

    // Initialize protocol layer
    RfProtocolConfig_t config;
    config.device_address = (s_pSettings != nullptr) ?
                            s_pSettings->getRfDeviceAddress() : DEFAULT_RF_ADDRESS;
    config.encryption_enabled = true;
    config.psk = nullptr;  // PSK already in crypto provider
    config.tx_power_level = (s_pSettings != nullptr) ?
                            s_pSettings->getRfTxPowerLevel() : DEFAULT_RF_TX_POWER;

    RfProtoResult_t protoResult = rf_protocol_init(&config, s_pLoRa, s_pCrypto);
    if (protoResult != RF_PROTO_OK) {
        DEBUG_PRINTF("[RF] ERROR: Protocol init failed (%d)\r\n", protoResult);
        vTaskSuspend(nullptr);
        return;
    }
    DEBUG_PRINTF("[RF] Ready (addr=0x%02X, encrypt=ON)\r\n", config.device_address);

    // Setup GPIO IRQ for DIO1
    gpio_set_irq_enabled_with_callback(PIN_SX1262_DIO1,
                                        GPIO_IRQ_EDGE_RISE,
                                        true,
                                        vTaskRF_IrqHandler);

    // Enter RX mode
    s_pLoRa->enterRX();

    // Main RX loop
    while (true) {
        // Wait for IRQ with timeout (allows checking command queue)
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(RF_CMD_POLL_INTERVAL_MS));

        // Handle interrupt
        s_pLoRa->handleIrq();

        // Check if packet is available
        if (s_pLoRa->available()) {
            uint8_t l_rxBuffer[RF_RX_BUFFER_SIZE];
            int16_t l_rssi = 0;
            int8_t l_snr = 0;
            bool l_crcValid = false;

            // Read raw packet from SX1262
            uint8_t l_rawLen = s_pLoRa->receivePacket(l_rxBuffer, sizeof(l_rxBuffer),
                                                       &l_rssi, &l_snr, &l_crcValid);

            if (l_rawLen > 0 && l_crcValid) {
                // Parse protocol packet
                RfPacket_t l_packet;
                if (rf_protocol_parse_packet(l_rxBuffer, l_rawLen, &l_packet)) {
                    // Check if packet is for us
                    uint8_t l_myAddr = rf_protocol_get_my_address();
                    if (l_packet.header.dst_addr == l_myAddr ||
                        l_packet.header.dst_addr == RF_ADDR_BROADCAST) {

                        // Clear log on each packet reception
                        DEBUG_PRINTF("\r\n========== RF RX ==========\r\n");
                        DEBUG_PRINTF("FROM: 0x%02X  TO: 0x%02X\r\n", l_packet.header.src_addr, l_packet.header.dst_addr);
                        DEBUG_PRINTF("TYPE: %s  CRYPTO: %s\r\n",
                            l_packet.header.type == RF_PKT_TYPE_DATA ? "DATA" :
                            l_packet.header.type == RF_PKT_TYPE_ACK ? "ACK" :
                            l_packet.header.type == RF_PKT_TYPE_HEARTBEAT ? "HEARTBEAT" : "???",
                            rf_protocol_is_encrypted(&l_packet) ? "YES" : "NO");
                        DEBUG_PRINTF("RSSI: %d dBm  SNR: %d dB\r\n", l_rssi, l_snr);
                        DEBUG_PRINTF("============================\r\n");

                        // Decrypt if encrypted (rf_protocol logs errors: replay or MAC failure)
                        bool l_decryptOk = true;
                        if (rf_protocol_is_encrypted(&l_packet)) {
                            if (!rf_protocol_decrypt_packet(&l_packet)) {
                                l_decryptOk = false;
                            }
                        }

                        // Process based on packet type
                        if (l_decryptOk) {
                            // Log message type for DATA packets
                            if (l_packet.header.type == RF_PKT_TYPE_DATA &&
                                l_packet.header.payload_len > RF_PROTOCOL_UUID_SIZE) {
                                RfMessageId_t l_msgId = rf_msg_get_id(
                                    &l_packet.payload[RF_PROTOCOL_UUID_SIZE],
                                    l_packet.header.payload_len - RF_PROTOCOL_UUID_SIZE);
                                DEBUG_PRINTF("[RX] MSG: %s\r\n", rf_msg_get_name(l_msgId));
                                DEBUG_PRINTF("[RX] OK session=%02X seq=%08lX\r\n",
                                            l_packet.header.session_id,
                                            (unsigned long)l_packet.header.seq_num);
                            }

                            switch (l_packet.header.type) {
                                case RF_PKT_TYPE_DATA:
                                    process_data_packet(&l_packet, l_rssi, l_snr);
                                    break;

                                case RF_PKT_TYPE_ACK:
                                    process_ack_packet(&l_packet, l_rssi);
                                    break;

                                case RF_PKT_TYPE_HEARTBEAT:
                                    DEBUG_PRINTF("[RX] HEARTBEAT from 0x%02X\r\n",
                                                l_packet.header.src_addr);
                                    break;

                                default:
                                    break;
                            }
                        }
                    }
                }
            }

            // Note: Don't call enterRX() here!
            // After sending ACK, TX is still in progress.
            // m_auto_rx_mode in handleIrq() will call enterRX() after TX_DONE.
        } else {
            // IRQ fired but no packet (TX_DONE, etc.)
            // Don't force RX if TX is still in progress (ACK being sent)
            if (!s_pLoRa->isTxInProgress() && s_pLoRa->getMode() != RF_MODE_RX) {
                s_pLoRa->enterRX();
            }
        }

#if HARDWARE_TYPE == 1
        // Check for commands from server
        // JSON: {"cmdId":"xxx", "target":"XX", "params":[msg_id, data...]}
        NetRxCmd_t l_cmd;
        if (vTaskNet_ReceiveCmd(&l_cmd, 0)) {
            uint8_t l_msgId = l_cmd.params[0];
            DEBUG_PRINTF("[RF] CMD: %s target=0x%02X msg_id=0x%02X (%s)\r\n",
                        l_cmd.cmdId, l_cmd.targetAddr, l_msgId, rf_msg_get_name((RfMessageId_t)l_msgId));

            // Dispatch command
            if (l_cmd.targetAddr == 0x00) {
                // =============================================
                // Bridge commands (local execution)
                // params[0] = msg_id determines command type
                // =============================================
                switch (l_msgId) {
                    case RF_MSG_ID_HEARTBEAT:  // 0x20 = ping/heartbeat
                        DEBUG_PRINTF("[RF] PING -> Bridge alive\r\n");
                        break;

                    case RF_MSG_ID_REBOOT:  // 0x11 = reboot
                        DEBUG_PRINTF("[RF] REBOOT -> Rebooting bridge...\r\n");
                        // TODO: Trigger watchdog reboot
                        break;

                    default:
                        DEBUG_PRINTF("[RF] Unknown bridge msg_id: 0x%02X\r\n", l_msgId);
                        break;
                }
            } else {
                // =============================================
                // Slave commands (transparent relay via RF)
                // params[] forwarded directly as RF payload
                // =============================================
                DEBUG_PRINTF("[RF] Route to slave 0x%02X: %d bytes\r\n",
                            l_cmd.targetAddr, l_cmd.paramsLen);

                // Send params[] directly as RF payload (msg_id + data)
                RfProtoResult_t l_rfResult = rf_send_data_with_ack(
                    l_cmd.targetAddr,
                    l_cmd.params,
                    l_cmd.paramsLen,
                    true);  // encrypted

                if (l_rfResult == RF_PROTO_OK) {
                    DEBUG_PRINTF("[RF] CMD sent OK to 0x%02X\r\n", l_cmd.targetAddr);
                } else {
                    DEBUG_PRINTF("[RF] CMD FAILED to 0x%02X (err=%d)\r\n",
                                l_cmd.targetAddr, l_rfResult);
                }
            }

            // Send ACK back to server (confirms receipt, not execution)
            NetTxMsg_t l_ack = {};
            l_ack.type = NET_MSG_TYPE_ACK;
            strncpy(l_ack.data.ack.cmdId, l_cmd.cmdId, sizeof(l_ack.data.ack.cmdId) - 1);
            l_ack.data.ack.status = 0;  // 0 = received OK
            if (vTaskNet_Send(&l_ack, 100)) {
                DEBUG_PRINTF("[RF] ACK sent for %s\r\n", l_cmd.cmdId);
            }
        }
#endif
    }
}
