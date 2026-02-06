# ATECC608 Provisioning Guide

## Overview

The ATECC608 is a secure element used for storing the PSK (Pre-Shared Key) used in RF packet encryption. The chip requires a one-time provisioning process before it can perform AES operations.

**WARNING: Provisioning locks are PERMANENT and IRREVERSIBLE. Once locked, the configuration cannot be changed.**

## Chip Architecture

The ATECC608 has two main zones:
- **Config Zone**: Defines slot configuration (key types, permissions, etc.)
- **Data Zone**: Contains the actual key material

Both zones must be locked for AES operations to work.

## Slot Usage

| Slot | Usage        | Key Type | Notes                    |
|------|--------------|----------|--------------------------|
| 9    | AES Key      | AES-128  | Reserved for future use  |
| 10   | PSK          | AES-128  | RF packet encryption key |
| 11   | AES Key      | AES-128  | Reserved for future use  |

## Provisioning States

### State 1: Factory Default (Unprovisionned)
```
Config Zone: UNLOCKED
Data Zone:   UNLOCKED
AES Operations: NOT AVAILABLE
```

### State 2: Config Locked (Intermediate)
```
Config Zone: LOCKED
Data Zone:   UNLOCKED
AES Operations: NOT AVAILABLE
```
At this stage, slot configuration is fixed but keys can still be written.

### State 3: Fully Provisionned (Production Ready)
```
Config Zone: LOCKED
Data Zone:   LOCKED
AES Operations: AVAILABLE
```
This is the final state required for production devices.

## Provisioning Workflow

### Automatic Provisioning via JSON

The simplest way to provision a device is via the settings JSON interface:

1. Connect to the device via USB CDC
2. Send a JSON with the PSK field:
```json
{"psk":"0123456789ABCDEF0123456789ABCDEF"}
```

The firmware automatically:
1. Checks if config zone is locked
2. If not, runs `provisionSlot10ForAes()` to configure slots and lock config zone
3. Writes the PSK to slot 10
4. Locks the data zone (required for AES operations)

### Manual Provisioning (via code)

```cpp
// 1. Initialize ATECC608
g_pAtecc->init();

// 2. Check status
g_pAtecc->printDiagnostic();

// 3. Provision if needed (locks config zone)
if (!g_pAtecc->isConfigLocked()) {
    g_pAtecc->provisionSlot10ForAes();
}

// 4. Write PSK (16 bytes for AES-128)
uint8_t psk[16] = { /* your key */ };
g_pAtecc->writeAesKey(10, psk);

// 5. Lock data zone (PERMANENT!)
if (!g_pAtecc->isDataLocked()) {
    g_pAtecc->lockDataZone();
}
```

## Diagnostic Output

Use `g_pAtecc->printDiagnostic()` to check provisioning status:

```
==========================================
       ATECC608 DIAGNOSTIC
==========================================
Serial: XX XX XX XX XX XX XX XX XX
Revision: 00 00 60 03
Config Zone: LOCKED
Data Zone:  LOCKED
Slot 10 Config:
  SlotConfig: 0x2083
  KeyConfig:  0x001C
  KeyType: 6 (AES-128)
  IsSecret: YES
>>> Both zones LOCKED - AES should work.
==========================================
```

## Important Warnings

1. **IRREVERSIBLE**: Once locked, zones cannot be unlocked. A misconfigured chip must be discarded.

2. **Test First**: Always test provisioning on a development board before production.

3. **Same PSK Required**: All devices in the same RF network must have the same PSK.

4. **No Key Export**: Once written to slot 10 with IsSecret=1, the PSK cannot be read back.

5. **Backup PSK**: Keep a secure backup of PSKs used for each device/network.

## Error Codes

| Code | Meaning |
|------|---------|
| ATECC_OK (0) | Success |
| ATECC_ERR_INIT (1) | Device not initialized |
| ATECC_ERR_COMM (2) | I2C communication error |
| ATECC_ERR_LOCKED (6) | Zone already locked |

## Manufacturing Checklist

- [ ] Device powered on and ATECC608 detected
- [ ] Run `printDiagnostic()` to verify initial state (both zones unlocked)
- [ ] Prepare unique PSK for device/network (32 hex chars = 16 bytes)
- [ ] Send JSON with PSK via USB CDC
- [ ] Verify "DATA ZONE LOCKED - AES operations enabled!" message
- [ ] Run `printDiagnostic()` to confirm final state
- [ ] Test RF encryption/decryption with another provisioned device
- [ ] Record device serial number and PSK association (securely!)
