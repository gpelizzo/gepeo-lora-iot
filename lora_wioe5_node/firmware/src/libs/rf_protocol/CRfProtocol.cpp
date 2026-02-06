/**
 * @file    CRfProtocol.cpp
 * @brief   RF Protocol implementation
 */

#include "CRfProtocol.hpp"
#include "CLoRa.hpp"
#include "CDebug.hpp"
#include "CSettings.hpp"
#include "rf_messages.h"
#include <cstring>

/*===========================================================================*/
/*                          Singleton Instance                               */
/*===========================================================================*/

CRfProtocol& CRfProtocol::getInstance()
{
    static CRfProtocol instance;
    return instance;
}

/*===========================================================================*/
/*                          Initialization                                   */
/*===========================================================================*/

RfProtoResult_t CRfProtocol::init()
{
    if (m_initialized) {
        return RF_PROTO_OK;
    }

    /* Check that CLoRa is initialized */
    if (!CLoRa::getInstance().isInitialized()) {
        return RF_PROTO_NOT_INIT;
    }

    /* Create TX mutex (static) */
    m_txMutex = xSemaphoreCreateMutexStatic(&m_txMutexBuffer);
    if (m_txMutex == nullptr) {
        return RF_PROTO_ERROR;
    }

    /* Create ACK semaphore (static) */
    m_ackSem = xSemaphoreCreateBinaryStatic(&m_ackSemBuffer);
    if (m_ackSem == nullptr) {
        return RF_PROTO_ERROR;
    }

    /* Create RX queue (static) */
    m_rxQueue = xQueueCreateStatic(
        RX_QUEUE_SIZE,
        sizeof(RfRxData_t),
        m_rxQueueStorage,
        &m_rxQueueBuffer
    );
    if (m_rxQueue == nullptr) {
        return RF_PROTO_ERROR;
    }

    /* Create TX queue (static) */
    m_txQueue = xQueueCreateStatic(
        TX_QUEUE_SIZE,
        sizeof(RfTxRequest_t),
        m_txQueueStorage,
        &m_txQueueBuffer
    );
    if (m_txQueue == nullptr) {
        return RF_PROTO_ERROR;
    }

    /* Create CMD queue (static) */
    m_cmdQueue = xQueueCreateStatic(
        CMD_QUEUE_SIZE,
        sizeof(RfCommand_t),
        m_cmdQueueStorage,
        &m_cmdQueueBuffer
    );
    if (m_cmdQueue == nullptr) {
        return RF_PROTO_ERROR;
    }

    /* Generate random session ID and sequence number using hardware RNG
     * This ensures unique nonces after each reset (critical for AES-CTR security)
     *
     * STM32WL RNG requires 48MHz clock. We temporarily switch MSI to 48MHz,
     * generate random numbers, then restore original MSI configuration. */
    bool rngOk = false;

    /* Save current MSI range */
    uint32_t savedMsiRange = __HAL_RCC_GET_MSI_RANGE();

    /* Switch MSI to 48MHz for RNG (Range 11 = 48MHz) */
    __HAL_RCC_MSI_RANGE_CONFIG(RCC_MSIRANGE_11);

    /* Select MSI as RNG clock source */
    __HAL_RCC_RNG_CONFIG(RCC_RNGCLKSOURCE_MSI);

    /* Enable RNG clock */
    __HAL_RCC_RNG_CLK_ENABLE();

    /* Small delay for clock stabilization */
    for (volatile int i = 0; i < 1000; i++) { __NOP(); }

    RNG_HandleTypeDef hRng = {};
    hRng.Instance = RNG;

    if (HAL_RNG_Init(&hRng) == HAL_OK) {
        uint32_t randomValue;

        /* Generate random session ID (non-zero) */
        if (HAL_RNG_GenerateRandomNumber(&hRng, &randomValue) == HAL_OK) {
            m_sessionId = (uint8_t)(randomValue & 0xFF);
            if (m_sessionId == 0) {
                m_sessionId = 1;
            }
            rngOk = true;
        }

        /* Generate random starting sequence number (v2.2: 32-bit) */
        if (rngOk && HAL_RNG_GenerateRandomNumber(&hRng, &m_seqNum) != HAL_OK) {
            rngOk = false;
        }

        HAL_RNG_DeInit(&hRng);
    }

    /* Disable RNG clock */
    __HAL_RCC_RNG_CLK_DISABLE();

    /* Restore original MSI range */
    __HAL_RCC_MSI_RANGE_CONFIG(savedMsiRange);

    /* Fallback to tick counter + unique ID if RNG failed */
    if (!rngOk) {
        DBG_PRINT("RNG failed, using UID fallback\r\n");
        /* Mix tick with MCU unique ID for better entropy */
        uint32_t uid = HAL_GetUIDw0() ^ HAL_GetUIDw1() ^ HAL_GetUIDw2();
        uint32_t tick = HAL_GetTick();
        m_sessionId = (uint8_t)((tick ^ uid) & 0xFF);
        if (m_sessionId == 0) {
            m_sessionId = 1;
        }
        m_seqNum = tick ^ (uid >> 8);
    }

    DBG_PRINTF("RNG: session=0x%02X seq=0x%08lX (%s)\r\n",
               m_sessionId, m_seqNum, rngOk ? "HW" : "fallback");

    /* Get addresses from settings */
    CSettings& settings = CSettings::getInstance();
    m_nodeAddr = settings.getRfDeviceAddress();
    m_masterAddr = settings.getRfMasterAddress();

    /* Initialize crypto with PSK from settings */
    if (!CCrypto::getInstance().init(settings.getPsk())) {
        DBG_PRINT("Crypto init FAIL\r\n");
        return RF_PROTO_ERROR;
    }

    m_initialized = true;
    DBG_PRINTF("RfProtocol init OK (node=0x%02X, master=0x%02X, session=0x%02X)\r\n",
               m_nodeAddr, m_masterAddr, m_sessionId);

    return RF_PROTO_OK;
}

/*===========================================================================*/
/*                          Send Functions                                   */
/*===========================================================================*/

RfProtoResult_t CRfProtocol::send(uint8_t dstAddr, const uint8_t* data, uint8_t len,
                                   RfPacketType_t type, bool encrypt)
{
    if (!m_initialized) {
        return RF_PROTO_NOT_INIT;
    }

    if (data == nullptr || len == 0 || len > RF_MAX_USER_DATA) {
        return RF_PROTO_INVALID_PARAM;
    }

    /* Take TX mutex */
    if (xSemaphoreTake(m_txMutex, pdMS_TO_TICKS(RF_TX_MUTEX_TIMEOUT_MS)) != pdTRUE) {
        return RF_PROTO_TX_BUSY;
    }

    RfProtoResult_t result = RF_PROTO_ERROR;
    bool needsAck = (dstAddr != RF_ADDR_BROADCAST) &&
                    (type == RF_PKT_TYPE_DATA || type == RF_PKT_TYPE_CMD);

    /* Build packet */
    RfPacket_t pkt;
    uint32_t uuid = generateUuid();
    uint8_t payloadLen = RF_UUID_SIZE + len;

    rf_packet_init_header(&pkt.header, type, m_nodeAddr, dstAddr, payloadLen, m_sessionId, m_seqNum);
    rf_packet_set_uuid(pkt.payload, uuid);
    memcpy(&pkt.payload[RF_UUID_SIZE], data, len);

    /* Encrypt payload if requested */
    if (encrypt) {
        /* Set encrypted flag BEFORE encryption (MAC includes flags byte) */
        pkt.header.flags |= RF_FLAG_ENCRYPTED;

        /* Encrypt payload (UUID + user_data) and append MAC */
        if (!encryptPayload(pkt.payload, &payloadLen, &pkt.header)) {
            DBG_PRINT("Encrypt FAIL\r\n");
            xSemaphoreGive(m_txMutex);
            return RF_PROTO_ERROR;
        }

        /* Update header with new payload length (includes MAC) */
        pkt.header.payloadLen = payloadLen;
    }

    /* Increment sequence number */
    m_seqNum++;

    /* Send with retry if ACK needed */
    for (uint8_t retry = 0; retry < RF_MAX_RETRIES; retry++) {
        result = sendRawPacket(&pkt);
        if (result != RF_PROTO_OK) {
            m_txErrors++;
            continue;
        }

        m_txCount++;

        if (!needsAck) {
            /* Broadcast or no-ACK type - done */
            result = RF_PROTO_OK;
            break;
        }

        /* Wait for ACK */
        m_pendingUuid = uuid;
        m_waitingForAck = true;

        if (xSemaphoreTake(m_ackSem, pdMS_TO_TICKS(RF_ACK_TIMEOUT_MS)) == pdTRUE) {
            /* ACK received */
            m_waitingForAck = false;
            m_ackSuccess++;
            result = RF_PROTO_OK;
            break;
        }

        /* Timeout - retry with random backoff */
        m_waitingForAck = false;
        DBG_PRINTF("ACK timeout (retry %d/%d)\r\n", retry + 1, RF_MAX_RETRIES);

        if (retry < RF_MAX_RETRIES - 1) {
            /* Random backoff 50-150ms before retry */
            vTaskDelay(pdMS_TO_TICKS(50 + (HAL_GetTick() % 100)));
        }

        if (retry == RF_MAX_RETRIES - 1) {
            m_ackFailed++;
            result = RF_PROTO_TIMEOUT;
        }
    }

    xSemaphoreGive(m_txMutex);
    return result;
}

RfProtoResult_t CRfProtocol::sendHeartbeat(uint8_t dstAddr)
{
    if (!m_initialized) {
        return RF_PROTO_NOT_INIT;
    }

    /* Take TX mutex */
    if (xSemaphoreTake(m_txMutex, pdMS_TO_TICKS(RF_TX_MUTEX_TIMEOUT_MS)) != pdTRUE) {
        return RF_PROTO_TX_BUSY;
    }

    /* Build heartbeat packet (just UUID, no user data) */
    RfPacket_t pkt;
    uint32_t uuid = generateUuid();

    rf_packet_init_header(&pkt.header, RF_PKT_TYPE_HEARTBEAT, m_nodeAddr, dstAddr,
                          RF_UUID_SIZE, m_sessionId, m_seqNum);
    rf_packet_set_uuid(pkt.payload, uuid);

    m_seqNum++;

    RfProtoResult_t result = sendRawPacket(&pkt);
    if (result == RF_PROTO_OK) {
        m_txCount++;
    } else {
        m_txErrors++;
    }

    xSemaphoreGive(m_txMutex);
    return result;
}

RfProtoResult_t CRfProtocol::sendRawPacket(const RfPacket_t* pkt)
{
    CLoRa& lora = CLoRa::getInstance();
    uint8_t totalLen = rf_packet_total_size(&pkt->header);

    if (!lora.send(reinterpret_cast<const uint8_t*>(pkt), totalLen, 1000)) {
        return RF_PROTO_ERROR;
    }

    return RF_PROTO_OK;
}

RfProtoResult_t CRfProtocol::sendAck(uint8_t dstAddr, uint32_t uuid)
{
    /* Small delay to let transmitter switch to RX mode after TX_DONE */
    vTaskDelay(pdMS_TO_TICKS(10));

    /* Build ACK packet */
    RfPacket_t pkt;

    rf_packet_init_header(&pkt.header, RF_PKT_TYPE_ACK, m_nodeAddr, dstAddr,
                          RF_UUID_SIZE, m_sessionId, m_seqNum);
    rf_packet_set_uuid(pkt.payload, uuid);

    m_seqNum++;

    RfProtoResult_t result = sendRawPacket(&pkt);
    if (result != RF_PROTO_OK) {
        DBG_PRINT("ACK send FAILED\r\n");
    }
    return result;
}

/*===========================================================================*/
/*                          Receive Functions                                */
/*===========================================================================*/

RfProtoResult_t CRfProtocol::processRxPacket(const uint8_t* rawData, uint8_t rawLen,
                                              int16_t rssi, int8_t snr)
{
    if (!m_initialized) {
        return RF_PROTO_NOT_INIT;
    }

    if (rawData == nullptr || rawLen < RF_HEADER_SIZE) {
        return RF_PROTO_INVALID_PACKET;
    }

    /* Parse header */
    const RfPacketHeader_t* hdr = reinterpret_cast<const RfPacketHeader_t*>(rawData);

    /* Validate packet */
    if (!rf_packet_is_valid(hdr)) {
        DBG_PRINT("Invalid packet\r\n");
        return RF_PROTO_INVALID_PACKET;
    }

    /* Check if packet is for us */
    if (!rf_packet_is_for_me(hdr, m_nodeAddr)) {
        /* Not for us - silent ignore */
        return RF_PROTO_OK;
    }

    /* Anti-replay check (v2.2) - skip for ACK packets */
    if (hdr->type != RF_PKT_TYPE_ACK) {
        if (!checkReplay(hdr->srcAddr, hdr->sessionId, hdr->seqNum)) {
            m_rxDuplicates++;
            return RF_PROTO_OK;  /* Replay detected - ignore silently */
        }
    }

    /* Check payload length matches */
    if (rawLen != RF_HEADER_SIZE + hdr->payloadLen) {
        DBG_PRINT("Packet length mismatch\r\n");
        return RF_PROTO_INVALID_PACKET;
    }

    const uint8_t* payload = rawData + RF_HEADER_SIZE;
    uint32_t uuid = rf_packet_get_uuid(payload);

    m_rxCount++;

    /* Handle by packet type */
    switch (hdr->type) {
        case RF_PKT_TYPE_ACK:
            /* Check if this ACK matches our pending UUID */
            if (m_waitingForAck && uuid == m_pendingUuid) {
                m_pendingUuid = 0;
                xSemaphoreGive(m_ackSem);
            }
            break;

        case RF_PKT_TYPE_DATA:
        case RF_PKT_TYPE_CMD:
        case RF_PKT_TYPE_RESPONSE:
            {
                /* UUID for ACK - will be updated after decryption if encrypted */
                uint32_t ackUuid = uuid;
                uint8_t userData[RF_MAX_USER_DATA];
                uint8_t userDataLen = 0;

                /* Check for encrypted payload (payload = UUID + ciphertext + MAC) */
                uint8_t payloadLen = hdr->payloadLen;

                if (payloadLen > RF_UUID_SIZE + RF_MAC_SIZE) {
                    /* Encrypted: decrypt full payload (UUID + user_data + MAC) */
                    uint8_t tempPayload[RF_PROTO_MAX_PAYLOAD];
                    memcpy(tempPayload, payload, payloadLen);

                    /* Decrypt payload (MAC is over header + UUID + user_data) */
                    if (decryptPayload(tempPayload, payloadLen, hdr)) {
                        /* Extract UUID from DECRYPTED payload */
                        ackUuid = rf_packet_get_uuid(tempPayload);

                        /* Copy decrypted user_data (after UUID, before MAC) */
                        userDataLen = payloadLen - RF_UUID_SIZE - RF_MAC_SIZE;
                        if (userDataLen > 0) {
                            memcpy(userData, &tempPayload[RF_UUID_SIZE], userDataLen);
                        }
                    } else {
                        DBG_PRINT("Decrypt FAIL\r\n");
                        return RF_PROTO_ERROR;
                    }
                } else {
                    /* Unencrypted or no user data */
                    userDataLen = (payloadLen > RF_UUID_SIZE) ?
                                  (payloadLen - RF_UUID_SIZE) : 0;
                    if (userDataLen > 0) {
                        memcpy(userData, &payload[RF_UUID_SIZE], userDataLen);
                    }
                }

                /* Send ACK first if needed (unicast DATA/CMD packets) */
                if (rf_packet_needs_ack(hdr)) {
                    sendAck(hdr->srcAddr, ackUuid);
                }

                /* Route to cmdQueue or rxQueue based on packet type and message ID */
                bool routeToCmdQueue = false;
                uint8_t msgId = (userDataLen >= 1) ? userData[0] : 0xFF;

                if (hdr->type == RF_PKT_TYPE_CMD && userDataLen >= 1) {
                    /* CMD packet type: always route to cmdQueue */
                    routeToCmdQueue = true;
                } else if (userDataLen >= 1 && msgId >= 0x10 && msgId <= 0x1F) {
                    /* Command message (0x10-0x1F): route to cmdQueue regardless of packet type */
                    routeToCmdQueue = true;
                }

                if (routeToCmdQueue) {
                    /* Route to cmdQueue: first byte is command ID or message ID */
                    RfCommand_t cmd;
                    cmd.srcAddr = hdr->srcAddr;
                    cmd.cmdId = userData[0];
                    cmd.paramsLen = (userDataLen > 1) ? (userDataLen - 1) : 0;
                    if (cmd.paramsLen > 0 && cmd.paramsLen <= RF_CMD_PARAMS_MAX) {
                        memcpy(cmd.params, &userData[1], cmd.paramsLen);
                    }

                    if (xQueueSend(m_cmdQueue, &cmd, 0) != pdTRUE) {
                        DBG_PRINT("CMD queue full!\r\n");
                        return RF_PROTO_QUEUE_FULL;
                    }
                } else {
                    /* DATA/RESPONSE packet: queue to rxQueue */
                    RfRxData_t rxData;
                    rxData.srcAddr = hdr->srcAddr;
                    rxData.type = hdr->type;
                    rxData.rssi = rssi;
                    rxData.snr = snr;
                    rxData.uuid = ackUuid;
                    rxData.dataLen = userDataLen;
                    if (userDataLen > 0) {
                        memcpy(rxData.data, userData, userDataLen);
                    }

                    if (xQueueSend(m_rxQueue, &rxData, 0) != pdTRUE) {
                        DBG_PRINT("RX queue full!\r\n");
                        return RF_PROTO_QUEUE_FULL;
                    }
                }
            }
            break;

        case RF_PKT_TYPE_HEARTBEAT:
            /* Log heartbeat (don't queue) */
            DBG_PRINTF("HB from 0x%02X\r\n", hdr->srcAddr);
            break;

        default:
            break;
    }

    return RF_PROTO_OK;
}

RfProtoResult_t CRfProtocol::receive(RfRxData_t* rxData, uint32_t timeoutMs)
{
    if (!m_initialized) {
        return RF_PROTO_NOT_INIT;
    }

    if (rxData == nullptr) {
        return RF_PROTO_INVALID_PARAM;
    }

    TickType_t ticks = (timeoutMs == 0) ? 0 : pdMS_TO_TICKS(timeoutMs);

    if (xQueueReceive(m_rxQueue, rxData, ticks) == pdTRUE) {
        return RF_PROTO_OK;
    }

    return RF_PROTO_TIMEOUT;
}

uint8_t CRfProtocol::getRxQueueCount() const
{
    if (m_rxQueue == nullptr) {
        return 0;
    }
    return (uint8_t)uxQueueMessagesWaiting(m_rxQueue);
}

bool CRfProtocol::queueTx(const RfTxRequest_t* req)
{
    if (m_txQueue == nullptr || req == nullptr) {
        return false;
    }

    if (req->dataLen > RF_MAX_USER_DATA) {
        return false;
    }

    return xQueueSend(m_txQueue, req, 0) == pdTRUE;
}

bool CRfProtocol::queueTxFromISR(const RfTxRequest_t* req, BaseType_t* pxHigherPriorityTaskWoken)
{
    if (m_txQueue == nullptr || req == nullptr) {
        return false;
    }

    if (req->dataLen > RF_MAX_USER_DATA) {
        return false;
    }

    return xQueueSendFromISR(m_txQueue, req, pxHigherPriorityTaskWoken) == pdTRUE;
}

uint8_t CRfProtocol::getTxQueueCount() const
{
    if (m_txQueue == nullptr) {
        return 0;
    }
    return (uint8_t)uxQueueMessagesWaiting(m_txQueue);
}

bool CRfProtocol::encryptPacketPayload(RfPacket_t* pkt, uint8_t* payloadLen)
{
    if (pkt == nullptr || payloadLen == nullptr) {
        return false;
    }

    /* Set encrypted flag BEFORE encryption (MAC includes flags byte) */
    pkt->header.flags |= RF_FLAG_ENCRYPTED;

    /* Encrypt payload and append MAC */
    if (!encryptPayload(pkt->payload, payloadLen, &pkt->header)) {
        return false;
    }

    /* Update header with new payload length (includes MAC) */
    pkt->header.payloadLen = *payloadLen;

    return true;
}

/*===========================================================================*/
/*                          Helper Functions                                 */
/*===========================================================================*/

uint32_t CRfProtocol::generateUuid()
{
    /* Simple UUID based on tick counter and sequence */
    uint32_t tick = HAL_GetTick();
    return (tick << 16) | (m_seqNum & 0xFFFF);
}

/*===========================================================================*/
/*                          Crypto Functions                                 */
/*===========================================================================*/

void CRfProtocol::generateNonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader)
{
    /* Nonce format v2.2 (12 bytes):
     * [session_id 1B][src_addr 1B][zeros 6B][seq_num 4B BIG-ENDIAN]
     *
     * v2.2: seq_num is now 32-bit, stored in big-endian in bytes 8-11
     */
    memset(pNonce, 0, RF_NONCE_SIZE);
    pNonce[0] = pHeader->sessionId;
    pNonce[1] = pHeader->srcAddr;
    /* pNonce[2..7] = 0 (6 bytes) */
    /* seq_num in BIG-ENDIAN (4 bytes) */
    pNonce[8]  = (pHeader->seqNum >> 24) & 0xFF;  /* seq byte 3 (MSB) */
    pNonce[9]  = (pHeader->seqNum >> 16) & 0xFF;  /* seq byte 2 */
    pNonce[10] = (pHeader->seqNum >> 8) & 0xFF;   /* seq byte 1 */
    pNonce[11] = pHeader->seqNum & 0xFF;          /* seq byte 0 (LSB) */
}

/**
 * @brief Anti-replay protection (v2.2)
 *        Check if packet is valid (not a replay attack)
 * @param srcAddr Source address of packet
 * @param sessionId Session ID from packet header
 * @param seqNum Sequence number from packet header
 * @return true = packet is valid (accept), false = replay detected (reject)
 */
bool CRfProtocol::checkReplay(uint8_t srcAddr, uint8_t sessionId, uint32_t seqNum)
{
    /* 1. Find existing state for this source */
    ReplayState* pState = nullptr;
    int emptySlot = -1;

    for (uint8_t i = 0; i < RF_MAX_TRACKED_SOURCES; i++) {
        if (m_replayStates[i].srcAddr == srcAddr) {
            pState = &m_replayStates[i];
            break;
        }
        if (m_replayStates[i].srcAddr == 0 && emptySlot < 0) {
            emptySlot = static_cast<int>(i);
        }
    }

    /* 2. New source - create entry and accept */
    if (pState == nullptr) {
        if (emptySlot < 0) {
            emptySlot = 0;  /* Overwrite first slot if table full */
        }
        pState = &m_replayStates[emptySlot];
        pState->srcAddr = srcAddr;
        pState->sessionId = sessionId;
        pState->lastSeq = seqNum;
        pState->bitmap = 1;  /* Mark current seq as received */
        return true;
    }

    /* 3. Session ID changed = source rebooted, reset state and accept */
    if (pState->sessionId != sessionId) {
        pState->sessionId = sessionId;
        pState->lastSeq = seqNum;
        pState->bitmap = 1;
        return true;
    }

    /* 4. Calculate difference from last known sequence */
    int32_t diff = static_cast<int32_t>(seqNum - pState->lastSeq);

    if (diff > 0) {
        /* 4a. New packet (ahead of lastSeq) - accept */
        if (diff > RF_SEQ_MAX_JUMP) {
            /* Big jump - suspicious but accept and reset */
            pState->lastSeq = seqNum;
            pState->bitmap = 1;
            return true;
        }

        /* Shift bitmap and mark new seq */
        if (diff >= 64) {
            pState->bitmap = 1;  /* All old entries expire */
        } else {
            pState->bitmap <<= diff;
            pState->bitmap |= 1;
        }
        pState->lastSeq = seqNum;
        return true;

    } else if (diff == 0) {
        /* 4b. Exact same seqNum - REPLAY, reject */
        return false;

    } else {
        /* 4c. Old packet (behind lastSeq) */
        uint32_t age = static_cast<uint32_t>(-diff);

        if (age >= RF_REPLAY_WINDOW_SIZE) {
            /* Too old - outside window, reject */
            return false;
        }

        /* Check if already received */
        uint64_t mask = static_cast<uint64_t>(1) << age;
        if (pState->bitmap & mask) {
            /* Already received - REPLAY, reject */
            return false;
        }

        /* Not yet received - accept and mark */
        pState->bitmap |= mask;
        return true;
    }
}

bool CRfProtocol::encryptPayload(uint8_t* pPayload, uint8_t* pPayloadLen,
                                  const RfPacketHeader_t* pHeader)
{
    uint8_t plaintextLen = *pPayloadLen;
    if (plaintextLen == 0 || plaintextLen > RF_MAX_USER_DATA) {
        return false;
    }

    CCrypto& crypto = CCrypto::getInstance();

    /* Generate nonce from header */
    uint8_t nonce[RF_NONCE_SIZE];
    generateNonce(nonce, pHeader);

    /* Calculate MAC over header + plaintext
     * IMPORTANT: Bridge computes MAC with payload_len = final wire value (plaintext + MAC)
     * So we must use the same value for compatibility
     * v2.2: payloadLen is at byte 9 (was byte 7 in v2.1) */
    uint8_t macInput[RF_HEADER_SIZE + RF_MAX_USER_DATA];
    memcpy(macInput, pHeader, RF_HEADER_SIZE);
    macInput[9] = plaintextLen + RF_MAC_SIZE;  /* byte 9 = payloadLen as it appears on wire */
    memcpy(macInput + RF_HEADER_SIZE, pPayload, plaintextLen);

    uint8_t mac[RF_MAC_SIZE];
    if (!crypto.aesCmac(macInput, RF_HEADER_SIZE + plaintextLen, mac, RF_MAC_SIZE)) {
        return false;
    }

    /* Encrypt payload in-place (AES-CTR) */
    if (!crypto.aesCtr(nonce, pPayload, pPayload, plaintextLen)) {
        return false;
    }

    /* Append MAC to end of ciphertext */
    memcpy(pPayload + plaintextLen, mac, RF_MAC_SIZE);

    /* Update payload length to include MAC */
    *pPayloadLen = plaintextLen + RF_MAC_SIZE;

    return true;
}

bool CRfProtocol::decryptPayload(uint8_t* pPayload, uint8_t payloadLen,
                                  const RfPacketHeader_t* pHeader)
{
    if (payloadLen <= RF_MAC_SIZE) {
        return false;  /* No data to decrypt */
    }

    CCrypto& crypto = CCrypto::getInstance();
    uint8_t ciphertextLen = payloadLen - RF_MAC_SIZE;

    /* Extract received MAC from end of payload */
    uint8_t receivedMac[RF_MAC_SIZE];
    memcpy(receivedMac, pPayload + ciphertextLen, RF_MAC_SIZE);

    /* Generate nonce from header */
    uint8_t nonce[RF_NONCE_SIZE];
    generateNonce(nonce, pHeader);

    /* Decrypt payload in-place (CTR mode) */
    if (!crypto.aesCtr(nonce, pPayload, pPayload, ciphertextLen)) {
        return false;
    }

    /* Calculate expected MAC over header + decrypted plaintext
     * IMPORTANT: Bridge computes MAC with payload_len as it appears on wire (includes MAC)
     * The received header already has this value, so use as-is
     * v2.2: payloadLen is at byte 9 (was byte 7 in v2.1) */
    uint8_t macInput[RF_HEADER_SIZE + RF_MAX_USER_DATA];
    memcpy(macInput, pHeader, RF_HEADER_SIZE);
    /* macInput[9] already = payloadLen (ciphertextLen + MAC) from received header - correct! */
    memcpy(macInput + RF_HEADER_SIZE, pPayload, ciphertextLen);

    uint8_t expectedMac[RF_MAC_SIZE];
    if (!crypto.aesCmac(macInput, RF_HEADER_SIZE + ciphertextLen,
                        expectedMac, RF_MAC_SIZE)) {
        return false;
    }

    /* Verify MAC (constant-time comparison) */
    uint8_t diff = 0;
    for (uint8_t i = 0; i < RF_MAC_SIZE; i++) {
        diff |= receivedMac[i] ^ expectedMac[i];
    }

    return (diff == 0);
}
