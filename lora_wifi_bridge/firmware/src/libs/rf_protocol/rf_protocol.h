/**
 * @file rf_protocol.h
 * @brief RF Protocol v2.2 - Types and API
 *
 * Protocol structure:
 * - Header: 12 bytes (always cleartext)
 * - Payload: [UUID 4B][User Data][MAC 8B] (encrypted if enabled)
 *
 * v2.2 changes from v2.1:
 * - seq_num: uint16_t -> uint32_t (+2 bytes header)
 * - MAC: 4 bytes -> 8 bytes (stronger security)
 * - Anti-replay protection with sliding window
 *
 * @see docs/RF_PROTOCOL.md
 * @see docs/RF_IMPLEMENTATION.md
 */

#ifndef RF_PROTOCOL_H
#define RF_PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

//==============================================================================
// Protocol Constants (v2.2)
//==============================================================================

#define RF_PROTOCOL_VERSION         0x22    // Version 2.2
#define RF_PROTOCOL_MAGIC           0xAA    // Packet magic byte

#define RF_PROTOCOL_HEADER_SIZE     12      // Header size in bytes (v2.2: +2 for 32-bit seq)
#define RF_PROTOCOL_UUID_SIZE       4       // UUID size in bytes
#define RF_PROTOCOL_MAC_SIZE        8       // MAC size in bytes (v2.2: 8 for stronger security)
#define RF_PROTOCOL_NONCE_SIZE      12      // Nonce size for AES-CTR

#define RF_MAX_USER_DATA            200     // Max user data in bytes
#define RF_PROTO_MAX_PAYLOAD        (RF_PROTOCOL_UUID_SIZE + RF_MAX_USER_DATA + RF_PROTOCOL_MAC_SIZE)
#define RF_PROTO_MAX_PACKET         (RF_PROTOCOL_HEADER_SIZE + RF_PROTO_MAX_PAYLOAD)

// Special addresses
#define RF_ADDR_BROADCAST           0x00    // Broadcast address (no ACK)
#define RF_ADDR_RESERVED            0xFF    // Reserved

// Timeouts
#define RF_ACK_TIMEOUT_MS           2000    // ACK wait timeout
#define RF_TX_MUTEX_TIMEOUT_MS      5000    // TX mutex timeout
#define RF_SPI_MUTEX_TIMEOUT_MS     100     // SPI mutex timeout
#define RF_MAX_RETRIES              3       // Max TX retries

// Anti-replay protection (v2.2)
#define RF_REPLAY_WINDOW_SIZE       64      // Track last 64 seq numbers per source
#define RF_MAX_TRACKED_SOURCES      8       // Max sources to track
#define RF_SEQ_MAX_JUMP             1000    // Max acceptable sequence jump forward

//==============================================================================
// Packet Types
//==============================================================================

typedef enum {
    RF_PKT_TYPE_DATA        = 0x01,     // Data packet (requires ACK)
    RF_PKT_TYPE_ACK         = 0x02,     // Acknowledgment
    RF_PKT_TYPE_HEARTBEAT   = 0x03,     // Heartbeat/keepalive
    RF_PKT_TYPE_CMD         = 0x04,     // Command packet
    RF_PKT_TYPE_RESPONSE    = 0x05      // Command response
} RfPacketType_t;

//==============================================================================
// Header Flags
//==============================================================================

typedef enum {
    RF_FLAG_NONE            = 0x00,
    RF_FLAG_ENCRYPTED       = 0x01,     // Payload is encrypted
    RF_FLAG_URGENT          = 0x02,     // High priority
    RF_FLAG_FRAGMENTED      = 0x04,     // Part of fragmented message
    RF_FLAG_LAST_FRAGMENT   = 0x08      // Last fragment
} RfFlags_t;

//==============================================================================
// Result Codes
//==============================================================================

typedef enum {
    RF_PROTO_OK             = 0,        // Success
    RF_PROTO_ERROR          = -1,       // Generic error
    RF_PROTO_TIMEOUT        = -2,       // ACK timeout
    RF_PROTO_INVALID_PARAM  = -3,       // Invalid parameter
    RF_PROTO_NOT_INIT       = -4,       // Not initialized
    RF_PROTO_TX_BUSY        = -5,       // TX in progress
    RF_PROTO_DECRYPT_FAIL   = -6,       // Decryption/MAC failure
    RF_PROTO_QUEUE_FULL     = -7,       // RX queue full
    RF_PROTO_REPLAY         = -8        // Replay attack detected (v2.2)
} RfProtoResult_t;

//==============================================================================
// Packet Header Structure (12 bytes, v2.2)
//==============================================================================

typedef struct __attribute__((packed)) {
    uint8_t     magic;          // 0: Magic byte (0xAA)
    uint8_t     type;           // 1: Packet type (RfPacketType_t)
    uint8_t     flags;          // 2: Flags (RfFlags_t)
    uint8_t     dst_addr;       // 3: Destination address
    uint8_t     src_addr;       // 4: Source address
    uint32_t    seq_num;        // 5-8: Sequence number (32-bit, little-endian)
    uint8_t     payload_len;    // 9: Payload length (UUID + data + MAC)
    uint8_t     session_id;     // 10: Session ID (random at boot)
    uint8_t     reserved;       // 11: Reserved for future use
} RfPacketHeader_t;

//==============================================================================
// UUID Structure (4 bytes)
//==============================================================================

typedef struct __attribute__((packed)) {
    uint32_t    value;          // 32-bit random UUID
} RfUuid_t;

//==============================================================================
// Full Packet Structure
//==============================================================================

typedef struct {
    RfPacketHeader_t    header;
    uint8_t             payload[RF_PROTO_MAX_PAYLOAD];
} RfPacket_t;

//==============================================================================
// RX Queue Item (for s_hRxDataQueue)
//==============================================================================

typedef struct {
    uint8_t     src_addr;       // Source address
    int16_t     rssi;           // RSSI in dBm
    int8_t      snr;            // SNR in dB
    uint8_t     msg_id;         // Message ID (first byte of user data)
    uint8_t     data_len;       // User data length
    uint8_t     data[RF_MAX_USER_DATA];  // User data (cleartext)
} RfRxDataItem_t;

//==============================================================================
// Configuration Structure (passed at init)
//==============================================================================

typedef struct {
    uint8_t         device_address;     // This device's RF address (0x01-0xFE)
    bool            encryption_enabled; // Enable AES-128-CTR encryption
    const uint8_t*  psk;                // 16-byte Pre-Shared Key (can be NULL if !encryption_enabled)
    uint8_t         tx_power_level;     // TX power level (0-4)
} RfProtocolConfig_t;

//==============================================================================
// Forward Declarations
//==============================================================================

struct IRfTransceiver;
class ICryptoProvider;

//==============================================================================
// API Functions
//==============================================================================

/**
 * @brief Initialize RF protocol layer
 * @param pConfig Configuration (device_address, encryption, PSK, etc.)
 * @param pTransceiver RF transceiver instance (CSX1262)
 * @param pCrypto Crypto provider (CCryptoSoftware or CCryptoATECC608)
 * @return RF_PROTO_OK on success
 *
 * Creates FreeRTOS objects: mutexes, semaphore, queue.
 * Caches configuration locally.
 */
RfProtoResult_t rf_protocol_init(const RfProtocolConfig_t* pConfig,
                                  struct IRfTransceiver* pTransceiver,
                                  ICryptoProvider* pCrypto);

/**
 * @brief Send DATA packet with ACK (blocking)
 * @param dst_addr Destination address (0x00 = broadcast, no ACK expected)
 * @param pData User data to send
 * @param dataLen User data length
 * @param encrypt true to encrypt payload
 * @return RF_PROTO_OK on success, RF_PROTO_TIMEOUT if no ACK
 *
 * Handles: UUID generation, encryption, retries, ACK wait.
 */
RfProtoResult_t rf_send_data_with_ack(uint8_t dst_addr,
                                       const uint8_t* pData, uint8_t dataLen,
                                       bool encrypt);

/**
 * @brief Send ACK packet (non-blocking)
 * @param dst_addr Destination address
 * @param pUuid UUID of the packet being acknowledged
 * @return RF_PROTO_OK on success
 */
RfProtoResult_t rf_send_ack(uint8_t dst_addr, const RfUuid_t* pUuid);

/**
 * @brief Notify that an ACK was received (called by RX task)
 * @param pUuid UUID from received ACK
 * @param src_addr Source address of the ACK packet (must match pending dst_addr)
 *
 * Gives semaphore to wake up blocked rf_send_data_with_ack().
 * Validates both UUID and source address to prevent ACK spoofing.
 */
void rf_protocol_notify_ack_received(const RfUuid_t* pUuid, uint8_t src_addr);

/**
 * @brief Parse raw packet into RfPacket_t structure
 * @param pRawData Raw packet data from radio
 * @param rawLen Raw data length
 * @param pPacket Output packet structure
 * @return true if valid protocol packet
 */
bool rf_protocol_parse_packet(const uint8_t* pRawData, uint8_t rawLen,
                               RfPacket_t* pPacket);

/**
 * @brief Check if packet is encrypted
 * @param pPacket Packet to check
 * @return true if RF_FLAG_ENCRYPTED is set
 */
bool rf_protocol_is_encrypted(const RfPacket_t* pPacket);

/**
 * @brief Decrypt packet payload in place
 * @param pPacket Packet to decrypt (modified in place)
 * @return true if decryption and MAC verification succeeded
 */
bool rf_protocol_decrypt_packet(RfPacket_t* pPacket);

/**
 * @brief Extract UUID from packet
 * @param pPacket Packet
 * @param pUuid Output UUID
 * @return true on success
 */
bool rf_protocol_extract_uuid(const RfPacket_t* pPacket, RfUuid_t* pUuid);

/**
 * @brief Get cached device address
 * @return This device's RF address
 */
uint8_t rf_protocol_get_my_address(void);

/**
 * @brief Receive data from RX queue (blocking)
 * @param pItem Output item
 * @param timeout_ms Timeout in milliseconds (0 = no wait, portMAX_DELAY = infinite)
 * @return true if item received
 */
bool rf_protocol_receive(RfRxDataItem_t* pItem, uint32_t timeout_ms);

/**
 * @brief Queue received data for application (called by RX task)
 * @param pPacket Received packet (already decrypted)
 * @param rssi RSSI value
 * @param snr SNR value
 * @return RF_PROTO_OK on success, RF_PROTO_QUEUE_FULL if queue full
 */
RfProtoResult_t rf_protocol_queue_rx_data(const RfPacket_t* pPacket,
                                           int16_t rssi, int8_t snr);

#ifdef __cplusplus
}
#endif

#endif // RF_PROTOCOL_H
