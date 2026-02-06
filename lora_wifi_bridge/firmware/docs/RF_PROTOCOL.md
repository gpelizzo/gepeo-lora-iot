# RF Protocol Specification v2.1 (Optimized)

## Table of Contents

1. [Overview](#overview)
2. [Packet Structure](#packet-structure)
3. [Header Fields](#header-fields)
4. [Payload Structure](#payload-structure)
5. [Packet Types](#packet-types)
6. [Addressing](#addressing)
7. [Protocol Flow](#protocol-flow)
8. [ACK/Retry Mechanism](#ackretry-mechanism)
9. [Anti-Replay Protection](#anti-replay-protection)
10. [Configuration](#configuration)
11. [Best Practices](#best-practices)

---

## Overview

This document specifies the RF communication protocol for the LoRa WiFi Bridge project. The protocol enables reliable, secure communication between devices using SX1262 LoRa transceivers.

### Design Principles

- **Efficiency**: Minimal overhead (14 bytes) for small payloads
- **Simplicity**: Compact header, easy to parse
- **Reliability**: ACK/Retry mechanism for critical messages
- **Security**: Optional AES-128-CTR encryption with MAC
- **Interoperability**: Fixed packet format, little-endian byte order

### Overhead Summary

| Mode | Header | UUID | MAC | Total Overhead | Max User Data | Efficiency |
|------|--------|------|-----|----------------|---------------|------------|
| **Clear** | 10B | 4B | - | **14B** | 47B | 77% |
| **Encrypted** | 10B | 4B | 4B | **18B** | 43B | 70% |

### Key Features

| Feature | Status | Description |
|---------|--------|-------------|
| Bidirectional communication | Required | Master ↔ Remote nodes |
| Device addressing | Required | Unicast + Broadcast |
| ACK/Retry | Required | Reliable delivery for DATA packets |
| Encryption | Optional | AES-128-CTR with PSK |
| Anti-replay | Required | Session ID + Sequence number |

### Hardware Configuration

| Parameter | Value | Notes |
|-----------|-------|-------|
| Frequency | 868 MHz | EU ISM band |
| Modulation | LoRa | SF7-SF12 configurable |
| Bandwidth | 125 kHz | Default |
| TX Power | +10 to +22 dBm | Configurable |
| Max Packet | 255 bytes | SX1262 buffer limit |

---

## Packet Structure

### Complete Packet Layout

```
┌─────────────────────────────────────────────────────────────────────────┐
│                        RF PACKET (max 61 bytes)                         │
├─────────────────────────────────────────────────────────────────────────┤
│  HEADER (10 bytes, always cleartext)                                    │
│  ┌───────┬──────┬───────┬──────┬──────┬─────────┬─────┬────────┬──────┐ │
│  │ MAGIC │ TYPE │ FLAGS │ DST  │ SRC  │ SEQ_NUM │ LEN │ SESSID │ RSVD │ │
│  │  1B   │  1B  │  1B   │  1B  │  1B  │   2B    │ 1B  │   1B   │  1B  │ │
│  └───────┴──────┴───────┴──────┴──────┴─────────┴─────┴────────┴──────┘ │
├─────────────────────────────────────────────────────────────────────────┤
│  PAYLOAD (0-51 bytes)                                                   │
│  ┌────────────────────────────────────────────────────────────────────┐ │
│  │  Mode clair:   [UUID 4B] [USER_DATA 0-47B]                         │ │
│  │  Mode chiffré: [ENCRYPTED(UUID+DATA)] [MAC 4B]                     │ │
│  └────────────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────┘

Total: 10 (header) + 0-51 (payload) = 10-61 bytes
```

### Byte Order

**IMPORTANT**: All multi-byte fields use **Little-Endian** (native ARM byte order).

```c
// Example: seq_num = 0x1234
// Wire format: [0x34] [0x12]
//              LSB    MSB
```

---

## Header Fields

### Header Structure (10 bytes)

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | magic | Sync byte: 0xAA |
| 1 | 1 | type | Packet type |
| 2 | 1 | flags | Protocol flags |
| 3 | 1 | dst_addr | Destination address |
| 4 | 1 | src_addr | Source address |
| 5 | 2 | seq_num | Sequence number (BE) |
| 7 | 1 | payload_len | Payload length (0-51) |
| 8 | 1 | session_id | Session ID (anti-replay) |
| 9 | 1 | reserved | Reserved (0x00) |

### C Structure Definition

```c
#define RF_HEADER_SIZE      10
#define RF_PROTOCOL_MAGIC   0xAA

typedef struct __attribute__((packed)) {
    uint8_t     magic;          // 0xAA
    uint8_t     type;           // RfPacketType_t
    uint8_t     flags;          // RF_FLAG_*
    uint8_t     dst_addr;       // Destination (0x00=broadcast)
    uint8_t     src_addr;       // Source (0x01-0xFE)
    uint16_t    seq_num;        // Big-endian sequence number
    uint8_t     payload_len;    // 0-51
    uint8_t     session_id;     // Random per boot (0x01-0xFF)
    uint8_t     reserved;       // Reserved (0x00)
} RfPacketHeader_t;

_Static_assert(sizeof(RfPacketHeader_t) == 10, "Header must be 10 bytes");
```

### Field Details

#### Magic (1 byte)
- Fixed value: `0xAA`
- Used for packet synchronization
- Receiver discards packets with invalid magic

#### Type (1 byte)

| Value | Name | Description |
|-------|------|-------------|
| 0x01 | DATA | Application data (requires ACK) |
| 0x02 | ACK | Acknowledgment |
| 0x03 | HEARTBEAT | Keepalive (no ACK required) |
| 0x04 | COMMAND | Control command |
| 0x05 | NACK | Negative acknowledgment |
| 0xFF | RESERVED | Reserved for future use |

```c
typedef enum {
    RF_PKT_TYPE_DATA        = 0x01,
    RF_PKT_TYPE_ACK         = 0x02,
    RF_PKT_TYPE_HEARTBEAT   = 0x03,
    RF_PKT_TYPE_COMMAND     = 0x04,
    RF_PKT_TYPE_NACK        = 0x05,
    RF_PKT_TYPE_RESERVED    = 0xFF
} RfPacketType_t;
```

#### Flags (1 byte)

| Bit | Name | Description |
|-----|------|-------------|
| 0 | ENCRYPTED | Payload is encrypted |
| 1 | ACK_REQ | ACK requested (implicit for DATA) |
| 2 | PRIORITY | High priority message |
| 3-7 | RESERVED | Reserved for future use |

```c
#define RF_FLAG_NONE        0x00
#define RF_FLAG_ENCRYPTED   0x01
#define RF_FLAG_ACK_REQ     0x02
#define RF_FLAG_PRIORITY    0x04
```

#### Sequence Number (2 bytes, Big-Endian)
- Monotonically increasing counter (0-65535)
- Initialized to random value at boot
- Used for anti-replay protection
- Wraps around at 0xFFFF

#### Session ID (1 byte)
- Random value generated at device boot
- Range: 0x01-0xFF (0x00 reserved)
- Changes on every reboot/reset
- Allows counter reset detection

#### Reserved (1 byte)
- Always 0x00
- For future protocol extensions

---

## Payload Structure

### Plaintext Payload (flags.ENCRYPTED = 0)

```
┌──────────────────────────────────────────────────────────┐
│  UUID (4 bytes)  │  User Data (0-47 bytes)               │
└──────────────────────────────────────────────────────────┘

Max payload: 51 bytes
Max user data: 47 bytes
```

### Encrypted Payload (flags.ENCRYPTED = 1)

```
┌──────────────────────────────────────────────────────────────────┐
│  Encrypted[UUID + User Data] (4-47 bytes)  │  MAC (4 bytes)      │
└──────────────────────────────────────────────────────────────────┘

Max payload: 51 bytes
Max encrypted part: 47 bytes
Max user data: 43 bytes (47 - 4 UUID)
```

### UUID Structure (4 bytes)

The UUID uniquely identifies each message for:
- ACK correlation
- Duplicate detection
- Message tracking

```c
#define RF_UUID_SIZE    4

typedef struct {
    uint8_t bytes[RF_UUID_SIZE];    // 32-bit random UUID
} RfUuid_t;
```

**Generation**:
- Use hardware RNG (RP2350 ROSC)
- 4 bytes = 2^32 = ~4 billion unique values
- At 1 msg/sec: ~136 years before collision risk
- Sufficient for IoT applications

---

## Packet Types

### DATA Packet (0x01)

**Purpose**: Send application data with reliable delivery.

**Payload**: `[UUID 4B][Message Data NB]`

**Behavior**:
- Sender waits for ACK (unicast only)
- Receiver sends ACK upon reception
- Retry on timeout

**Example** (Temperature message):
```
Header (10 bytes):
  AA 01 00 02 01 00 2A 07 A3 00
  │  │  │  │  │  └seq─┘ │  │  └─reserved
  │  │  │  │  │         │  └─session=0xA3
  │  │  │  │  │         └─len=7
  │  │  │  │  └─src=0x01
  │  │  │  └─dst=0x02
  │  │  └─flags=0x00 (clear)
  │  └─type=DATA
  └─magic

Payload (7 bytes):
  UUID: 12 34 56 78
  Data: 01 2E 09        (Temperature: msg_id=0x01, temp=23.50C)

Total: 17 bytes
```

### ACK Packet (0x02)

**Purpose**: Acknowledge received DATA packet.

**Payload**: `[UUID 4B]` (UUID being acknowledged)

**Behavior**:
- Sent immediately after DATA reception
- No retry (fire-and-forget)
- Contains original message UUID

**Example**:
```
Header (10 bytes):
  AA 02 00 01 02 00 15 04 B7 00
  │  │     │  │  └seq─┘ │
  │  │     │  └─src=0x02 (ACK sender)
  │  │     └─dst=0x01 (original sender)
  │  └─type=ACK
  └─magic

Payload (4 bytes):
  UUID: 12 34 56 78 (same as DATA)

Total: 14 bytes
```

### HEARTBEAT Packet (0x03)

**Purpose**: Keepalive and link quality monitoring.

**Payload**: `[UUID 4B][Heartbeat Data]` (see RF_MESSAGES.md)

**Behavior**:
- Sent periodically (configurable interval)
- No ACK required
- Can be broadcast (dst=0x00)

### COMMAND Packet (0x04)

**Purpose**: Remote control commands.

**Payload**: `[UUID 4B][Command Data]`

**Behavior**:
- Requires ACK (same as DATA)
- Higher priority than DATA

### NACK Packet (0x05)

**Purpose**: Report reception errors.

**Payload**: `[UUID 4B][Error Code 1B]`

**Error Codes**:
| Code | Name | Description |
|------|------|-------------|
| 0x01 | DECRYPT_FAIL | Decryption/MAC failed |
| 0x02 | INVALID_FORMAT | Malformed packet |
| 0x03 | BUSY | Receiver busy |
| 0x04 | DUPLICATE | Already processed |

---

## Addressing

### Address Space

| Address | Type | Description |
|---------|------|-------------|
| 0x00 | Broadcast | All devices receive |
| 0x01-0xFE | Unicast | Specific device |
| 0xFF | Reserved | Do not use |

### Address Assignment

**Master/Gateway (HARDWARE_TYPE=2)**:
- Typically address 0x01
- Receives from all remotes
- Sends to specific remotes or broadcast

**Remote/Sensor (HARDWARE_TYPE=1)**:
- Address 0x02-0xFE
- Sends to master address
- Receives from master or broadcast

### Example Network

```
                    ┌─────────────┐
                    │   MASTER    │
                    │  Addr: 0x01 │
                    └──────┬──────┘
                           │
        ┌──────────────────┼──────────────────┐
        │                  │                  │
┌───────▼───────┐  ┌───────▼───────┐  ┌───────▼───────┐
│   REMOTE #1   │  │   REMOTE #2   │  │   REMOTE #3   │
│  Addr: 0x02   │  │  Addr: 0x03   │  │  Addr: 0x04   │
└───────────────┘  └───────────────┘  └───────────────┘
```

### Address Filtering

Receiver accepts packet if:
```c
bool accept = (dst_addr == my_address) ||    // Unicast to me
              (dst_addr == RF_ADDR_BROADCAST); // Broadcast
```

---

## Protocol Flow

### Successful DATA Transmission

```
Sender (0x01)                              Receiver (0x02)
    │                                            │
    │  1. Build DATA packet                      │
    │     - Generate UUID (4B)                   │
    │     - Set dst=0x02, src=0x01              │
    │     - Encrypt if needed                    │
    │                                            │
    ├───────────── DATA (17B) ─────────────────►│
    │                                            │
    │                              2. Validate   │
    │                                 - Magic    │
    │                                 - Address  │
    │                                 - Decrypt  │
    │                                            │
    │                              3. Process    │
    │                                 - Extract UUID
    │                                 - Handle data
    │                                            │
    │◄──────────── ACK (14B) ──────────────────┤
    │              (contains UUID)               │
    │                                            │
    │  4. Match UUID                             │
    │     - Remove from pending                  │
    │     - SUCCESS                              │
    │                                            │
```

### Retry After Timeout

```
Sender (0x01)                              Receiver (0x02)
    │                                            │
    ├───────────── DATA ─────────────────────X   │ (lost)
    │                                            │
    │  Wait ACK_TIMEOUT (2000ms)                 │
    │  ...                                       │
    │  Timeout!                                  │
    │                                            │
    │  Retry #1 (same UUID)                      │
    ├───────────── DATA ────────────────────────►│
    │                                            │
    │◄──────────── ACK ─────────────────────────┤
    │                                            │
    │  SUCCESS                                   │
```

### Broadcast (No ACK)

```
Master (0x01)                              All Remotes
    │                                            │
    │  HEARTBEAT (dst=0x00)                     │
    ├───────────────────────────────────────────►│ 0x02 receives
    │                                           ►│ 0x03 receives
    │                                           ►│ 0x04 receives
    │                                            │
    │  (No ACK expected for broadcast)          │
```

---

## ACK/Retry Mechanism

### Configuration Parameters

| Parameter | Default | Range | Description |
|-----------|---------|-------|-------------|
| RF_ACK_TIMEOUT_MS | 2000 | 500-5000 | ACK wait timeout |
| RF_TX_RETRY_COUNT | 3 | 1-10 | Max retry attempts |
| RF_TX_RETRY_DELAY_MS | 500 | 100-2000 | Delay between retries |

### Retry Algorithm

```c
bool rf_send_with_ack(uint8_t dst, const uint8_t* data, uint8_t len) {
    RfUuid_t uuid;
    rf_generate_uuid(&uuid);

    for (uint8_t retry = 0; retry < RF_TX_RETRY_COUNT; retry++) {
        // Send packet
        rf_transmit(dst, &uuid, data, len);

        // Wait for ACK
        if (wait_for_ack(&uuid, RF_ACK_TIMEOUT_MS)) {
            return true;  // SUCCESS
        }

        // Backoff before retry
        if (retry < RF_TX_RETRY_COUNT - 1) {
            vTaskDelay(pdMS_TO_TICKS(RF_TX_RETRY_DELAY_MS));
        }
    }

    return false;  // FAILED after max retries
}
```

### Pending Message Tracking

```c
#define RF_MAX_PENDING  4

typedef struct {
    RfUuid_t    uuid;
    uint32_t    timestamp;
    uint8_t     retry_count;
    bool        active;
} PendingMessage_t;

static PendingMessage_t s_pending[RF_MAX_PENDING];
```

### Duplicate Detection

Receiver maintains UUID cache:
```c
#define RF_UUID_CACHE_SIZE  16

static RfUuid_t s_uuid_cache[RF_UUID_CACHE_SIZE];
static uint8_t  s_uuid_cache_idx = 0;

bool is_duplicate(const RfUuid_t* uuid) {
    for (uint8_t i = 0; i < RF_UUID_CACHE_SIZE; i++) {
        if (memcmp(&s_uuid_cache[i], uuid, RF_UUID_SIZE) == 0) {
            return true;  // Duplicate
        }
    }
    // Add to cache (circular)
    memcpy(&s_uuid_cache[s_uuid_cache_idx], uuid, RF_UUID_SIZE);
    s_uuid_cache_idx = (s_uuid_cache_idx + 1) % RF_UUID_CACHE_SIZE;
    return false;
}
```

---

## Anti-Replay Protection

### Session-Based Detection

Each device generates a random session_id at boot:
```c
void rf_protocol_init(void) {
    // Generate random session ID (1-255)
    do {
        s_session_id = trng_get_random_byte();
    } while (s_session_id == 0);

    // Initialize sequence number randomly
    s_seq_num = trng_get_random_u16();
}
```

### Anti-Replay Logic

```c
typedef struct {
    uint8_t     session_id;
    uint16_t    last_seq_num;
} PeerState_t;

static PeerState_t s_peers[RF_MAX_PEERS];

bool check_replay(uint8_t src_addr, uint8_t session_id, uint16_t seq_num) {
    PeerState_t* peer = find_or_create_peer(src_addr);

    if (session_id != peer->session_id) {
        // New session (device rebooted)
        peer->session_id = session_id;
        peer->last_seq_num = seq_num;
        return true;  // Accept
    }

    if (seq_num <= peer->last_seq_num) {
        return false;  // REPLAY DETECTED
    }

    peer->last_seq_num = seq_num;
    return true;  // Accept
}
```

### Limitations

- No sliding window (out-of-order packets rejected)
- Counter rollover: reset session on 0xFFFF (~18h at 1 msg/sec)

---

## Configuration

### Compile-Time Constants

```c
// rf_protocol_config.h

// Protocol
#define RF_PROTOCOL_MAGIC       0xAA

// Sizes
#define RF_HEADER_SIZE          10
#define RF_UUID_SIZE            4
#define RF_MAC_SIZE             4
#define RF_MAX_PAYLOAD          51
#define RF_MAX_USER_DATA        47      // Clear: 51 - 4 (UUID)
#define RF_MAX_USER_DATA_ENC    43      // Encrypted: 51 - 4 (UUID) - 4 (MAC)
#define RF_MAX_PACKET           61      // 10 + 51

// Timing
#define RF_ACK_TIMEOUT_MS       2000
#define RF_TX_RETRY_COUNT       3
#define RF_TX_RETRY_DELAY_MS    500

// Addresses
#define RF_ADDR_BROADCAST       0x00
#define RF_ADDR_RESERVED        0xFF
```

### Runtime Settings (EEPROM)

| Setting | Type | Default | Description |
|---------|------|---------|-------------|
| rf_device_address | uint8 | 0x01 | This device's address |
| rf_master_address | uint8 | 0x01 | Master address (for remotes) |
| rf_tx_power_dbm | int8 | 14 | TX power in dBm |
| rf_encryption_enabled | bool | false | Enable AES encryption |

---

## Efficiency Comparison

### By Message Type

| Message | Data Size | Clear Total | Encrypted Total | Clear Eff. |
|---------|-----------|-------------|-----------------|------------|
| Temperature (3B) | 3 bytes | **17 bytes** | 21 bytes | 17.6% |
| Battery (4B) | 4 bytes | **18 bytes** | 22 bytes | 22.2% |
| Heartbeat (9B) | 9 bytes | **23 bytes** | 27 bytes | 39.1% |
| BME280 (13B) | 13 bytes | **27 bytes** | 31 bytes | 48.1% |
| Max payload | 47 bytes | **61 bytes** | 61 bytes | 77.0% |

### vs Previous Version

| Metric | v2.0 | v2.1 | Improvement |
|--------|------|------|-------------|
| Header size | 13B | **10B** | -23% |
| UUID size | 8B | **4B** | -50% |
| MAC size | 8B | **4B** | -50% |
| Min overhead | 21B | **14B** | -33% |
| Max user data (clear) | 40B | **47B** | +17.5% |

---

## Best Practices

### DO

- Always validate magic byte before processing
- Use hardware RNG for UUID and session_id
- Clear pending messages on timeout
- Log protocol statistics for debugging
- Use mutex for SX1262 access (shared SPI)
- Re-enter RX mode after TX/processing

### DON'T

- Send sensitive data unencrypted
- Retry forever (max 3-5 attempts)
- Process packets for other addresses
- Block task waiting for ACK (use semaphore with timeout)
- Trust received data without validation

### Error Handling

```c
// Always check return values
if (!rf_protocol_parse(raw, len, &packet)) {
    stats.rx_error_parse++;
    return;
}

// Validate magic
if (packet.header.magic != RF_PROTOCOL_MAGIC) {
    stats.rx_error_magic++;
    return;
}

// Validate addresses
if (packet.header.src_addr == RF_ADDR_BROADCAST ||
    packet.header.src_addr == RF_ADDR_RESERVED) {
    stats.rx_error_addr++;
    return;
}
```

---

## Version History

| Version | Date | Changes |
|---------|------|---------|
| 2.1 | 2024-12 | **Optimized**: Header 10B, UUID 4B, MAC 4B (-33% overhead) |
| 2.0 | 2024-12 | Added session_id, fixed byte order |
| 1.0 | 2024-11 | Initial version (SAMD51 project) |

---

## References

- [RF_MESSAGES.md](RF_MESSAGES.md) - Message type definitions
- [RF_SECURITY.md](RF_SECURITY.md) - Encryption and authentication
- [RF_IMPLEMENTATION.md](RF_IMPLEMENTATION.md) - Implementation guide
- SX1262 Datasheet - Semtech
