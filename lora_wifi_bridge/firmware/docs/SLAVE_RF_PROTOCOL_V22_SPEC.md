# RF Protocol v2.2 - Slave Implementation Specification

**Date**: 2025-01
**Target**: Slave device (sensor node)
**Purpose**: Align Slave with Master/Gateway protocol v2.2

---

## 1. Context

The Master/Gateway (Bridge) is upgrading from RF Protocol v2.1 to v2.2 to fix critical security vulnerabilities. The Slave MUST implement the same changes to maintain compatibility.

### 1.1 Breaking Changes

| Change | v2.1 | v2.2 |
|--------|------|------|
| Header size | 10 bytes | 12 bytes |
| MAC size | 4 bytes | 8 bytes |
| Sequence number | uint16_t | uint32_t |
| Nonce format | Different | See section 4 |

**v2.2 is NOT backward compatible with v2.1. All devices must be updated together.**

---

## 2. Required Changes Summary

| Priority | File | Change |
|----------|------|--------|
| 1 | rf_protocol.h | Update constants and header struct |
| 2 | rf_protocol.cpp | Update seq_num type and nonce generation |
| 3 | rf_protocol.cpp | Add anti-replay protection (RX side) |

---

## 3. Constants to Modify

### 3.1 Protocol Version

```c
// BEFORE
#define RF_PROTOCOL_VERSION         0x21    // Version 2.1

// AFTER
#define RF_PROTOCOL_VERSION         0x22    // Version 2.2
```

### 3.2 Header Size

```c
// BEFORE
#define RF_PROTOCOL_HEADER_SIZE     10      // Header size in bytes

// AFTER
#define RF_PROTOCOL_HEADER_SIZE     12      // Header size in bytes
```

### 3.3 MAC Size

```c
// BEFORE
#define RF_PROTOCOL_MAC_SIZE        4       // MAC size in bytes (truncated)

// AFTER
#define RF_PROTOCOL_MAC_SIZE        8       // MAC size in bytes (64-bit security)
```

### 3.4 New Anti-Replay Constants

```c
// NEW - Add these constants
#define RF_REPLAY_WINDOW_SIZE       64      // Track last 64 seq numbers per source
#define RF_MAX_TRACKED_SOURCES      8       // Max sources to track (adjust for RAM)
#define RF_SEQ_MAX_JUMP             1000    // Max acceptable sequence jump forward
```

---

## 4. Header Structure

### 4.1 Old Structure (v2.1 - 10 bytes)

```c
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
```

### 4.2 New Structure (v2.2 - 12 bytes)

```c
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

### 4.3 Wire Format Comparison

**v2.1 Header (10 bytes):**
```
Offset: 0  1  2  3  4  5  6  7  8  9
        AA 01 01 02 01 xx xx 0D A3 00
        │  │  │  │  │  └──┘  │  │  └─ reserved
        │  │  │  │  │   │    │  └─ session_id
        │  │  │  │  │   │    └─ payload_len
        │  │  │  │  │   └─ seq_num (16-bit LE)
        │  │  │  │  └─ src_addr
        │  │  │  └─ dst_addr
        │  │  └─ flags
        │  └─ type
        └─ magic
```

**v2.2 Header (12 bytes):**
```
Offset: 0  1  2  3  4  5  6  7  8  9  10 11
        AA 01 01 02 01 xx xx xx xx 0D A3 00
        │  │  │  │  │  └────────┘  │  │  └─ reserved
        │  │  │  │  │      │       │  └─ session_id
        │  │  │  │  │      │       └─ payload_len
        │  │  │  │  │      └─ seq_num (32-bit LE)
        │  │  │  │  └─ src_addr
        │  │  │  └─ dst_addr
        │  │  └─ flags
        │  └─ type
        └─ magic
```

---

## 5. Sequence Number Variable

### 5.1 Static Variable

```c
// BEFORE
static uint16_t s_seq_num = 0;

// AFTER
static uint32_t s_seq_num = 0;
```

### 5.2 Initialization

```c
// If using random init (unchanged, sizeof handles it):
pCrypto->randomBytes((uint8_t*)&s_seq_num, sizeof(s_seq_num));
```

---

## 6. Nonce Generation (CRITICAL)

The nonce format changes because seq_num is now 32 bits.

### 6.1 Old Nonce Format (v2.1)

```
Byte:  0  1  2  3  4  5  6  7  8  9  10 11
       SS SA 00 00 00 00 00 00 00 00 SH SL
       │  │  └────────────────────┘  └──┘
       │  │           │                │
       │  │           │                └─ seq_num (16-bit, BIG-ENDIAN)
       │  │           └─ 8 bytes of zeros
       │  └─ src_addr
       └─ session_id
```

### 6.2 New Nonce Format (v2.2)

```
Byte:  0  1  2  3  4  5  6  7  8  9  10 11
       SS SA 00 00 00 00 00 00 B3 B2 B1 B0
       │  │  └──────────────┘  └────────┘
       │  │         │              │
       │  │         │              └─ seq_num (32-bit, BIG-ENDIAN)
       │  │         └─ 6 bytes of zeros
       │  └─ src_addr
       └─ session_id
```

### 6.3 Code Change

```c
// BEFORE (v2.1)
static void generate_nonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader) {
    memset(pNonce, 0, RF_PROTOCOL_NONCE_SIZE);  // 12 bytes
    pNonce[0] = pHeader->session_id;
    pNonce[1] = pHeader->src_addr;
    // pNonce[2..9] = 0 (8 bytes zeros)
    pNonce[10] = (pHeader->seq_num >> 8) & 0xFF;   // seq MSB
    pNonce[11] = pHeader->seq_num & 0xFF;          // seq LSB
}

// AFTER (v2.2)
static void generate_nonce(uint8_t* pNonce, const RfPacketHeader_t* pHeader) {
    memset(pNonce, 0, RF_PROTOCOL_NONCE_SIZE);  // 12 bytes
    pNonce[0] = pHeader->session_id;
    pNonce[1] = pHeader->src_addr;
    // pNonce[2..7] = 0 (6 bytes zeros)
    // seq_num in BIG-ENDIAN (4 bytes)
    pNonce[8]  = (pHeader->seq_num >> 24) & 0xFF;  // seq byte 3 (MSB)
    pNonce[9]  = (pHeader->seq_num >> 16) & 0xFF;  // seq byte 2
    pNonce[10] = (pHeader->seq_num >> 8) & 0xFF;   // seq byte 1
    pNonce[11] = pHeader->seq_num & 0xFF;          // seq byte 0 (LSB)
}
```

---

## 7. Anti-Replay Protection

The Slave MUST implement anti-replay checking when receiving packets from Master.

### 7.1 Replay State Structure

```c
typedef struct {
    uint8_t     src_addr;       // Source address (0 = slot empty)
    uint8_t     session_id;     // Session ID (detect reboot)
    uint32_t    last_seq;       // Highest sequence number received
    uint64_t    bitmap;         // Bitmap of last 64 seq numbers (bit 0 = last_seq)
} RfReplayState_t;

static RfReplayState_t s_replay_states[RF_MAX_TRACKED_SOURCES] = {0};
```

### 7.2 Check Replay Function

```c
/**
 * @brief Check if packet is a replay attack
 * @param src_addr Source address of packet
 * @param session_id Session ID from packet header
 * @param seq_num Sequence number from packet header
 * @return true = packet is valid (accept), false = replay detected (reject)
 */
static bool check_replay(uint8_t src_addr, uint8_t session_id, uint32_t seq_num) {
    // 1. Find existing state for this source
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

    // 2. New source - create entry and accept
    if (pState == nullptr) {
        if (emptySlot < 0) {
            emptySlot = 0;  // Overwrite first slot if table full
        }
        pState = &s_replay_states[emptySlot];
        pState->src_addr = src_addr;
        pState->session_id = session_id;
        pState->last_seq = seq_num;
        pState->bitmap = 1;  // Mark current seq as received
        return true;
    }

    // 3. Session ID changed = source rebooted, reset state and accept
    if (pState->session_id != session_id) {
        pState->session_id = session_id;
        pState->last_seq = seq_num;
        pState->bitmap = 1;
        return true;
    }

    // 4. Calculate difference from last known sequence
    int32_t diff = (int32_t)(seq_num - pState->last_seq);

    if (diff > 0) {
        // 4a. New packet (ahead of last_seq) - accept
        if (diff > RF_SEQ_MAX_JUMP) {
            // Big jump - suspicious but accept and reset
            pState->last_seq = seq_num;
            pState->bitmap = 1;
            return true;
        }

        // Shift bitmap and mark new seq
        if (diff >= 64) {
            pState->bitmap = 1;  // All old entries expire
        } else {
            pState->bitmap <<= diff;
            pState->bitmap |= 1;
        }
        pState->last_seq = seq_num;
        return true;

    } else if (diff == 0) {
        // 4b. Exact same seq_num - REPLAY, reject
        return false;

    } else {
        // 4c. Old packet (behind last_seq)
        uint32_t age = (uint32_t)(-diff);

        if (age >= RF_REPLAY_WINDOW_SIZE) {
            // Too old - outside window, reject
            return false;
        }

        // Check if already received
        uint64_t mask = (uint64_t)1 << age;
        if (pState->bitmap & mask) {
            // Already received - REPLAY, reject
            return false;
        }

        // Not yet received - accept and mark
        pState->bitmap |= mask;
        return true;
    }
}
```

### 7.3 Integration Point

Call `check_replay()` AFTER successful MAC verification in decrypt function:

```c
bool rf_protocol_decrypt_packet(RfPacket_t* pPacket) {
    // ... existing validation ...

    // Verify MAC and decrypt
    if (!decrypt_payload(...)) {
        return false;  // MAC failed
    }

    // NEW: Anti-replay check (after MAC verification)
    if (!check_replay(pPacket->header.src_addr,
                      pPacket->header.session_id,
                      pPacket->header.seq_num)) {
        return false;  // Replay detected
    }

    // ... rest of function ...
}
```

---

## 8. Crypto Provider (CCryptoSoftware)

### 8.1 aesCmac() - MAC Length

The MAC length parameter is already dynamic (macLen parameter). The code should work unchanged, just pass `RF_PROTOCOL_MAC_SIZE` (now 8 instead of 4).

Verify your code uses the constant:
```c
s_pCrypto->aesCmac(mac_input, input_len, mac, RF_PROTOCOL_MAC_SIZE);
```

### 8.2 No Other Crypto Changes Required

The AES-CTR and AES-CMAC implementations remain the same.

---

## 9. Memory Impact

| Item | Size | Notes |
|------|------|-------|
| `s_seq_num` | +2 bytes | uint16_t → uint32_t |
| `RfPacketHeader_t` | +2 bytes | seq_num field |
| `s_replay_states[]` | +96 bytes | 8 sources x 12 bytes each |
| Total RAM | ~100 bytes | |

Adjust `RF_MAX_TRACKED_SOURCES` if RAM is constrained.

---

## 10. Testing

### 10.1 Basic Communication

1. Update both Master and Slave to v2.2
2. Verify encrypted packets are exchanged successfully
3. Verify ACK packets work correctly

### 10.2 Replay Attack Test

1. Capture a valid encrypted packet (using SDR or packet sniffer)
2. Replay the exact same packet
3. Verify Slave rejects it (check_replay returns false)

### 10.3 Out-of-Order Test

1. Send packets with seq: 100, 102, 101, 103
2. Verify all are accepted (within window)

### 10.4 Session Reset Test

1. Reboot Master (new session_id)
2. Verify Slave accepts packets with new session_id

---

## 11. Complete Example Packet

### 11.1 v2.2 DATA Packet with TEMP_HUM Message

```
Header (12 bytes):
  AA 01 01 02 01 00 00 00 2B 11 A3 00
  │  │  │  │  │  └────────┘  │  │  └─ reserved
  │  │  │  │  │       │      │  └─ session_id = 0xA3
  │  │  │  │  │       │      └─ payload_len = 17 (UUID + msg + MAC)
  │  │  │  │  │       └─ seq_num = 0x0000002B (43 decimal, LE)
  │  │  │  │  └─ src_addr = 0x01
  │  │  │  └─ dst_addr = 0x02
  │  │  └─ flags = 0x01 (encrypted)
  │  └─ type = 0x01 (DATA)
  └─ magic = 0xAA

Payload (17 bytes):
  [UUID 4B][Encrypted: msg_id + temp + hum + timestamp][MAC 8B]

Total: 12 + 17 = 29 bytes
```

---

## 12. Checklist

- [ ] Update `RF_PROTOCOL_VERSION` to 0x22
- [ ] Update `RF_PROTOCOL_HEADER_SIZE` to 12
- [ ] Update `RF_PROTOCOL_MAC_SIZE` to 8
- [ ] Update `RfPacketHeader_t` (seq_num → uint32_t)
- [ ] Update `s_seq_num` variable type
- [ ] Update `generate_nonce()` function
- [ ] Add anti-replay constants
- [ ] Add `RfReplayState_t` structure
- [ ] Add `s_replay_states[]` array
- [ ] Add `check_replay()` function
- [ ] Integrate `check_replay()` in decrypt
- [ ] Test with Master

---

## 13. Questions?

If any part of this specification is unclear, the Slave must match exactly:
- Header byte layout
- Nonce byte layout
- MAC size
- Replay window algorithm

The Master (Bridge) serves as the reference implementation.
