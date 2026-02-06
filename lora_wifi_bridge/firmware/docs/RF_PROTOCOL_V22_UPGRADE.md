# RF Protocol v2.2 Upgrade - Bridge/Gateway Implementation Guide

**Date**: 2025-01
**Status**: PLANNED
**Breaking Change**: YES - Not compatible with v2.1

---

## 1. Overview

This document details the modifications required to upgrade RF Protocol from v2.1 to v2.2 on the Bridge/Gateway (RP2350 + ATECC608).

### 1.1 Security Issues Fixed

| Issue | Severity | Fix |
|-------|----------|-----|
| No replay protection | CRITICAL | Add sequence tracking with bitmap |
| 4-byte MAC too short | HIGH | Extend to 8 bytes |
| 16-bit sequence overflow | HIGH | Extend to 32 bits |
| Hardcoded I2C timeout | LOW | Move to config.h |

### 1.2 Size Changes Summary

| Element | v2.1 | v2.2 | Delta |
|---------|------|------|-------|
| Header size | 10 bytes | 12 bytes | +2 |
| MAC size | 4 bytes | 8 bytes | +4 |
| seq_num | uint16_t | uint32_t | +2 |
| Max packet | 218 bytes | 224 bytes | +6 |
| RAM (replay) | 0 | ~100 bytes | +100 |

---

## 2. File Modifications Checklist

### 2.1 rf_protocol.h

- [ ] `RF_PROTOCOL_VERSION` : 0x21 → 0x22
- [ ] `RF_PROTOCOL_HEADER_SIZE` : 10 → 12
- [ ] `RF_PROTOCOL_MAC_SIZE` : 4 → 8
- [ ] `RfPacketHeader_t.seq_num` : uint16_t → uint32_t
- [ ] Add anti-replay constants
- [ ] Add `RF_PROTO_REPLAY` error code (optional)

### 2.2 rf_protocol.cpp

- [ ] `s_seq_num` : uint16_t → uint32_t
- [ ] `generate_nonce()` : Update for 32-bit seq_num
- [ ] Add `RfReplayState_t` structure
- [ ] Add `s_replay_states[]` array
- [ ] Add `check_replay()` function
- [ ] Integrate `check_replay()` in `rf_protocol_decrypt_packet()`

### 2.3 config.h

- [ ] Add `CRYPTO_I2C_MUTEX_TIMEOUT_MS` (100)

### 2.4 CCryptoAtecc608.cpp

- [ ] Replace hardcoded 100 with `CRYPTO_I2C_MUTEX_TIMEOUT_MS`

### 2.5 Documentation

- [ ] Update RF_PROTOCOL.md
- [ ] Update RF_MESSAGES.md (header size in examples)
- [ ] Update RF_IMPLEMENTATION.md

---

## 3. Detailed Code Changes

### 3.1 rf_protocol.h - Constants

```c
// BEFORE
#define RF_PROTOCOL_VERSION         0x21
#define RF_PROTOCOL_HEADER_SIZE     10
#define RF_PROTOCOL_MAC_SIZE        4

// AFTER
#define RF_PROTOCOL_VERSION         0x22
#define RF_PROTOCOL_HEADER_SIZE     12
#define RF_PROTOCOL_MAC_SIZE        8

// NEW - Anti-replay configuration
#define RF_REPLAY_WINDOW_SIZE       64      // Track last 64 seq numbers per source
#define RF_MAX_TRACKED_SOURCES      8       // Max sources to track
#define RF_SEQ_MAX_JUMP             1000    // Max acceptable sequence jump forward
```

### 3.2 rf_protocol.h - Header Structure

```c
// BEFORE (10 bytes)
typedef struct __attribute__((packed)) {
    uint8_t     magic;          // 0: Magic byte (0xAA)
    uint8_t     type;           // 1: Packet type
    uint8_t     flags;          // 2: Flags
    uint8_t     dst_addr;       // 3: Destination address
    uint8_t     src_addr;       // 4: Source address
    uint16_t    seq_num;        // 5-6: Sequence number (16-bit, LE)
    uint8_t     payload_len;    // 7: Payload length
    uint8_t     session_id;     // 8: Session ID
    uint8_t     reserved;       // 9: Reserved
} RfPacketHeader_t;

// AFTER (12 bytes)
typedef struct __attribute__((packed)) {
    uint8_t     magic;          // 0: Magic byte (0xAA)
    uint8_t     type;           // 1: Packet type
    uint8_t     flags;          // 2: Flags
    uint8_t     dst_addr;       // 3: Destination address
    uint8_t     src_addr;       // 4: Source address
    uint32_t    seq_num;        // 5-8: Sequence number (32-bit, LE)
    uint8_t     payload_len;    // 9: Payload length
    uint8_t     session_id;     // 10: Session ID
    uint8_t     reserved;       // 11: Reserved
} RfPacketHeader_t;
```

### 3.3 rf_protocol.h - New Error Code (Optional)

```c
typedef enum {
    RF_PROTO_OK             = 0,
    RF_PROTO_ERROR          = -1,
    RF_PROTO_TIMEOUT        = -2,
    RF_PROTO_INVALID_PARAM  = -3,
    RF_PROTO_NOT_INIT       = -4,
    RF_PROTO_TX_BUSY        = -5,
    RF_PROTO_DECRYPT_FAIL   = -6,
    RF_PROTO_QUEUE_FULL     = -7,
    RF_PROTO_REPLAY         = -8        // NEW: Replay attack detected
} RfProtoResult_t;
```

### 3.4 rf_protocol.cpp - Static Variables

```c
// BEFORE
static uint16_t         s_seq_num = 0;

// AFTER
static uint32_t         s_seq_num = 0;

// NEW - Anti-replay tracking
typedef struct {
    uint8_t     src_addr;           // Source address (0 = slot empty)
    uint8_t     session_id;         // Session ID (detect reboot)
    uint32_t    last_seq;           // Highest sequence number received
    uint64_t    bitmap;             // Bitmap of last 64 seq numbers
} RfReplayState_t;

static RfReplayState_t s_replay_states[RF_MAX_TRACKED_SOURCES] = {0};
```

### 3.5 rf_protocol.cpp - generate_nonce()

```c
// BEFORE - Nonce: [session_id 1B][src_addr 1B][zeros 8B][seq_num 2B BE]
static void generate_nonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader) {
    memset(pNonce, 0, RF_PROTOCOL_NONCE_SIZE);
    pNonce[0] = pHeader->session_id;
    pNonce[1] = pHeader->src_addr;
    pNonce[10] = (pHeader->seq_num >> 8) & 0xFF;
    pNonce[11] = pHeader->seq_num & 0xFF;
}

// AFTER - Nonce: [session_id 1B][src_addr 1B][zeros 6B][seq_num 4B BE]
static void generate_nonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader) {
    memset(pNonce, 0, RF_PROTOCOL_NONCE_SIZE);
    pNonce[0] = pHeader->session_id;
    pNonce[1] = pHeader->src_addr;
    // pNonce[2..7] = 0 (6 bytes zeros)
    pNonce[8]  = (pHeader->seq_num >> 24) & 0xFF;
    pNonce[9]  = (pHeader->seq_num >> 16) & 0xFF;
    pNonce[10] = (pHeader->seq_num >> 8) & 0xFF;
    pNonce[11] = pHeader->seq_num & 0xFF;
}
```

### 3.6 rf_protocol.cpp - check_replay() Function (NEW)

```c
/**
 * @brief Check and update anti-replay state
 * @param src_addr Source address
 * @param session_id Session ID from packet
 * @param seq_num Sequence number from packet
 * @return true if packet is valid (not replay), false if replay detected
 */
static bool check_replay(uint8_t src_addr, uint8_t session_id, uint32_t seq_num) {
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
        return true;
    }

    // Session ID changed = source rebooted, reset state
    if (pState->session_id != session_id) {
        pState->session_id = session_id;
        pState->last_seq = seq_num;
        pState->bitmap = 1;
        return true;
    }

    // Calculate difference from last known seq
    int32_t diff = (int32_t)(seq_num - pState->last_seq);

    if (diff > 0) {
        // New packet (ahead of last_seq)
        if (diff > RF_SEQ_MAX_JUMP) {
            pState->last_seq = seq_num;
            pState->bitmap = 1;
            return true;
        }

        if (diff >= 64) {
            pState->bitmap = 1;
        } else {
            pState->bitmap <<= diff;
            pState->bitmap |= 1;
        }
        pState->last_seq = seq_num;
        return true;

    } else if (diff == 0) {
        return false;  // Exact replay

    } else {
        uint32_t age = (uint32_t)(-diff);

        if (age >= RF_REPLAY_WINDOW_SIZE) {
            return false;  // Too old
        }

        uint64_t mask = (uint64_t)1 << age;
        if (pState->bitmap & mask) {
            return false;  // Already received
        }

        pState->bitmap |= mask;
        return true;
    }
}
```

### 3.7 rf_protocol.cpp - Integration in rf_protocol_decrypt_packet()

```c
bool rf_protocol_decrypt_packet(RfPacket_t* pPacket) {
    if (!s_initialized || pPacket == nullptr || s_pCrypto == nullptr) {
        return false;
    }

    if (!rf_protocol_is_encrypted(pPacket)) {
        return true;
    }

    // Verify MAC and decrypt
    if (!decrypt_payload(pPacket->payload, pPacket->header.payload_len,
                         &pPacket->header)) {
        return false;
    }

    // NEW: Anti-replay check (AFTER successful MAC verification)
    if (!check_replay(pPacket->header.src_addr,
                      pPacket->header.session_id,
                      pPacket->header.seq_num)) {
        return false;  // Replay detected
    }

    // Remove MAC from payload length
    pPacket->header.payload_len -= RF_PROTOCOL_MAC_SIZE;

    // Clear encrypted flag
    pPacket->header.flags &= ~RF_FLAG_ENCRYPTED;

    return true;
}
```

### 3.8 config.h - New Constant

```c
// =============================================================================
// Crypto Provider
// =============================================================================
#define CRYPTO_I2C_MUTEX_TIMEOUT_MS     100     // I2C mutex timeout for ATECC608
```

### 3.9 CCryptoAtecc608.cpp - Use Config Define

```c
#include "config.h"

// Replace all occurrences of:
//   pdMS_TO_TICKS(100)
// With:
//   pdMS_TO_TICKS(CRYPTO_I2C_MUTEX_TIMEOUT_MS)
```

---

## 4. Testing Checklist

- [ ] Build succeeds with no warnings
- [ ] Encryption/decryption works between two v2.2 devices
- [ ] Replay attack is detected and rejected
- [ ] Out-of-order packets within window are accepted
- [ ] Session ID change (reboot) resets replay state
- [ ] Old v2.1 packets are rejected (header size mismatch)

---

## 5. Rollback Plan

If issues occur, revert to v2.1 by:
1. `git checkout HEAD~1 -- src/libs/rf_protocol/`
2. Rebuild and flash all devices

---

## 6. References

- [RF_PROTOCOL.md](RF_PROTOCOL.md) - Current protocol spec
- [RF_SECURITY.md](RF_SECURITY.md) - Security details
- [SLAVE_RF_PROTOCOL_V22_SPEC.md](SLAVE_RF_PROTOCOL_V22_SPEC.md) - Slave implementation spec
