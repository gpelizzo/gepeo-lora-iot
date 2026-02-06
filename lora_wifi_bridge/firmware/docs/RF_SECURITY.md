# RF Security Architecture

## Overview

This document describes the security architecture for encrypted RF communication in the LoRa WiFi Bridge project.

### Security Goals

| Goal | Mechanism | Status |
|------|-----------|--------|
| Confidentiality | AES-128-CTR encryption | Required |
| Integrity | MAC authentication | Required |
| Replay Protection | Session ID + Sequence | Required |
| Authentication | Pre-Shared Key (PSK) | Required |

### Threat Model

| Threat | Mitigation |
|--------|-----------|
| Eavesdropping | AES-128-CTR encryption |
| Message modification | MAC verification |
| Replay attacks | Session ID + monotonic counter |
| Device impersonation | PSK authentication |
| Nonce reuse | Device-unique nonce prefix |

---

## Encryption Architecture

### Algorithm Selection

**AES-128-CTR** (Counter Mode) was chosen for:

- Stream cipher (no padding needed)
- Parallelizable encryption/decryption
- Low memory footprint
- Hardware acceleration available (RP2350)

**NOT recommended**: AES-CBC (needs padding, sequential), AES-GCM (complex, larger overhead).

### Encrypted Packet Structure (v2.1)

```
+---------------------------------------------------------------------+
|  HEADER (10 bytes) - Always Cleartext                               |
|  [magic][type][flags][dst][src][seq_num 2B][len][session][rsv]      |
+---------------------------------------------------------------------+
|  PAYLOAD (encrypted)                                                |
|  +---------------------------------------+---------------------+    |
|  |  Ciphertext (UUID 4B + User Data)     |  MAC (4 bytes)      |    |
|  |  AES-128-CTR encrypted                |  Authentication     |    |
|  +---------------------------------------+---------------------+    |
+---------------------------------------------------------------------+
```

### Why Header is Cleartext

1. **Routing**: dst_addr needed before decryption
2. **Magic check**: Reject non-protocol packets
3. **Resource savings**: Only decrypt valid packets
4. **Anti-replay**: seq_num checked before decryption

**Risk mitigation**: Header does not contain sensitive data.

---

## AES-128-CTR Implementation

### Key Parameters

| Parameter | Size | Description |
|-----------|------|-------------|
| Key | 16 bytes | 128-bit AES key (PSK) |
| Nonce | 12 bytes | Unique per packet |
| Counter | 4 bytes | Block counter (starts at 0) |

### Nonce Construction (v2.1)

**CRITICAL**: Nonce MUST be unique for every packet with the same key.

```
Nonce (12 bytes):
+-------------+-------------+------------------+------------------+
| session_id  |  src_addr   |  Reserved (8B)   |  seq_num (2B)    |
|    (1B)     |    (1B)     |  zeros           |  Big-endian      |
+-------------+-------------+------------------+------------------+
```

**session_id** (1 byte):

- Random non-zero value from packet header
- Generated at boot via TRNG
- Different each power cycle

**src_addr** (1 byte):

- Source address from packet header
- Ensures uniqueness between devices

**Reserved** (8 bytes):

- Set to zero (reserved for future use)

**seq_num** (2 bytes):

- Monotonic counter from header (v2.1: 16-bit, big-endian)
- Increments per packet
- Wraps at 65535 (new session recommended)

```c
void build_nonce(uint8_t* nonce, const RfPacketHeader_t* header) {
    memset(nonce, 0, 12);
    nonce[0] = header->session_id;  // From packet header
    nonce[1] = header->src_addr;    // From packet header
    // nonce[2..9] = 0 (reserved)
    nonce[10] = (header->seq_num >> 8) & 0xFF;  // Big-endian
    nonce[11] = header->seq_num & 0xFF;
}
```

**Note**: Nonce is derived from packet header fields, ensuring both TX and RX
can reconstruct the same nonce without additional state synchronization.

---

## Message Authentication Code (MAC)

### MAC Options (v2.1)

| Option | Security | Size | CPU | Recommendation |
|--------|----------|------|-----|----------------|
| XOR-based | Weak | 4B | Low | Development only |
| AES-CMAC | Strong | 4B | Medium | **Recommended** |

**v2.1 Note**: MAC truncated to 4 bytes (32-bit) for overhead optimization.

### Recommended: AES-CMAC (Truncated to 4B)

```c
#define MAC_SIZE 4  // v2.1: Truncated to 4 bytes

void calculate_mac(const uint8_t* data, uint8_t len,
                   const RfPacketHeader_t* header, uint8_t* mac) {
    uint8_t full_mac[16];
    uint8_t mac_input[RF_PROTOCOL_HEADER_SIZE + RF_MAX_PAYLOAD];
    memcpy(mac_input, header, RF_PROTOCOL_HEADER_SIZE);
    memcpy(&mac_input[RF_PROTOCOL_HEADER_SIZE], data, len);
    aes_cmac(s_psk, mac_input, RF_PROTOCOL_HEADER_SIZE + len, full_mac);
    memcpy(mac, full_mac, MAC_SIZE);
}
```

---

## Anti-Replay Protection

### Session-Based Approach

```c
static uint8_t s_session_id;
static uint16_t s_seq_num;  // v2.1: 16-bit

void rf_security_init(void) {
    do { s_session_id = trng_get_byte(); } while (s_session_id == 0);
    s_seq_num = trng_get_u16();
    trng_get_bytes(s_boot_random, 6);
}
```

### Limitations (v2.1)

| Limitation | Impact | Mitigation |
|------------|--------|-----------|
| No sliding window | Out-of-order rejected | Use for reliable links |
| Counter rollover | Session invalid at 65535 | Reset session on wrap |
| 4B MAC | 2^32 collisions | OK for small networks |

---

## Version History

| Version | Date | Changes |
|---------|------|---------|
| 1.0 | 2024-12 | Initial version |
| 2.1 | 2024-12 | Optimized: Header 10B, UUID 4B, MAC 4B, seq_num 2B |

---

## References

- [RF_PROTOCOL.md](RF_PROTOCOL.md) - Protocol specification v2.1
- [RF_MESSAGES.md](RF_MESSAGES.md) - Message types
- NIST SP 800-38A - Block Cipher Modes
- RFC 4493 - AES-CMAC
