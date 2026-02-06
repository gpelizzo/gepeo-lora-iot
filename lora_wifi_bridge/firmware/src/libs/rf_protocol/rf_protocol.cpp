/**
 * @file rf_protocol.cpp
 * @brief RF Protocol v2.2 - Implementation
 *
 * Centralized encryption/decryption, ACK handling, FreeRTOS synchronization.
 * v2.2 adds anti-replay protection with sliding window bitmap.
 *
 * @see docs/RF_IMPLEMENTATION.md
 */

#include "rf_protocol.h"
#include "config.h"
#include "libs/crypto/ICryptoProvider.h"
#include "libs/drivers/rf/IRfTransceiver.h"
#include "libs/utils/debug/debug_config.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include "queue.h"
#include <string.h>

//==============================================================================
// Static Variables (module scope)
//==============================================================================

// Configuration (cached from init)
static uint8_t          s_my_address = 0;
static bool             s_encrypt_enabled = false;
static uint8_t          s_session_id = 0;
static uint32_t         s_seq_num = 0;          // v2.2: 32-bit sequence number
static uint8_t          s_boot_random[6] = {0};

// Anti-replay protection (v2.2)
typedef struct {
    uint8_t     src_addr;       // Source address (0 = slot empty)
    uint8_t     session_id;     // Session ID (detect reboot)
    uint32_t    last_seq;       // Highest sequence number received
    uint64_t    bitmap;         // Bitmap of last 64 seq numbers (bit 0 = last_seq)
} RfReplayState_t;

static RfReplayState_t s_replay_states[RF_MAX_TRACKED_SOURCES] = {0};

// Hardware references
static IRfTransceiver*  s_pTransceiver = nullptr;
static ICryptoProvider* s_pCrypto = nullptr;

// FreeRTOS synchronization
static SemaphoreHandle_t s_hTxMutex = nullptr;      // Serialize TX+ACK
static SemaphoreHandle_t s_hAckSemaphore = nullptr; // ACK notification
static QueueHandle_t     s_hRxDataQueue = nullptr;  // DATA to app

// Static queue allocation
static StaticQueue_t s_rxDataQueueBuffer;
static uint8_t s_rxDataQueueStorage[RF_RX_QUEUE_SIZE * sizeof(RfRxDataItem_t)];

// Pending ACK tracking
static RfUuid_t         s_pending_uuid = {0};
static uint8_t          s_pending_dst_addr = 0;  // Expected ACK source address
static bool             s_waiting_for_ack = false;

// Initialization flag
static bool             s_initialized = false;

//==============================================================================
// Private Functions - Forward Declarations
//==============================================================================

static void generate_nonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader);
static uint32_t generate_uuid(void);
static bool encrypt_payload(uint8_t* pPayload, uint8_t* pPayloadLen,
                            const RfPacketHeader_t* pHeader);
static bool decrypt_payload(uint8_t* pPayload, uint8_t payloadLen,
                            const RfPacketHeader_t* pHeader);
static bool verify_mac(const uint8_t* pPayload, uint8_t payloadLen,
                       const RfPacketHeader_t* pHeader);
static RfProtoResult_t send_raw_packet(const RfPacket_t* pPacket);
static bool is_replay(uint8_t src_addr, uint8_t session_id, uint32_t seq_num);
static void update_replay_state(uint8_t src_addr, uint8_t session_id, uint32_t seq_num);

//==============================================================================
// API Implementation
//==============================================================================

RfProtoResult_t rf_protocol_init(const RfProtocolConfig_t* pConfig,
                                  IRfTransceiver* pTransceiver,
                                  ICryptoProvider* pCrypto) {
    if (pConfig == nullptr || pTransceiver == nullptr) {
        return RF_PROTO_INVALID_PARAM;
    }

    // Cache configuration
    s_my_address = pConfig->device_address;
    s_encrypt_enabled = pConfig->encryption_enabled;
    s_pTransceiver = pTransceiver;
    s_pCrypto = pCrypto;

    // Initialize crypto if encryption enabled
    if (s_encrypt_enabled) {
        if (pCrypto == nullptr) {
            return RF_PROTO_INVALID_PARAM;
        }
        // PSK can be nullptr for ATECC608 (key stored in secure element slot 10)
        if (!pCrypto->init(pConfig->psk, pConfig->psk ? 16 : 0)) {
            return RF_PROTO_ERROR;
        }

        // Generate boot random for nonce
        pCrypto->randomBytes(s_boot_random, sizeof(s_boot_random));
    }

    // Generate session ID (non-zero random byte)
    if (pCrypto != nullptr) {
        do {
            pCrypto->randomBytes(&s_session_id, 1);
        } while (s_session_id == 0);

        // Random initial sequence number
        pCrypto->randomBytes((uint8_t*)&s_seq_num, sizeof(s_seq_num));
    } else {
        s_session_id = RF_DEFAULT_SESSION_ID;  // Fallback
        s_seq_num = 0;
    }

    // Create FreeRTOS objects
    s_hTxMutex = xSemaphoreCreateMutex();
    if (s_hTxMutex == nullptr) {
        return RF_PROTO_ERROR;
    }

    s_hAckSemaphore = xSemaphoreCreateBinary();
    if (s_hAckSemaphore == nullptr) {
        vSemaphoreDelete(s_hTxMutex);
        return RF_PROTO_ERROR;
    }

    s_hRxDataQueue = xQueueCreateStatic(
        RF_RX_QUEUE_SIZE,
        sizeof(RfRxDataItem_t),
        s_rxDataQueueStorage,
        &s_rxDataQueueBuffer
    );
    if (s_hRxDataQueue == nullptr) {
        vSemaphoreDelete(s_hTxMutex);
        vSemaphoreDelete(s_hAckSemaphore);
        return RF_PROTO_ERROR;
    }

    s_initialized = true;
    return RF_PROTO_OK;
}

RfProtoResult_t rf_send_data_with_ack(uint8_t dst_addr,
                                       const uint8_t* pData, uint8_t dataLen,
                                       bool encrypt) {
    if (!s_initialized) {
        return RF_PROTO_NOT_INIT;
    }

    if (pData == nullptr && dataLen > 0) {
        return RF_PROTO_INVALID_PARAM;
    }

    if (dataLen > RF_MAX_USER_DATA) {
        return RF_PROTO_INVALID_PARAM;
    }

    // Take TX mutex (serialize TX+ACK)
    if (xSemaphoreTake(s_hTxMutex, pdMS_TO_TICKS(RF_TX_MUTEX_TIMEOUT_MS)) != pdTRUE) {
        return RF_PROTO_TX_BUSY;
    }

    // Build packet
    RfPacket_t packet;
    memset(&packet, 0, sizeof(packet));

    packet.header.magic = RF_PROTOCOL_MAGIC;
    packet.header.type = RF_PKT_TYPE_DATA;
    packet.header.flags = (encrypt && s_encrypt_enabled) ? RF_FLAG_ENCRYPTED : RF_FLAG_NONE;
    packet.header.dst_addr = dst_addr;
    packet.header.src_addr = s_my_address;
    packet.header.seq_num = s_seq_num++;
    packet.header.session_id = s_session_id;
    packet.header.reserved = 0;

    // Build payload: [UUID 4B][User Data]
    RfUuid_t uuid;
    uuid.value = generate_uuid();
    memcpy(packet.payload, &uuid.value, RF_PROTOCOL_UUID_SIZE);

    if (dataLen > 0) {
        memcpy(packet.payload + RF_PROTOCOL_UUID_SIZE, pData, dataLen);
    }

    packet.header.payload_len = RF_PROTOCOL_UUID_SIZE + dataLen;

    // Encrypt if requested
    if (encrypt && s_encrypt_enabled) {
        if (!encrypt_payload(packet.payload, &packet.header.payload_len, &packet.header)) {
            xSemaphoreGive(s_hTxMutex);
            return RF_PROTO_ERROR;
        }
    }

    // Retry loop
    bool ack_needed = (dst_addr != RF_ADDR_BROADCAST);
    RfProtoResult_t result = RF_PROTO_TIMEOUT;

    for (uint8_t retry = 0; retry < RF_MAX_RETRIES; retry++) {
        // Send packet
        result = send_raw_packet(&packet);
        if (result != RF_PROTO_OK) {
            continue;
        }

        // No ACK needed for broadcast
        if (!ack_needed) {
            result = RF_PROTO_OK;
            break;
        }

        // Wait for ACK
        s_pending_uuid = uuid;
        s_pending_dst_addr = dst_addr;  // Store expected ACK source
        s_waiting_for_ack = true;

        if (xSemaphoreTake(s_hAckSemaphore, pdMS_TO_TICKS(RF_ACK_TIMEOUT_MS)) == pdTRUE) {
            result = RF_PROTO_OK;
            s_waiting_for_ack = false;
            break;
        }

        s_waiting_for_ack = false;
        // Timeout - retry
    }

    xSemaphoreGive(s_hTxMutex);
    return result;
}

RfProtoResult_t rf_send_ack(uint8_t dst_addr, const RfUuid_t* pUuid) {
    if (!s_initialized || pUuid == nullptr) {
        return RF_PROTO_INVALID_PARAM;
    }

    // Build ACK packet
    RfPacket_t packet;
    memset(&packet, 0, sizeof(packet));

    packet.header.magic = RF_PROTOCOL_MAGIC;
    packet.header.type = RF_PKT_TYPE_ACK;
    packet.header.flags = RF_FLAG_NONE;  // ACK is never encrypted
    packet.header.dst_addr = dst_addr;
    packet.header.src_addr = s_my_address;
    packet.header.seq_num = s_seq_num++;
    packet.header.session_id = s_session_id;
    packet.header.payload_len = RF_PROTOCOL_UUID_SIZE;

    // Payload: just UUID
    memcpy(packet.payload, &pUuid->value, RF_PROTOCOL_UUID_SIZE);

    return send_raw_packet(&packet);
}

void rf_protocol_notify_ack_received(const RfUuid_t* pUuid, uint8_t src_addr) {
    if (!s_initialized || pUuid == nullptr) {
        return;
    }

    // Check if we're waiting for this ACK
    // Validate BOTH UUID and source address to prevent ACK spoofing attacks
    if (s_waiting_for_ack &&
        pUuid->value == s_pending_uuid.value &&
        src_addr == s_pending_dst_addr) {
        xSemaphoreGive(s_hAckSemaphore);
    }
}

bool rf_protocol_parse_packet(const uint8_t* pRawData, uint8_t rawLen,
                               RfPacket_t* pPacket) {
    if (pRawData == nullptr || pPacket == nullptr) {
        return false;
    }

    if (rawLen < RF_PROTOCOL_HEADER_SIZE) {
        return false;
    }

    // Copy header
    memcpy(&pPacket->header, pRawData, RF_PROTOCOL_HEADER_SIZE);

    // Validate magic
    if (pPacket->header.magic != RF_PROTOCOL_MAGIC) {
        return false;
    }

    // Validate payload length
    if (pPacket->header.payload_len > RF_PROTO_MAX_PAYLOAD) {
        return false;
    }

    if (rawLen < RF_PROTOCOL_HEADER_SIZE + pPacket->header.payload_len) {
        return false;
    }

    // Copy payload
    memcpy(pPacket->payload, pRawData + RF_PROTOCOL_HEADER_SIZE,
           pPacket->header.payload_len);

    return true;
}

bool rf_protocol_is_encrypted(const RfPacket_t* pPacket) {
    if (pPacket == nullptr) {
        return false;
    }
    return (pPacket->header.flags & RF_FLAG_ENCRYPTED) != 0;
}

bool rf_protocol_decrypt_packet(RfPacket_t* pPacket) {
    if (!s_initialized || pPacket == nullptr || s_pCrypto == nullptr) {
        return false;
    }

    if (!rf_protocol_is_encrypted(pPacket)) {
        return true;  // Not encrypted, nothing to do
    }

    // v2.2: Check for replay FIRST (does not modify state)
    if (is_replay(pPacket->header.src_addr,
                  pPacket->header.session_id,
                  pPacket->header.seq_num)) {
        DEBUG_PRINTF("[RF] Replay detected from 0x%02X session=%02X seq=%08lX\r\n",
                     pPacket->header.src_addr,
                     pPacket->header.session_id,
                     (unsigned long)pPacket->header.seq_num);
        return false;  // Replay detected
    }

    // Verify MAC and decrypt
    if (!decrypt_payload(pPacket->payload, pPacket->header.payload_len,
                         &pPacket->header)) {
        DEBUG_PRINTF("[RF] Decrypt failed from 0x%02X session=%02X seq=%08lX\r\n",
                     pPacket->header.src_addr,
                     pPacket->header.session_id,
                     (unsigned long)pPacket->header.seq_num);
        return false;  // Don't update state - might be corruption, retry may work
    }

    // v2.2: Update anti-replay state ONLY after successful decrypt
    update_replay_state(pPacket->header.src_addr,
                        pPacket->header.session_id,
                        pPacket->header.seq_num);

    // Remove MAC from payload length
    pPacket->header.payload_len -= RF_PROTOCOL_MAC_SIZE;

    // Clear encrypted flag
    pPacket->header.flags &= ~RF_FLAG_ENCRYPTED;

    return true;
}

bool rf_protocol_extract_uuid(const RfPacket_t* pPacket, RfUuid_t* pUuid) {
    if (pPacket == nullptr || pUuid == nullptr) {
        return false;
    }

    if (pPacket->header.payload_len < RF_PROTOCOL_UUID_SIZE) {
        return false;
    }

    memcpy(&pUuid->value, pPacket->payload, RF_PROTOCOL_UUID_SIZE);
    return true;
}

uint8_t rf_protocol_get_my_address(void) {
    return s_my_address;
}

bool rf_protocol_receive(RfRxDataItem_t* pItem, uint32_t timeout_ms) {
    if (!s_initialized || pItem == nullptr) {
        return false;
    }

    TickType_t ticks = (timeout_ms == 0) ? 0 :
                       (timeout_ms == UINT32_MAX) ? portMAX_DELAY :
                       pdMS_TO_TICKS(timeout_ms);

    return xQueueReceive(s_hRxDataQueue, pItem, ticks) == pdTRUE;
}

RfProtoResult_t rf_protocol_queue_rx_data(const RfPacket_t* pPacket,
                                           int16_t rssi, int8_t snr) {
    if (!s_initialized || pPacket == nullptr) {
        return RF_PROTO_INVALID_PARAM;
    }

    // Build queue item
    RfRxDataItem_t item;
    item.src_addr = pPacket->header.src_addr;
    item.rssi = rssi;
    item.snr = snr;

    // User data starts after UUID
    uint8_t user_data_len = 0;
    if (pPacket->header.payload_len > RF_PROTOCOL_UUID_SIZE) {
        user_data_len = pPacket->header.payload_len - RF_PROTOCOL_UUID_SIZE;
    }

    if (user_data_len > RF_MAX_USER_DATA) {
        user_data_len = RF_MAX_USER_DATA;
    }

    item.data_len = user_data_len;
    if (user_data_len > 0) {
        memcpy(item.data, pPacket->payload + RF_PROTOCOL_UUID_SIZE, user_data_len);
        item.msg_id = item.data[0];  // First byte is message ID
    } else {
        item.msg_id = 0;
    }

    // Queue item (non-blocking, drop if full)
    if (xQueueSend(s_hRxDataQueue, &item, 0) != pdTRUE) {
        return RF_PROTO_QUEUE_FULL;
    }

    return RF_PROTO_OK;
}

//==============================================================================
// Private Functions - Implementation
//==============================================================================

static void generate_nonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader) {
    // Nonce format (v2.2):
    // [session_id 1B][src_addr 1B][zeros 6B][seq_num 4B BE]
    memset(pNonce, 0, RF_PROTOCOL_NONCE_SIZE);

    pNonce[0] = pHeader->session_id;
    pNonce[1] = pHeader->src_addr;
    // pNonce[2..7] = 0 (6 bytes zeros, already set by memset)

    // seq_num 32-bit in header is little-endian, convert to big-endian for nonce
    pNonce[8]  = (pHeader->seq_num >> 24) & 0xFF;  // MSB (byte 3)
    pNonce[9]  = (pHeader->seq_num >> 16) & 0xFF;  // byte 2
    pNonce[10] = (pHeader->seq_num >> 8) & 0xFF;   // byte 1
    pNonce[11] = pHeader->seq_num & 0xFF;          // LSB (byte 0)
}

static uint32_t generate_uuid(void) {
    uint32_t uuid = 0;
    if (s_pCrypto != nullptr) {
        s_pCrypto->randomBytes((uint8_t*)&uuid, sizeof(uuid));
    }
    return uuid;
}

static bool encrypt_payload(uint8_t* pPayload, uint8_t* pPayloadLen,
                            const RfPacketHeader_t* pHeader) {
    if (s_pCrypto == nullptr) {
        return false;
    }

    uint8_t plaintext_len = *pPayloadLen;

    // Generate nonce from header (session_id, src_addr, seq_num)
    uint8_t nonce[RF_PROTOCOL_NONCE_SIZE];
    generate_nonce(nonce, pHeader);

    // Calculate MAC over header + plaintext
    // IMPORTANT: MAC must use payload_len as it appears on wire (plaintext + MAC)
    // This ensures slave can verify MAC with the received header
    uint8_t mac_input[RF_PROTOCOL_HEADER_SIZE + RF_PROTO_MAX_PAYLOAD];
    memcpy(mac_input, pHeader, RF_PROTOCOL_HEADER_SIZE);
    mac_input[9] = plaintext_len + RF_PROTOCOL_MAC_SIZE;  // patch payload_len for MAC
    memcpy(mac_input + RF_PROTOCOL_HEADER_SIZE, pPayload, plaintext_len);

    uint8_t mac[RF_PROTOCOL_MAC_SIZE];
    if (!s_pCrypto->aesCmac(mac_input, RF_PROTOCOL_HEADER_SIZE + plaintext_len,
                            mac, RF_PROTOCOL_MAC_SIZE)) {
        return false;
    }

    // Encrypt payload in place
    if (!s_pCrypto->aesCtr(nonce, pPayload, pPayload, plaintext_len)) {
        return false;
    }

    // Append MAC
    memcpy(pPayload + plaintext_len, mac, RF_PROTOCOL_MAC_SIZE);
    *pPayloadLen = plaintext_len + RF_PROTOCOL_MAC_SIZE;

    return true;
}

static bool decrypt_payload(uint8_t* pPayload, uint8_t payloadLen,
                            const RfPacketHeader_t* pHeader) {
    if (s_pCrypto == nullptr) {
        return false;
    }

    if (payloadLen < RF_PROTOCOL_MAC_SIZE) {
        return false;
    }

    uint8_t ciphertext_len = payloadLen - RF_PROTOCOL_MAC_SIZE;

    // Extract MAC
    uint8_t received_mac[RF_PROTOCOL_MAC_SIZE];
    memcpy(received_mac, pPayload + ciphertext_len, RF_PROTOCOL_MAC_SIZE);

    // Generate nonce from header (session_id, src_addr, seq_num)
    uint8_t nonce[RF_PROTOCOL_NONCE_SIZE];
    generate_nonce(nonce, pHeader);

    // Decrypt payload in place
    if (!s_pCrypto->aesCtr(nonce, pPayload, pPayload, ciphertext_len)) {
        return false;
    }

    // Calculate expected MAC over header + decrypted plaintext
    uint8_t mac_input[RF_PROTOCOL_HEADER_SIZE + RF_PROTO_MAX_PAYLOAD];
    memcpy(mac_input, pHeader, RF_PROTOCOL_HEADER_SIZE);
    memcpy(mac_input + RF_PROTOCOL_HEADER_SIZE, pPayload, ciphertext_len);

    uint8_t expected_mac[RF_PROTOCOL_MAC_SIZE];
    if (!s_pCrypto->aesCmac(mac_input, RF_PROTOCOL_HEADER_SIZE + ciphertext_len,
                            expected_mac, RF_PROTOCOL_MAC_SIZE)) {
        return false;
    }

    // Verify MAC (constant-time comparison)
    uint8_t diff = 0;
    for (uint8_t i = 0; i < RF_PROTOCOL_MAC_SIZE; i++) {
        diff |= received_mac[i] ^ expected_mac[i];
    }

    return (diff == 0);
}

static RfProtoResult_t send_raw_packet(const RfPacket_t* pPacket) {
    if (s_pTransceiver == nullptr) {
        return RF_PROTO_NOT_INIT;
    }

    // Build raw data: [Header][Payload]
    uint8_t raw_data[RF_PROTO_MAX_PACKET];
    uint8_t raw_len = RF_PROTOCOL_HEADER_SIZE + pPacket->header.payload_len;

    memcpy(raw_data, &pPacket->header, RF_PROTOCOL_HEADER_SIZE);
    memcpy(raw_data + RF_PROTOCOL_HEADER_SIZE, pPacket->payload,
           pPacket->header.payload_len);

    // Send via transceiver
    RfResult result = s_pTransceiver->sendPacket(raw_data, raw_len);

    return (result == RF_OK) ? RF_PROTO_OK : RF_PROTO_ERROR;
}

/**
 * @brief Check if packet is a replay (does NOT modify state)
 * @param src_addr Source address
 * @param session_id Session ID from packet
 * @param seq_num Sequence number from packet
 * @return true if packet is a REPLAY (should be rejected), false if valid
 */
static bool is_replay(uint8_t src_addr, uint8_t session_id, uint32_t seq_num) {
    // Find existing state for this source
    RfReplayState_t* pState = nullptr;

    for (int i = 0; i < RF_MAX_TRACKED_SOURCES; i++) {
        if (s_replay_states[i].src_addr == src_addr) {
            pState = &s_replay_states[i];
            break;
        }
    }

    // New source - not a replay
    if (pState == nullptr) {
        return false;
    }

    // Session ID changed = source rebooted - not a replay
    if (pState->session_id != session_id) {
        return false;
    }

    // Calculate difference from last known seq
    int32_t diff = (int32_t)(seq_num - pState->last_seq);

    if (diff > 0) {
        // New packet (ahead of last_seq) - not a replay
        return false;

    } else if (diff == 0) {
        // Exact replay
        return true;

    } else {
        // Old packet (behind last_seq)
        uint32_t age = (uint32_t)(-diff);

        if (age >= RF_REPLAY_WINDOW_SIZE) {
            return true;  // Too old = replay
        }

        uint64_t mask = (uint64_t)1 << age;
        if (pState->bitmap & mask) {
            return true;  // Already received = replay
        }

        // Old but not seen yet - not a replay
        return false;
    }
}

/**
 * @brief Update anti-replay state after successful decrypt (v2.2)
 * @param src_addr Source address
 * @param session_id Session ID from packet
 * @param seq_num Sequence number from packet
 * @note Call this ONLY after decrypt succeeds
 */
static void update_replay_state(uint8_t src_addr, uint8_t session_id, uint32_t seq_num) {
    // Find existing state for this source
    RfReplayState_t* pState = nullptr;
    int emptySlot = -1;

    for (int i = 0; i < RF_MAX_TRACKED_SOURCES; i++) {
        if (s_replay_states[i].src_addr == src_addr) {
            pState = &s_replay_states[i];
            break;
        }
        if (s_replay_states[i].src_addr == 0 && emptySlot < 0) {
            emptySlot = i;
        }
    }

    // New source - create entry
    if (pState == nullptr) {
        if (emptySlot < 0) {
            emptySlot = 0;  // Overwrite first slot if full
        }
        pState = &s_replay_states[emptySlot];
        pState->src_addr = src_addr;
        pState->session_id = session_id;
        pState->last_seq = seq_num;
        pState->bitmap = 1;
        return;
    }

    // Session ID changed = source rebooted, reset state
    if (pState->session_id != session_id) {
        pState->session_id = session_id;
        pState->last_seq = seq_num;
        pState->bitmap = 1;
        return;
    }

    // Calculate difference from last known seq
    int32_t diff = (int32_t)(seq_num - pState->last_seq);

    if (diff > 0) {
        // New packet (ahead of last_seq)
        if (diff > RF_SEQ_MAX_JUMP) {
            // Big jump - reset
            pState->last_seq = seq_num;
            pState->bitmap = 1;
            return;
        }

        if (diff >= 64) {
            pState->bitmap = 1;  // All old entries expire
        } else {
            pState->bitmap <<= diff;
            pState->bitmap |= 1;
        }
        pState->last_seq = seq_num;

    } else if (diff < 0) {
        // Old packet (behind last_seq) - mark in bitmap
        uint32_t age = (uint32_t)(-diff);
        if (age < RF_REPLAY_WINDOW_SIZE) {
            pState->bitmap |= ((uint64_t)1 << age);
        }
    }
    // diff == 0: exact same seq, already marked, nothing to do
}
