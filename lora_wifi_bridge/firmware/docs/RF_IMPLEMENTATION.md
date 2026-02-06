# RF Protocol Implementation Guide

## Overview

Implementation details for RF protocol v2.1 on LoRa WiFi Bridge (RP2350 + FreeRTOS).

---

## Architecture

```text
+------------------+     +------------------+     +------------------+
|   App Tasks      |     |  RF Protocol     |     |   SX1262 Driver  |
|  (vTaskHTU21D)   |     |  (rf_protocol.c) |     |   (CSX1262)      |
+--------+---------+     +--------+---------+     +--------+---------+
         |                        |                        |
         | rf_send_data_with_ack  |                        |
         +----------------------->|                        |
         |                        | encrypt (if enabled)   |
         |                        | build packet           |
         |                        |                        |
         |                        | sendPacket()           |
         |                        +----------------------->|
         |                        |                        | SPI TX
         |                        |<--- IRQ (TX_DONE) -----+
         |                        |                        |
         |                        | wait ACK (semaphore)   |
         |                        |                        |
         |                        |<--- IRQ (RX_DONE) -----+
         |                        | receivePacket()        |
         |                        +----------------------->|
         |                        |<----- raw packet ------+
         |                        |                        |
         |                        | parse + decrypt        |
         |                        | give semaphore (ACK)   |
         |<-- return RF_OK -------+                        |
         |                        |                        |
```

---

## FreeRTOS Synchronization

| Resource | Type | Purpose | Timeout |
|----------|------|---------|---------|
| g_hSpiMutex | Mutex | Exclusive SPI access | 100ms |
| s_hTxMutex | Mutex | Serialize TX+ACK | 5000ms |
| s_hAckSemaphore | BinSem | ACK notification | 2000ms |
| s_hRxDataQueue | Queue(8) | DATA to app | - |

---

## Settings: ONE EEPROM Read

Settings are loaded ONCE at boot from EEPROM and cached in the protocol layer.

```c
// Configuration passed at init (loaded from CAppSettings)
typedef struct {
    uint8_t         device_address;     // My RF address (0x01-0xFE)
    bool            encryption_enabled; // Enable AES-128-CTR
    const uint8_t*  psk;                // 16-byte Pre-Shared Key
    uint8_t         tx_power;           // TX power in dBm
} RfProtocolConfig_t;

// Cached locally in rf_protocol.c (static)
static uint8_t  s_my_address;
static bool     s_encrypt_enabled;
static uint8_t  s_psk[16];

// Called once at boot
void rf_protocol_init(const RfProtocolConfig_t* config) {
    s_my_address = config->device_address;
    s_encrypt_enabled = config->encryption_enabled;
    if (config->psk) {
        memcpy(s_psk, config->psk, 16);
    }
    // Create FreeRTOS objects...
}
```

**Rule**: App tasks NEVER call `CAppSettings::getInstance()` for RF params.
They use `rf_protocol_*` functions which use cached values.

---

## Crypto Abstraction (Software/ATECC608)

Abstract interface allows easy swap between software and hardware crypto.

```cpp
// Interface (ICryptoProvider.h)
class ICryptoProvider {
public:
    virtual ~ICryptoProvider() = default;
    virtual bool init(const uint8_t* psk, uint8_t len) = 0;
    virtual bool aes_ctr_encrypt(const uint8_t* nonce,
                                  const uint8_t* in, uint8_t* out, uint8_t len) = 0;
    virtual bool aes_ctr_decrypt(const uint8_t* nonce,
                                  const uint8_t* in, uint8_t* out, uint8_t len) = 0;
    virtual bool aes_cmac(const uint8_t* data, uint8_t len,
                          uint8_t* mac, uint8_t mac_len) = 0;
    virtual bool random_bytes(uint8_t* buf, uint8_t len) = 0;
};

// Software implementation (CCryptoSoftware.cpp)
class CCryptoSoftware : public ICryptoProvider {
    uint8_t m_key[16];
public:
    bool init(const uint8_t* psk, uint8_t len) override {
        memcpy(m_key, psk, 16);
        return true;
    }
    bool aes_ctr_encrypt(...) override { /* tiny-AES-c */ }
    bool aes_cmac(...) override { /* RFC 4493 */ }
    bool random_bytes(...) override { /* RP2350 TRNG */ }
};

// Future: ATECC608 implementation (CCryptoATECC608.cpp)
class CCryptoATECC608 : public ICryptoProvider {
    // Uses hardware secure element
    bool aes_ctr_encrypt(...) override { /* ATECC608 API */ }
};
```

**Usage in rf_protocol.c**:

```c
static ICryptoProvider* s_pCrypto = nullptr;

void rf_protocol_set_crypto(ICryptoProvider* provider) {
    s_pCrypto = provider;
}

// At boot (main.cpp):
CCryptoSoftware g_crypto;
rf_protocol_set_crypto(&g_crypto);
```

---

## TX Flow

```text
App Task                    rf_protocol                 SX1262
   |                             |                         |
   | rf_send_data_with_ack()     |                         |
   +---------------------------->|                         |
   |                             | xSemaphoreTake(TxMutex) |
   |                             | generate UUID           |
   |                             | build [HDR][UUID][DATA] |
   |                             |                         |
   |                             | if (encrypt):           |
   |                             |   aes_ctr(payload)      |
   |                             |   aes_cmac -> MAC       |
   |                             |                         |
   |                             | xSemaphoreTake(SpiMutex)|
   |                             | sendPacket() ---------->|
   |                             | xSemaphoreGive(SpiMutex)|
   |                             |                         |
   |                             | xSemaphoreTake(AckSem)  |
   |                             |   (wait up to 2000ms)   |
   |                             |                         |
   |                             |<---- ACK received ------|
   |                             | xSemaphoreGive(TxMutex) |
   |<---- RF_OK -----------------|                         |
```

**Retry Logic**:

- Max retries: 3
- Wait ACK timeout: 2000ms
- Return RF_TIMEOUT if no ACK after all retries

---

## RX Flow

```text
DIO1 IRQ                    vRfRxTask                   rf_protocol
   |                             |                           |
   | xTaskNotifyGive()           |                           |
   +---------------------------->|                           |
   |                             | ulTaskNotifyTake()        |
   |                             | handleIrq()               |
   |                             |                           |
   |                             | xSemaphoreTake(SpiMutex)  |
   |                             | receivePacket()           |
   |                             | xSemaphoreGive(SpiMutex)  |
   |                             |                           |
   |                             | rf_protocol_parse()       |
   |                             +-------------------------->|
   |                             |                           |
   |                             | check dst_addr            |
   |                             | (use cached s_my_address) |
   |                             |                           |
   |                             | if encrypted:             |
   |                             |   verify MAC              |
   |                             |   aes_ctr_decrypt()       |
   |                             |                           |
   |                             | Route packet:             |
   |                             |   DATA -> queue + ACK     |
   |                             |   ACK  -> semaphore       |
```

**Routing Rules**:

| Packet Type | dst_addr | Action |
|-------------|----------|--------|
| DATA | my_addr | Queue to app + send ACK |
| DATA | BROADCAST (0x00) | Queue to app, NO ACK |
| ACK | my_addr | xSemaphoreGive(AckSem) |
| ACK | other | Ignore (not for us) |

---

## ACK Summary

| Packet | Destination | Action |
|--------|-------------|--------|
| DATA | my_addr | Queue + send ACK |
| DATA | BROADCAST | Queue only, NO ACK |
| ACK | my_addr | Give semaphore |

---

## Encryption = CENTRALIZED

App calls: rf_send_data_with_ack(..., encrypt=true)
App receives: cleartext from queue (already decrypted)
App does NOT know about crypto internals.

---

## TX/RX Mode Transitions (CRITICAL)

### Non-Blocking TX

**IMPORTANT**: `sendPacket()` returns immediately after starting TX. The actual
transmission is NOT complete when the function returns.

```text
sendPacket() return         TX_DONE IRQ
      |                          |
      v                          v
[Start TX]----[TX in progress]----[TX complete]----[auto RX mode]
                                                        ^
                                            m_auto_rx_mode handles this
```

### DO NOT call enterRX() after sendPacket()

Calling `enterRX()` right after `sendPacket()` will **ABORT** the ongoing
transmission:

```cpp
// WRONG - This aborts the TX!
s_pLoRa->sendPacket(buffer, len);
s_pLoRa->enterRX();  // TX aborted!

// CORRECT - Let the driver handle it
s_pLoRa->sendPacket(buffer, len);
// m_auto_rx_mode=true (default) will call enterRX() after TX_DONE
```

### ACK Timing Issue

When receiving a DATA packet and sending an ACK back:

1. RX task receives DATA packet
2. RX task calls `rf_send_ack()` which calls `sendPacket()`
3. `sendPacket()` returns immediately (TX still in progress!)
4. **DO NOT** call `enterRX()` here - it would abort the ACK
5. After TX_DONE IRQ, `handleIrq()` with `m_auto_rx_mode=true` enters RX

```cpp
// In vtask_rf.cpp RX loop - CORRECT implementation:
if (pPacket->header.dst_addr == myAddr) {
    rf_send_ack(pPacket->header.src_addr, &uuid);
    // DO NOT call enterRX() here!
    // ACK TX is still in progress.
    // m_auto_rx_mode in handleIrq() handles RX entry after TX_DONE.
}
```

### SX1262 Driver Auto-RX Mode

The CSX1262 driver has `m_auto_rx_mode = true` by default. After TX_DONE IRQ,
`handleIrq()` automatically calls `enterRX()`. This is the correct way to
handle TX->RX transitions.

---

## References

- [RF_PROTOCOL.md](RF_PROTOCOL.md)
- [RF_MESSAGES.md](RF_MESSAGES.md)
- [RF_SECURITY.md](RF_SECURITY.md)
