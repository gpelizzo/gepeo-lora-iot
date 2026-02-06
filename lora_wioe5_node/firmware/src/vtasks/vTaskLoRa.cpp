/**
 * @file    vTaskLoRa.cpp
 * @brief   LoRa task - handles TX queue and RX with state machine
 *
 * Architecture:
 *   - Single task with state machine (IDLE_RX, TX, WAIT_ACK)
 *   - TX requests queued via CRfProtocol::queueTx()
 *   - RX packets dispatched to rxQueue or cmdQueue
 *   - Fully asynchronous, no blocking send()
 */

#include "vTaskLoRa.hpp"
#include "define.h"
#include "CDebug.hpp"
#include "CLoRa.hpp"
#include "CRfProtocol.hpp"
#include "rf_messages.h"
#include "rf_packet.h"

/*===========================================================================*/
/*                          Configuration                                    */
/*===========================================================================*/

#define LORA_TASK_STACK_SIZE    512     /* Stack size in words (2KB) */
#define LORA_TASK_PRIORITY      2       /* Higher priority than LED */

#define TX_QUEUE_POLL_MS        50      /* Poll TX queue every 50ms in IDLE_RX */
#define ACK_TIMEOUT_MS          500     /* ACK timeout per attempt */
#define ACK_MAX_RETRIES         3       /* Max TX retries for ACK */

/*===========================================================================*/
/*                          Static Allocation                                */
/*===========================================================================*/

static StaticTask_t s_loraTaskTCB;
static StackType_t s_loraTaskStack[LORA_TASK_STACK_SIZE];
static TaskHandle_t s_loraTaskHandle = nullptr;

/* RX buffer */
static uint8_t s_rxBuffer[RF_BUFFER_SIZE];

/* Current TX request being processed */
static RfTxRequest_t s_currentTx;
static uint8_t s_txRetryCount = 0;
static uint32_t s_pendingUuid = 0;

/* NVIC bit for radio IRQ (IRQ 50 = bit 18 in ISER[1]) */
#define SUBGHZ_NVIC_BIT  (1UL << 18)

/*===========================================================================*/
/*                          Internal Functions                               */
/*===========================================================================*/

/**
 * @brief Restart RX mode and re-enable NVIC
 */
static void restartRx()
{
    CLoRa& lora = CLoRa::getInstance();

    /* Clear any pending radio IRQ (e.g., txDone from previous TX) */
    lora.processIrq();

    lora.startRx(0);

    /* Ensure radio IRQ line is low before re-enabling NVIC */
    for (int retry = 0; retry < 10; retry++) {
        EXTI->PR2 = (1UL << 12);  /* Clear EXTI pending */
        for (volatile int d = 0; d < 100; d++);
        if ((EXTI->PR2 & (1UL << 12)) == 0) {
            break;
        }
    }

    NVIC->ISER[1] = SUBGHZ_NVIC_BIT;
}

/**
 * @brief Process received packet and dispatch to appropriate queue
 * @return true if ACK received for pending TX
 */
static bool handleRxPacket(int16_t rssi, int8_t snr, uint8_t rxLen)
{
    CRfProtocol& proto = CRfProtocol::getInstance();
    bool ackReceived = false;

    /* Parse packet header */
    if (rxLen < RF_HEADER_SIZE) {
        return false;
    }

    const RfPacketHeader_t* hdr = reinterpret_cast<const RfPacketHeader_t*>(s_rxBuffer);

    /* Check if it's an ACK for our pending TX */
    if (hdr->type == RF_PKT_TYPE_ACK && s_pendingUuid != 0) {
        const uint8_t* payload = s_rxBuffer + RF_HEADER_SIZE;
        uint32_t uuid = rf_packet_get_uuid(payload);
        DBG_PRINTF("ACK uuid=0x%08lX pending=0x%08lX\r\n", uuid, s_pendingUuid);
        if (uuid == s_pendingUuid) {
            DBG_PRINT("ACK match!\r\n");
            ackReceived = true;
            s_pendingUuid = 0;
        }
    } else if (hdr->type == RF_PKT_TYPE_ACK) {
        DBG_PRINTF("ACK but no pending (type=%d)\r\n", hdr->type);
    }

    /* Let protocol layer process the packet (handles crypto, queuing, etc.) */
    RfProtoResult_t result = proto.processRxPacket(s_rxBuffer, rxLen, rssi, snr);

    if (result == RF_PROTO_OK) {
        /* Check if there's data for application (DATA, RESPONSE) */
        RfRxData_t rxData;
        if (proto.receive(&rxData, 0) == RF_PROTO_OK) {
            uint8_t msgId = rf_msg_get_id(rxData.data, rxData.dataLen);
            const char* msgName = rf_msg_get_name(msgId);

            /* Skip logging unknown messages (routed to cmdQueue) */
            if (msgName[0] != '?') {
                DBG_PRINTF("RX [%s] from 0x%02X RSSI:%d SNR:%d\r\n",
                           msgName, rxData.srcAddr, rssi, snr);
            }
        }
    } else if (result == RF_PROTO_INVALID_PACKET) {
        s_rxBuffer[rxLen] = '\0';
        DBG_PRINTF("RAW %d bytes RSSI:%d\r\n", rxLen, rssi);
    }

    return ackReceived;
}

/**
 * @brief Transmit current TX request
 * @return true if TX successful
 */
static bool doTransmit()
{
    CLoRa& lora = CLoRa::getInstance();
    CRfProtocol& proto = CRfProtocol::getInstance();

    /* Build packet */
    RfPacket_t pkt;
    s_pendingUuid = (HAL_GetTick() << 16) | (proto.getSeqNum() & 0xFFFF);
    uint8_t payloadLen = RF_UUID_SIZE + s_currentTx.dataLen;

    rf_packet_init_header(&pkt.header,
                          static_cast<RfPacketType_t>(s_currentTx.type),
                          proto.getNodeAddr(),
                          s_currentTx.dstAddr,
                          payloadLen,
                          proto.getSessionId(),
                          proto.getSeqNum());

    /* Set UUID in payload */
    rf_packet_set_uuid(pkt.payload, s_pendingUuid);

    /* Copy user data after UUID */
    if (s_currentTx.dataLen > 0) {
        memcpy(&pkt.payload[RF_UUID_SIZE], s_currentTx.data, s_currentTx.dataLen);
    }

    /* Encrypt if requested */
    if (s_currentTx.encrypt) {
        if (!proto.encryptPacketPayload(&pkt, &payloadLen)) {
            DBG_PRINT("TX encrypt FAIL\r\n");
            return false;
        }
    }

    /* Increment sequence number after building packet */
    proto.incrementSeqNum();

    /* Disable NVIC during TX */
    NVIC->ICER[1] = SUBGHZ_NVIC_BIT;

    /* Transmit */
    uint8_t totalLen = RF_HEADER_SIZE + payloadLen;
    bool success = lora.send(reinterpret_cast<uint8_t*>(&pkt), totalLen, 1000);

    if (success) {
        DBG_PRINTF("TX %d bytes to 0x%02X uuid=0x%08lX\r\n",
                   s_currentTx.dataLen, s_currentTx.dstAddr, s_pendingUuid);
    } else {
        DBG_PRINT("TX FAILED\r\n");
        s_pendingUuid = 0;
    }

    return success;
}

/**
 * @brief Check if current TX needs ACK
 */
static bool txNeedsAck()
{
    /* Broadcast doesn't need ACK */
    if (s_currentTx.dstAddr == RF_ADDR_BROADCAST) {
        return false;
    }
    /* ACK, HEARTBEAT, and RESPONSE don't need ACK */
    if (s_currentTx.type == RF_PKT_TYPE_ACK ||
        s_currentTx.type == RF_PKT_TYPE_HEARTBEAT ||
        s_currentTx.type == RF_PKT_TYPE_RESPONSE) {
        return false;
    }
    return true;
}

/*===========================================================================*/
/*                          Task Implementation                              */
/*===========================================================================*/

static void vTaskLoRa_Function(void* pvParameters)
{
    (void)pvParameters;

    CLoRa& lora = CLoRa::getInstance();
    CRfProtocol& proto = CRfProtocol::getInstance();

    RfState_t state = RF_STATE_IDLE_RX;
    QueueHandle_t txQueue = proto.getTxQueue();
    uint8_t rxLen = 0;

    DBG_PRINT("LoRa task started (state machine)\r\n");

    /* Start in RX mode */
    if (!lora.startRx(0)) {
        DBG_PRINT("Failed to start RX mode!\r\n");
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    NVIC->ISER[1] = SUBGHZ_NVIC_BIT;
    DBG_PRINT("RX mode started\r\n");

    /* State machine loop */
    for (;;) {
        switch (state) {

        /*---------------------------------------------------------------*/
        case RF_STATE_IDLE_RX:
        /*---------------------------------------------------------------*/
        {
            /* Check TX queue (non-blocking) */
            if (xQueueReceive(txQueue, &s_currentTx, 0) == pdTRUE) {
                s_txRetryCount = 0;
                state = RF_STATE_TX;
                break;
            }

            /* Wait for radio IRQ or timeout to check TX queue again */
            if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TX_QUEUE_POLL_MS))) {
                /* IRQ received - process it */
                lora.processIrq();
                RadioStatus_t stat = lora.getStatus();

                if (stat.rxDone) {
                    if (lora.getRxData(s_rxBuffer, rxLen) && rxLen > 0) {
                        stat = lora.getStatus();
                        handleRxPacket(stat.rssi, stat.snr, rxLen);
                    }
                }

                if (stat.crcError) {
                    DBG_PRINT("CRC error\r\n");
                }

                if (stat.timeout) {
                    DBG_PRINT("RX timeout\r\n");
                }

                restartRx();
            }
            /* Timeout - just loop back to check TX queue */
            break;
        }

        /*---------------------------------------------------------------*/
        case RF_STATE_TX:
        /*---------------------------------------------------------------*/
        {
            if (doTransmit()) {
                if (txNeedsAck()) {
                    state = RF_STATE_WAIT_ACK;
                } else {
                    s_pendingUuid = 0;
                    restartRx();
                    state = RF_STATE_IDLE_RX;
                }
            } else {
                /* TX failed - retry or give up */
                s_txRetryCount++;
                if (s_txRetryCount >= ACK_MAX_RETRIES) {
                    DBG_PRINT("TX failed after retries\r\n");
                    restartRx();
                    state = RF_STATE_IDLE_RX;
                } else {
                    vTaskDelay(pdMS_TO_TICKS(50 + (HAL_GetTick() % 50)));
                    /* Stay in TX state to retry */
                }
            }
            break;
        }

        /*---------------------------------------------------------------*/
        case RF_STATE_WAIT_ACK:
        /*---------------------------------------------------------------*/
        {
            /* Start RX for ACK */
            restartRx();

            /* Consume any stale notification (from txDone IRQ that fired when NVIC re-enabled) */
            ulTaskNotifyTake(pdTRUE, 0);

            /* Wait for IRQ or timeout */
            bool gotNotification = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(ACK_TIMEOUT_MS));

            if (gotNotification) {
                lora.processIrq();
                RadioStatus_t stat = lora.getStatus();
                DBG_PRINTF("IRQ in WAIT_ACK: rx=%d crc=%d to=%d tx=%d\r\n",
                           stat.rxDone, stat.crcError, stat.timeout, stat.txDone);

                if (stat.rxDone) {
                    DBG_PRINT("rxDone\r\n");
                    if (lora.getRxData(s_rxBuffer, rxLen) && rxLen > 0) {
                        stat = lora.getStatus();
                        if (handleRxPacket(stat.rssi, stat.snr, rxLen)) {
                            /* ACK received! */
                            DBG_PRINT("TX success (ACK)\r\n");
                            restartRx();
                            state = RF_STATE_IDLE_RX;
                            break;
                        }
                        /* Not the expected ACK - restart RX and keep waiting */
                        DBG_PRINT("Not expected ACK\r\n");
                        restartRx();
                        break;  /* Stay in WAIT_ACK state */
                    }
                }

                if (stat.crcError) {
                    DBG_PRINT("CRC error (waiting ACK)\r\n");
                    restartRx();
                    break;  /* Stay in WAIT_ACK, don't retry yet */
                }

                if (stat.timeout) {
                    DBG_PRINT("RX timeout in WAIT_ACK\r\n");
                }

                /* Other IRQ (not rxDone, not crcError) - restart RX */
                restartRx();
                break;  /* Stay in WAIT_ACK state */
            }

            /* Real timeout - no IRQ received */
            s_txRetryCount++;
            if (s_txRetryCount >= ACK_MAX_RETRIES) {
                DBG_PRINTF("ACK timeout (retry %d/%d) - giving up\r\n",
                           s_txRetryCount, ACK_MAX_RETRIES);
                s_pendingUuid = 0;
                restartRx();
                state = RF_STATE_IDLE_RX;
            } else {
                DBG_PRINTF("ACK timeout (retry %d/%d)\r\n",
                           s_txRetryCount, ACK_MAX_RETRIES);
                vTaskDelay(pdMS_TO_TICKS(50 + (HAL_GetTick() % 100)));
                state = RF_STATE_TX;  /* Retry transmission */
            }
            break;
        }

        } /* switch */
    } /* for */
}

/*===========================================================================*/
/*                          Public Functions                                 */
/*===========================================================================*/

TaskHandle_t vTaskLoRa_Create()
{
    if (s_loraTaskHandle != nullptr) {
        return s_loraTaskHandle;
    }

    s_loraTaskHandle = xTaskCreateStatic(
        vTaskLoRa_Function,
        "LoRa",
        LORA_TASK_STACK_SIZE,
        nullptr,
        LORA_TASK_PRIORITY,
        s_loraTaskStack,
        &s_loraTaskTCB
    );

    return s_loraTaskHandle;
}

TaskHandle_t vTaskLoRa_GetHandle()
{
    return s_loraTaskHandle;
}
