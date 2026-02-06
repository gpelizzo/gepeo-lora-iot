/**
 * @file    CRfProtocol.hpp
 * @brief   RF Protocol class - handles packet TX/RX with ACK/retry
 */

#ifndef CRF_PROTOCOL_HPP
#define CRF_PROTOCOL_HPP

#include <cstdint>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"

#include "rf_config.h"
#include "rf_types.h"
#include "rf_packet.h"
#include "CCrypto.hpp"

/* Forward declaration */
class CLoRa;

/**
 * @brief RF Protocol singleton class
 */
class CRfProtocol {
public:
    /**
     * @brief Get singleton instance
     */
    static CRfProtocol& getInstance();

    /**
     * @brief Initialize protocol (call after CLoRa::init)
     * @return RF_PROTO_OK on success
     */
    RfProtoResult_t init();

    /**
     * @brief Check if protocol is initialized
     */
    bool isInitialized() const { return m_initialized; }

    /**
     * @brief Send data packet (with ACK for unicast)
     * @param dstAddr Destination address (0x00=broadcast, no ACK)
     * @param data    User data to send
     * @param len     Data length (max RF_MAX_USER_DATA)
     * @param type    Packet type (default: DATA)
     * @param encrypt Encrypt payload (default: true)
     * @return RF_PROTO_OK, RF_PROTO_TIMEOUT, or error
     */
    RfProtoResult_t send(uint8_t dstAddr, const uint8_t* data, uint8_t len,
                         RfPacketType_t type, bool encrypt);

    /**
     * @brief Send heartbeat packet (no ACK)
     * @param dstAddr Destination (usually broadcast 0x00)
     * @return RF_PROTO_OK or error
     */
    RfProtoResult_t sendHeartbeat(uint8_t dstAddr = RF_ADDR_BROADCAST);

    /**
     * @brief Process received raw packet from radio
     * @param rawData Raw packet data from radio
     * @param rawLen  Raw packet length
     * @param rssi    RSSI value
     * @param snr     SNR value
     * @return RF_PROTO_OK if valid packet processed
     */
    RfProtoResult_t processRxPacket(const uint8_t* rawData, uint8_t rawLen,
                                     int16_t rssi, int8_t snr);

    /**
     * @brief Receive data from RX queue (blocking)
     * @param rxData  Output: received data structure
     * @param timeoutMs Timeout in ms (0 = no wait, portMAX_DELAY = forever)
     * @return RF_PROTO_OK if data received, RF_PROTO_TIMEOUT otherwise
     */
    RfProtoResult_t receive(RfRxData_t* rxData, uint32_t timeoutMs);

    /**
     * @brief Get number of items in RX queue
     */
    uint8_t getRxQueueCount() const;

    /**
     * @brief Queue a TX request (non-blocking)
     * @param req TX request to queue
     * @return true if queued, false if queue full
     */
    bool queueTx(const RfTxRequest_t* req);

    /**
     * @brief Queue a TX request from ISR context
     * @param req TX request to queue
     * @param pxHigherPriorityTaskWoken Set to pdTRUE if context switch needed
     * @return true if queued, false if queue full
     */
    bool queueTxFromISR(const RfTxRequest_t* req, BaseType_t* pxHigherPriorityTaskWoken);

    /**
     * @brief Get number of items in TX queue
     */
    uint8_t getTxQueueCount() const;

    /**
     * @brief Get TX queue handle (for vTaskLoRa)
     */
    QueueHandle_t getTxQueue() const { return m_txQueue; }

    /**
     * @brief Get command queue handle (for vTaskCmd)
     */
    QueueHandle_t getCmdQueue() const { return m_cmdQueue; }

    /**
     * @brief Get ACK semaphore handle (for vTaskLoRa)
     */
    SemaphoreHandle_t getAckSem() const { return m_ackSem; }

    /**
     * @brief Get session ID
     */
    uint8_t getSessionId() const { return m_sessionId; }

    /**
     * @brief Get current sequence number (v2.2: 32-bit)
     */
    uint32_t getSeqNum() const { return m_seqNum; }

    /**
     * @brief Get TX statistics
     */
    uint32_t getTxCount() const { return m_txCount; }
    uint32_t getTxErrors() const { return m_txErrors; }
    uint32_t getAckSuccess() const { return m_ackSuccess; }
    uint32_t getAckFailed() const { return m_ackFailed; }

    /**
     * @brief Get RX statistics
     */
    uint32_t getRxCount() const { return m_rxCount; }

    /**
     * @brief Get configured addresses (from settings)
     */
    uint8_t getNodeAddr() const { return m_nodeAddr; }
    uint8_t getMasterAddr() const { return m_masterAddr; }

    /**
     * @brief Increment sequence number (for vTaskLoRa)
     */
    void incrementSeqNum() { m_seqNum++; }

    /**
     * @brief Encrypt packet payload in-place (for vTaskLoRa)
     * @param pkt Packet to encrypt (header must be initialized)
     * @param payloadLen Current payload length, updated with MAC
     * @return true if successful
     */
    bool encryptPacketPayload(RfPacket_t* pkt, uint8_t* payloadLen);

    /* Delete copy constructor and assignment */
    CRfProtocol(const CRfProtocol&) = delete;
    CRfProtocol& operator=(const CRfProtocol&) = delete;

private:
    CRfProtocol() = default;

    /* Internal methods */
    RfProtoResult_t sendRawPacket(const RfPacket_t* pkt);
    RfProtoResult_t sendAck(uint8_t dstAddr, uint32_t uuid);
    uint32_t generateUuid();

    /* Crypto methods */
    void generateNonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader);
    bool encryptPayload(uint8_t* pPayload, uint8_t* pPayloadLen,
                        const RfPacketHeader_t* pHeader);
    bool decryptPayload(uint8_t* pPayload, uint8_t payloadLen,
                        const RfPacketHeader_t* pHeader);

    /* State */
    bool m_initialized = false;
    uint8_t m_sessionId = 0;
    uint32_t m_seqNum = 0;                  /* v2.2: 32-bit sequence number */
    uint8_t m_nodeAddr = RF_ADDR_NODE;      /* This node's RF address (from settings) */
    uint8_t m_masterAddr = RF_ADDR_GATEWAY; /* Master/gateway address (from settings) */

    /* Pending ACK tracking */
    volatile uint32_t m_pendingUuid = 0;
    volatile bool m_waitingForAck = false;

    /* Statistics */
    uint32_t m_txCount = 0;
    uint32_t m_txErrors = 0;
    uint32_t m_ackSuccess = 0;
    uint32_t m_ackFailed = 0;
    uint32_t m_rxCount = 0;
    uint32_t m_rxDuplicates = 0;

    /* Anti-replay protection (v2.2) */
    struct ReplayState {
        uint8_t  srcAddr;       /* Source address (0 = slot empty) */
        uint8_t  sessionId;     /* Session ID (detect reboot) */
        uint32_t lastSeq;       /* Highest sequence number received */
        uint64_t bitmap;        /* Bitmap of last 64 seq numbers */
    };
    ReplayState m_replayStates[RF_MAX_TRACKED_SOURCES] = {};
    bool checkReplay(uint8_t srcAddr, uint8_t sessionId, uint32_t seqNum);

    /* FreeRTOS objects (static allocation) */
    StaticSemaphore_t m_txMutexBuffer;
    SemaphoreHandle_t m_txMutex = nullptr;

    StaticSemaphore_t m_ackSemBuffer;
    SemaphoreHandle_t m_ackSem = nullptr;

    static constexpr uint8_t RX_QUEUE_SIZE = 4;
    StaticQueue_t m_rxQueueBuffer;
    uint8_t m_rxQueueStorage[RX_QUEUE_SIZE * sizeof(RfRxData_t)];
    QueueHandle_t m_rxQueue = nullptr;

    static constexpr uint8_t TX_QUEUE_SIZE = 8;
    StaticQueue_t m_txQueueBuffer;
    uint8_t m_txQueueStorage[TX_QUEUE_SIZE * sizeof(RfTxRequest_t)];
    QueueHandle_t m_txQueue = nullptr;

    static constexpr uint8_t CMD_QUEUE_SIZE = 4;
    StaticQueue_t m_cmdQueueBuffer;
    uint8_t m_cmdQueueStorage[CMD_QUEUE_SIZE * sizeof(RfCommand_t)];
    QueueHandle_t m_cmdQueue = nullptr;
};

#endif /* CRF_PROTOCOL_HPP */
