/**
 * @file    rf_packet.h
 * @brief   RF Protocol v2.2 packet structure and helpers
 *
 * Packet Format (12-63 bytes total):
 * ┌─────────────────────────────────────────────────────────┐
 * │ HEADER (12 bytes, always cleartext)                     │
 * │  [MAGIC 1B][TYPE 1B][FLAGS 1B][DST 1B][SRC 1B]          │
 * │  [SEQ_NUM 4B LE][LEN 1B][SESSION_ID 1B][RESERVED 1B]    │
 * ├─────────────────────────────────────────────────────────┤
 * │ PAYLOAD (0-51 bytes, may be encrypted)                  │
 * │  [UUID 4B][USER_DATA 0-47B]                             │
 * └─────────────────────────────────────────────────────────┘
 */

#ifndef RF_PACKET_H
#define RF_PACKET_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "rf_config.h"
#include "rf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*===========================================================================*/
/*                          Packet Header Structure                          */
/*===========================================================================*/

/**
 * @brief Packet header (12 bytes) - v2.2
 * @note  Packed to ensure no padding
 */
typedef struct __attribute__((packed)) {
    uint8_t  magic;         /* 0: Sync byte (0xAA) */
    uint8_t  type;          /* 1: Packet type (RfPacketType_t) */
    uint8_t  flags;         /* 2: Flags (RfPacketFlags_t) */
    uint8_t  dstAddr;       /* 3: Destination address */
    uint8_t  srcAddr;       /* 4: Source address */
    uint32_t seqNum;        /* 5-8: Sequence number (32-bit, Little Endian) */
    uint8_t  payloadLen;    /* 9: Payload length (0-51) */
    uint8_t  sessionId;     /* 10: Session ID (anti-replay) */
    uint8_t  reserved;      /* 11: Reserved (0x00) */
} RfPacketHeader_t;

/*===========================================================================*/
/*                          Full Packet Structure                            */
/*===========================================================================*/

/**
 * @brief Complete packet structure
 */
typedef struct __attribute__((packed)) {
    RfPacketHeader_t header;
    uint8_t payload[RF_PROTO_MAX_PAYLOAD];  /* UUID (4B) + User data (0-47B) */
} RfPacket_t;

/*===========================================================================*/
/*                          Header Field Offsets                             */
/*===========================================================================*/

#define RF_HDR_OFF_MAGIC        0
#define RF_HDR_OFF_TYPE         1
#define RF_HDR_OFF_FLAGS        2
#define RF_HDR_OFF_DST          3
#define RF_HDR_OFF_SRC          4
#define RF_HDR_OFF_SEQ          5   /* 4 bytes (v2.2) */
#define RF_HDR_OFF_LEN          9
#define RF_HDR_OFF_SESSION      10
#define RF_HDR_OFF_RESERVED     11

/*===========================================================================*/
/*                          Inline Helper Functions                          */
/*===========================================================================*/

/**
 * @brief Get sequence number from header (v2.2: 32-bit)
 */
static inline uint32_t rf_packet_get_seq(const RfPacketHeader_t* hdr)
{
    return hdr->seqNum;
}

/**
 * @brief Set sequence number in header (v2.2: 32-bit)
 */
static inline void rf_packet_set_seq(RfPacketHeader_t* hdr, uint32_t seq)
{
    hdr->seqNum = seq;
}

/**
 * @brief Get UUID from payload (Little Endian)
 */
static inline uint32_t rf_packet_get_uuid(const uint8_t* payload)
{
    return (uint32_t)payload[0] |
           ((uint32_t)payload[1] << 8) |
           ((uint32_t)payload[2] << 16) |
           ((uint32_t)payload[3] << 24);
}

/**
 * @brief Set UUID in payload (Little Endian)
 */
static inline void rf_packet_set_uuid(uint8_t* payload, uint32_t uuid)
{
    payload[0] = (uint8_t)(uuid & 0xFF);
    payload[1] = (uint8_t)((uuid >> 8) & 0xFF);
    payload[2] = (uint8_t)((uuid >> 16) & 0xFF);
    payload[3] = (uint8_t)((uuid >> 24) & 0xFF);
}

/**
 * @brief Check if packet header is valid
 */
static inline bool rf_packet_is_valid(const RfPacketHeader_t* hdr)
{
    if (hdr->magic != RF_PACKET_MAGIC) {
        return false;
    }
    if (hdr->payloadLen > RF_PROTO_MAX_PAYLOAD) {
        return false;
    }
    if (hdr->type < RF_PKT_TYPE_DATA || hdr->type > RF_PKT_TYPE_RESPONSE) {
        return false;
    }
    return true;
}

/**
 * @brief Check if packet is for us (or broadcast)
 * @param hdr Packet header
 * @param nodeAddr This node's address (from settings)
 */
static inline bool rf_packet_is_for_me(const RfPacketHeader_t* hdr, uint8_t nodeAddr)
{
    return (hdr->dstAddr == nodeAddr) || (hdr->dstAddr == RF_ADDR_BROADCAST);
}

/**
 * @brief Check if ACK is required (unicast non-ACK packets)
 */
static inline bool rf_packet_needs_ack(const RfPacketHeader_t* hdr)
{
    /* Broadcast packets never need ACK */
    if (hdr->dstAddr == RF_ADDR_BROADCAST) {
        return false;
    }
    /* ACK and HEARTBEAT packets don't need ACK */
    if (hdr->type == RF_PKT_TYPE_ACK || hdr->type == RF_PKT_TYPE_HEARTBEAT) {
        return false;
    }
    return true;
}

/**
 * @brief Initialize packet header with defaults (v2.2)
 */
static inline void rf_packet_init_header(RfPacketHeader_t* hdr,
                                         RfPacketType_t type,
                                         uint8_t srcAddr,
                                         uint8_t dstAddr,
                                         uint8_t payloadLen,
                                         uint8_t sessionId,
                                         uint32_t seqNum)
{
    hdr->magic = RF_PACKET_MAGIC;
    hdr->type = type;
    hdr->flags = RF_FLAG_NONE;
    hdr->dstAddr = dstAddr;
    hdr->srcAddr = srcAddr;
    hdr->seqNum = seqNum;
    hdr->payloadLen = payloadLen;
    hdr->sessionId = sessionId;
    hdr->reserved = 0x00;
}

/**
 * @brief Get total packet size (header + payload)
 */
static inline uint8_t rf_packet_total_size(const RfPacketHeader_t* hdr)
{
    return RF_HEADER_SIZE + hdr->payloadLen;
}

/**
 * @brief Get user data pointer (after UUID in payload)
 */
static inline uint8_t* rf_packet_get_user_data(RfPacket_t* pkt)
{
    return &pkt->payload[RF_UUID_SIZE];
}

/**
 * @brief Get user data length (payload minus UUID)
 */
static inline uint8_t rf_packet_get_user_data_len(const RfPacketHeader_t* hdr)
{
    if (hdr->payloadLen <= RF_UUID_SIZE) {
        return 0;
    }
    return hdr->payloadLen - RF_UUID_SIZE;
}

#ifdef __cplusplus
}
#endif

#endif /* RF_PACKET_H */
