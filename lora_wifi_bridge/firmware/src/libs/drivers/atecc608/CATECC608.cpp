/**
 * @file CATECC608.cpp
 * @brief ATECC608 Secure Element driver implementation
 */

#include "CATECC608.h"
#include "CI2C.h"
#include "hal_ci2c.h"
#include "cryptoauthlib.h"
#include "libs/utils/debug/debug_config.h"
#include <string.h>

// Static device configuration
static ATCAIfaceCfg s_ateccCfg = {
    .iface_type = ATCA_I2C_IFACE,
    .devtype = ATECC608,
    .atcai2c = {
        .address = ATECC608_I2C_ADDR << 1,  // CryptoAuthLib uses 8-bit address
        .bus = 0,
        .baud = 400000
    },
    .wake_delay = 1500,
    .rx_retries = 20
};

//==============================================================================
// Constructor / Destructor
//==============================================================================

CATECC608::CATECC608(CI2C* pI2c, uint8_t sdaPin, uint8_t sclPin, uint8_t addr)
    : m_pI2c(pI2c)
    , m_sdaPin(sdaPin)
    , m_sclPin(sclPin)
    , m_addr(addr)
    , m_initialized(false)
{
    // Update config with actual address
    s_ateccCfg.atcai2c.address = addr << 1;  // Convert to 8-bit address
}

CATECC608::~CATECC608() {
    if (m_initialized) {
        atcab_release();
    }
}

//==============================================================================
// Initialization
//==============================================================================

bool CATECC608::init() {
    if (m_pI2c == nullptr || !m_pI2c->bIsValid()) {
        return false;
    }

    // Set CI2C instance and pins for HAL
    hal_ci2c_set_instance(m_pI2c);
    hal_ci2c_set_pins(m_sdaPin, m_sclPin);

    // Initialize CryptoAuthLib
    ATCA_STATUS l_status = atcab_init(&s_ateccCfg);
    DEBUG_PRINTF("[ATECC] atcab_init status=0x%02X\r\n", l_status);
    if (l_status != ATCA_SUCCESS) {
        return false;
    }

    m_initialized = true;
    DEBUG_PRINTF("[ATECC] Init OK\r\n");
    return true;
}

bool CATECC608::isPresent() {
    if (m_pI2c == nullptr) {
        return false;
    }

    // Try to wake and check response
    ATCA_STATUS l_status = atcab_wakeup();
    if (l_status == ATCA_SUCCESS) {
        atcab_idle();
        return true;
    }

    return false;
}

//==============================================================================
// Device Information
//==============================================================================

ATECC608_Status CATECC608::getSerialNumber(uint8_t* pSerial) {
    if (!m_initialized || pSerial == nullptr) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_read_serial_number(pSerial);
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::getRevision(uint8_t* pRevision) {
    if (!m_initialized || pRevision == nullptr) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_info(pRevision);
    return convertStatus(l_status);
}

//==============================================================================
// Random Number Generation
//==============================================================================

ATECC608_Status CATECC608::generateRandom(uint8_t* pRandom, size_t size) {
    if (!m_initialized || pRandom == nullptr || size == 0) {
        return ATECC_ERR_PARAM;
    }

    size_t l_offset = 0;
    uint8_t l_chunk[32];

    while (l_offset < size) {
        ATCA_STATUS l_status = atcab_random(l_chunk);
        if (l_status != ATCA_SUCCESS) {
            return convertStatus(l_status);
        }

        size_t l_copyLen = (size - l_offset > 32) ? 32 : (size - l_offset);
        memcpy(pRandom + l_offset, l_chunk, l_copyLen);
        l_offset += l_copyLen;
    }

    return ATECC_OK;
}

//==============================================================================
// ECC Operations
//==============================================================================

ATECC608_Status CATECC608::generateKeyPair(uint8_t slot, uint8_t* pPubKey) {
    if (!m_initialized || pPubKey == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_genkey(slot, pPubKey);
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::getPublicKey(uint8_t slot, uint8_t* pPubKey) {
    if (!m_initialized || pPubKey == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_get_pubkey(slot, pPubKey);
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::sign(uint8_t slot, const uint8_t* pDigest,
                                 uint8_t* pSignature) {
    if (!m_initialized || pDigest == nullptr || pSignature == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_sign(slot, pDigest, pSignature);
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::verify(const uint8_t* pDigest, const uint8_t* pSignature,
                                   const uint8_t* pPubKey) {
    if (!m_initialized || pDigest == nullptr || pSignature == nullptr || pPubKey == nullptr) {
        return ATECC_ERR_PARAM;
    }

    bool l_verified = false;
    ATCA_STATUS l_status = atcab_verify_extern(pDigest, pSignature, pPubKey, &l_verified);

    if (l_status != ATCA_SUCCESS) {
        return convertStatus(l_status);
    }

    return l_verified ? ATECC_OK : ATECC_ERR_VERIFY;
}

ATECC608_Status CATECC608::verifyWithSlot(uint8_t slot, const uint8_t* pDigest,
                                           const uint8_t* pSignature) {
    if (!m_initialized || pDigest == nullptr || pSignature == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    bool l_verified = false;
    ATCA_STATUS l_status = atcab_verify_stored(pDigest, pSignature, slot, &l_verified);

    if (l_status != ATCA_SUCCESS) {
        return convertStatus(l_status);
    }

    return l_verified ? ATECC_OK : ATECC_ERR_VERIFY;
}

//==============================================================================
// ECDH
//==============================================================================

ATECC608_Status CATECC608::ecdh(uint8_t slot, const uint8_t* pOtherPubKey,
                                 uint8_t* pSharedSecret) {
    if (!m_initialized || pOtherPubKey == nullptr || pSharedSecret == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_ecdh(slot, pOtherPubKey, pSharedSecret);
    return convertStatus(l_status);
}

//==============================================================================
// AES Operations
//==============================================================================

ATECC608_Status CATECC608::writeAesKey(uint8_t slot, const uint8_t* pKey) {
    if (!m_initialized || pKey == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    // AES key is 16 bytes, padded to 32 bytes for slot write
    uint8_t l_keyBlock[32] = {0};
    memcpy(l_keyBlock, pKey, ATECC608_AES_KEY_SIZE);

    ATCA_STATUS l_status = atcab_write_zone(ATCA_ZONE_DATA, slot, 0, 0, l_keyBlock, 32);
    DEBUG_PRINTF("[ATECC] writeAesKey slot=%d ATCA_STATUS=0x%02X\r\n", slot, l_status);
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::aesEncrypt(uint8_t slot, const uint8_t* pPlaintext,
                                       uint8_t* pCiphertext) {
    if (!m_initialized || pPlaintext == nullptr || pCiphertext == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_aes_encrypt(slot, 0, pPlaintext, pCiphertext);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] aesEncrypt slot=%d ATCA_STATUS=0x%02X\r\n", slot, l_status);
    }
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::aesDecrypt(uint8_t slot, const uint8_t* pCiphertext,
                                       uint8_t* pPlaintext) {
    if (!m_initialized || pCiphertext == nullptr || pPlaintext == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_aes_decrypt(slot, 0, pCiphertext, pPlaintext);
    return convertStatus(l_status);
}

//==============================================================================
// SHA-256 / HMAC
//==============================================================================

ATECC608_Status CATECC608::sha256(const uint8_t* pData, size_t dataLen, uint8_t* pHash) {
    if (!m_initialized || pData == nullptr || pHash == nullptr) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_sha(dataLen, pData, pHash);
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::hmacSha256(uint8_t slot, const uint8_t* pData,
                                       size_t dataLen, uint8_t* pHmac) {
    if (!m_initialized || pData == nullptr || pHmac == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_sha_hmac(pData, dataLen, slot, pHmac, SHA_MODE_TARGET_TEMPKEY);
    return convertStatus(l_status);
}

//==============================================================================
// Secure Storage
//==============================================================================

ATECC608_Status CATECC608::writeSlot(uint8_t slot, const uint8_t* pData, size_t len) {
    if (!m_initialized || pData == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_write_zone(ATCA_ZONE_DATA, slot, 0, 0, pData, len);
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::readSlot(uint8_t slot, uint8_t* pData, size_t len) {
    if (!m_initialized || pData == nullptr || slot > 15) {
        return ATECC_ERR_PARAM;
    }

    ATCA_STATUS l_status = atcab_read_zone(ATCA_ZONE_DATA, slot, 0, 0, pData, len);
    return convertStatus(l_status);
}

//==============================================================================
// Device State
//==============================================================================

ATECC608_Status CATECC608::sleep() {
    if (!m_initialized) {
        return ATECC_ERR_INIT;
    }

    ATCA_STATUS l_status = atcab_sleep();
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::wake() {
    if (!m_initialized) {
        return ATECC_ERR_INIT;
    }

    ATCA_STATUS l_status = atcab_wakeup();
    return convertStatus(l_status);
}

ATECC608_Status CATECC608::idle() {
    if (!m_initialized) {
        return ATECC_ERR_INIT;
    }

    ATCA_STATUS l_status = atcab_idle();
    return convertStatus(l_status);
}

//==============================================================================
// Diagnostic
//==============================================================================

void CATECC608::printDiagnostic() {
    DEBUG_PRINTF("\r\n========== ATECC608 DIAGNOSTIC ==========\r\n");

    if (!m_initialized) {
        DEBUG_PRINTF("ERROR: Not initialized\r\n");
        DEBUG_PRINTF("==========================================\r\n");
        return;
    }

    // Read config zone (128 bytes)
    uint8_t l_config[128];
    ATCA_STATUS l_status = atcab_read_config_zone(l_config);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("ERROR: Failed to read config zone (0x%02X)\r\n", l_status);
        DEBUG_PRINTF("==========================================\r\n");
        return;
    }

    // Serial number (bytes 0-3, 8-12)
    DEBUG_PRINTF("Serial: %02X%02X%02X%02X%02X%02X%02X%02X%02X\r\n",
        l_config[0], l_config[1], l_config[2], l_config[3],
        l_config[8], l_config[9], l_config[10], l_config[11], l_config[12]);

    // Lock bytes
    // Byte 86: LockValue (data zone) - 0x55 = unlocked
    // Byte 87: LockConfig - 0x55 = unlocked
    bool l_configLocked = (l_config[87] != 0x55);
    bool l_dataLocked = (l_config[86] != 0x55);

    DEBUG_PRINTF("Config Zone: %s (0x%02X)\r\n",
        l_configLocked ? "LOCKED" : "UNLOCKED", l_config[87]);
    DEBUG_PRINTF("Data Zone:   %s (0x%02X)\r\n",
        l_dataLocked ? "LOCKED" : "UNLOCKED", l_config[86]);

    // Byte 13: AES Enable (bit 0 = 1 means AES enabled)
    bool l_aesEnabled = (l_config[13] & 0x01) != 0;
    DEBUG_PRINTF("AES Enabled: %s (byte13=0x%02X)\r\n",
        l_aesEnabled ? "YES" : "NO", l_config[13]);

    // Slot 10 config (bytes 20 + 10*2 = 40-41)
    // SlotConfig format: 2 bytes per slot at offset 20
    uint16_t l_slot10Config = l_config[40] | (l_config[41] << 8);
    DEBUG_PRINTF("Slot 10 Config: 0x%04X\r\n", l_slot10Config);

    // Decode slot config bits for slot 10
    uint8_t l_writeConfig = (l_slot10Config >> 12) & 0x0F;
    bool l_isSecret = (l_slot10Config >> 7) & 0x01;
    bool l_encryptedRead = (l_slot10Config >> 6) & 0x01;
    bool l_limitedUse = (l_slot10Config >> 5) & 0x01;
    bool l_noMac = (l_slot10Config >> 4) & 0x01;

    // WriteConfig values per datasheet Table 2-6:
    //   0 = Never, 1 = PubInvalid, 2-3 = Always, 4-7 = Encrypt, 8-11 = ECDH, 12-15 = MAC
    const char* l_writeConfigStr = "Unknown";
    if (l_writeConfig == 0) l_writeConfigStr = "NEVER (0)";
    else if (l_writeConfig == 1) l_writeConfigStr = "PubInvalid (1)";
    else if (l_writeConfig >= 2 && l_writeConfig <= 3) l_writeConfigStr = "ALWAYS (2-3)";
    else if (l_writeConfig >= 4 && l_writeConfig <= 7) l_writeConfigStr = "Encrypt (4-7)";
    else if (l_writeConfig >= 8 && l_writeConfig <= 11) l_writeConfigStr = "ECDH (8-11)";
    else l_writeConfigStr = "MAC (12-15)";
    DEBUG_PRINTF("  WriteConfig: %s\r\n", l_writeConfigStr);
    DEBUG_PRINTF("  IsSecret: %s\r\n", l_isSecret ? "YES" : "NO");
    DEBUG_PRINTF("  EncryptedRead: %s\r\n", l_encryptedRead ? "YES" : "NO");
    DEBUG_PRINTF("  LimitedUse: %s\r\n", l_limitedUse ? "YES" : "NO");
    DEBUG_PRINTF("  NoMac: %s\r\n", l_noMac ? "YES" : "NO");

    // KeyConfig for slot 10 (bytes 96 + 10*2 = 116-117)
    uint16_t l_slot10KeyConfig = l_config[116] | (l_config[117] << 8);
    DEBUG_PRINTF("Slot 10 KeyConfig: 0x%04X\r\n", l_slot10KeyConfig);

    // Decode key config
    uint8_t l_keyType = (l_slot10KeyConfig >> 2) & 0x07;
    bool l_lockable = (l_slot10KeyConfig >> 5) & 0x01;
    bool l_reqRandom = (l_slot10KeyConfig >> 6) & 0x01;
    bool l_reqAuth = (l_slot10KeyConfig >> 7) & 0x01;

    const char* l_keyTypeStr = "Unknown";
    switch (l_keyType) {
        case 0: l_keyTypeStr = "B283 ECC"; break;
        case 1: l_keyTypeStr = "K283 ECC"; break;
        case 4: l_keyTypeStr = "P256 ECC"; break;
        case 6: l_keyTypeStr = "AES-128"; break;
        case 7: l_keyTypeStr = "SHA/Data"; break;
    }
    DEBUG_PRINTF("  KeyType: %s (%d)\r\n", l_keyTypeStr, l_keyType);
    DEBUG_PRINTF("  Lockable: %s\r\n", l_lockable ? "YES" : "NO");
    DEBUG_PRINTF("  ReqRandom: %s\r\n", l_reqRandom ? "YES" : "NO");
    DEBUG_PRINTF("  ReqAuth: %s\r\n", l_reqAuth ? "YES" : "NO");

    // Check individual slot lock status
    bool l_slot10Locked = false;
    if (atcab_is_slot_locked(10, &l_slot10Locked) == ATCA_SUCCESS) {
        DEBUG_PRINTF("Slot 10 Lock: %s\r\n", l_slot10Locked ? "LOCKED" : "UNLOCKED");
    }

    // Show all slots 8-15 config for AES alternatives
    DEBUG_PRINTF("\r\n--- SLOTS 8-15 (AES candidates) ---\r\n");
    for (uint8_t i = 8; i <= 15; i++) {
        uint16_t l_slotConfig = l_config[20 + i*2] | (l_config[21 + i*2] << 8);
        uint16_t l_keyConfig = l_config[96 + i*2] | (l_config[97 + i*2] << 8);
        uint8_t l_kt = (l_keyConfig >> 2) & 0x07;
        bool l_slotLocked = false;
        atcab_is_slot_locked(i, &l_slotLocked);
        DEBUG_PRINTF("Slot %2d: SC=0x%04X KC=0x%04X KT=%d(%s) Lock=%s\r\n",
            i, l_slotConfig, l_keyConfig, l_kt,
            (l_kt == 6) ? "AES" : "---",
            l_slotLocked ? "Y" : "N");
    }

    // Summary
    DEBUG_PRINTF("\r\n--- SUMMARY ---\r\n");
    if (!l_aesEnabled) {
        DEBUG_PRINTF(">>> ERROR: AES is DISABLED in chip config!\r\n");
    }
    if (!l_configLocked) {
        DEBUG_PRINTF(">>> Config zone NOT locked - chip needs provisioning!\r\n");
        DEBUG_PRINTF(">>> Run provisioning to configure slots and lock config.\r\n");
    } else if (!l_dataLocked) {
        DEBUG_PRINTF(">>> Config locked, Data zone UNLOCKED.\r\n");
        DEBUG_PRINTF(">>> WARNING: Data zone must be LOCKED for AES to work!\r\n");
        DEBUG_PRINTF(">>> After writing PSK, call lockDataZone().\r\n");
    } else {
        DEBUG_PRINTF(">>> Both zones LOCKED - AES should work.\r\n");
        if (l_keyType != 6) {
            DEBUG_PRINTF(">>> ERROR: Slot 10 KeyType=%d, need 6 (AES-128)!\r\n", l_keyType);
        }
    }

    DEBUG_PRINTF("==========================================\r\n");
}

bool CATECC608::isConfigLocked() {
    if (!m_initialized) {
        return false;
    }

    bool l_locked = false;
    ATCA_STATUS l_status = atcab_is_config_locked(&l_locked);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] isConfigLocked failed: 0x%02X\r\n", l_status);
        return false;
    }
    return l_locked;
}

ATECC608_Status CATECC608::provisionSlot10ForAes() {
    DEBUG_PRINTF("\r\n[ATECC] ========== PROVISIONING ==========\r\n");

    if (!m_initialized) {
        DEBUG_PRINTF("[ATECC] ERROR: Not initialized\r\n");
        return ATECC_ERR_INIT;
    }

    // Check if already locked
    bool l_configLocked = false;
    ATCA_STATUS l_status = atcab_is_config_locked(&l_configLocked);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] ERROR: Failed to check lock status: 0x%02X\r\n", l_status);
        return convertStatus(l_status);
    }

    if (l_configLocked) {
        DEBUG_PRINTF("[ATECC] Config zone already locked - cannot provision\r\n");
        return ATECC_ERR_LOCKED;
    }

    DEBUG_PRINTF("[ATECC] Config zone unlocked, proceeding with provisioning...\r\n");

    // Read current config
    uint8_t l_config[128];
    l_status = atcab_read_config_zone(l_config);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] ERROR: Failed to read config: 0x%02X\r\n", l_status);
        return convertStatus(l_status);
    }

    // Enable AES in chip config (byte 13, bit 0)
    l_config[13] |= 0x01;
    DEBUG_PRINTF("[ATECC] AES enabled (byte13=0x%02X)\r\n", l_config[13]);

    // Configure Slots 9, 10, 11 for AES key storage (backup slots)
    // This provides redundancy in case one slot gets accidentally locked
    for (uint8_t slot = 9; slot <= 11; slot++) {
        // SlotConfig[slot] at bytes 20 + slot*2:
        //   - IsSecret = 1 (bit 7) - key cannot be read
        //   - WriteConfig = 2 (bits 12-15) - "Always" = clear writes always permitted
        //   NOTE: WriteConfig values per datasheet Table 2-6:
        //     0 = Never (writes never permitted)
        //     2-3 = Always (clear writes always permitted)
        uint16_t l_slotConfig = 0x2080;  // WriteConfig=2 (bits 12-15) + IsSecret=1 (bit 7)
        l_config[20 + slot * 2] = l_slotConfig & 0xFF;
        l_config[21 + slot * 2] = (l_slotConfig >> 8) & 0xFF;

        // KeyConfig[slot] at bytes 96 + slot*2:
        //   - KeyType = 6 (bits 2-4) - AES-128 key (ATCA_AES_KEY_TYPE)
        //   - Lockable = 0 (bit 5) - slot CANNOT be locked individually (safety!)
        uint16_t l_keyConfig = (6 << 2);  // KeyType=6 (AES-128), Lockable=0
        l_config[96 + slot * 2] = l_keyConfig & 0xFF;
        l_config[97 + slot * 2] = (l_keyConfig >> 8) & 0xFF;

        DEBUG_PRINTF("[ATECC] Slot %d: SC=0x%04X KC=0x%04X\r\n", slot, l_slotConfig, l_keyConfig);
    }

    // Write modified config back (only bytes 16-84 are writable)
    // We need to write in 4-byte blocks
    // SlotConfig starts at byte 20, so block 5 (20/4)
    // Slot 10 config is at bytes 40-41, so we write block 10 (40/4)
    l_status = atcab_write_config_zone(l_config);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] ERROR: Failed to write config: 0x%02X\r\n", l_status);
        return convertStatus(l_status);
    }
    DEBUG_PRINTF("[ATECC] Config zone written successfully\r\n");

    // Lock the config zone (IRREVERSIBLE!)
    DEBUG_PRINTF("[ATECC] Locking config zone (PERMANENT)...\r\n");
    l_status = atcab_lock_config_zone();
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] ERROR: Failed to lock config: 0x%02X\r\n", l_status);
        return convertStatus(l_status);
    }

    DEBUG_PRINTF("[ATECC] Config zone LOCKED successfully!\r\n");
    DEBUG_PRINTF("[ATECC] Provisioning complete. Slots 9,10,11 ready for AES keys.\r\n");
    DEBUG_PRINTF("[ATECC] NOTE: Lockable=0 prevents individual slot lock (safety)\r\n");
    DEBUG_PRINTF("[ATECC] ==========================================\r\n");

    return ATECC_OK;
}

bool CATECC608::isSlotLocked(uint8_t slot) {
    if (!m_initialized || slot > 15) {
        return false;
    }

    bool l_locked = false;
    ATCA_STATUS l_status = atcab_is_slot_locked(slot, &l_locked);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] isSlotLocked failed: 0x%02X\r\n", l_status);
        return false;
    }
    return l_locked;
}

bool CATECC608::isDataLocked() {
    if (!m_initialized) {
        return false;
    }

    bool l_locked = false;
    ATCA_STATUS l_status = atcab_is_data_locked(&l_locked);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] isDataLocked failed: 0x%02X\r\n", l_status);
        return false;
    }
    return l_locked;
}

ATECC608_Status CATECC608::lockDataZone() {
    if (!m_initialized) {
        return ATECC_ERR_INIT;
    }

    // Check if already locked
    bool l_locked = false;
    ATCA_STATUS l_status = atcab_is_data_locked(&l_locked);
    if (l_status != ATCA_SUCCESS) {
        DEBUG_PRINTF("[ATECC] isDataLocked check failed: 0x%02X\r\n", l_status);
        return convertStatus(l_status);
    }

    if (l_locked) {
        DEBUG_PRINTF("[ATECC] Data zone already locked\r\n");
        return ATECC_OK;
    }

    DEBUG_PRINTF("[ATECC] Locking DATA ZONE (PERMANENT)...\r\n");
    l_status = atcab_lock_data_zone();
    DEBUG_PRINTF("[ATECC] lockDataZone status=0x%02X\r\n", l_status);

    return convertStatus(l_status);
}

//==============================================================================
// Helper Functions
//==============================================================================

ATECC608_Status CATECC608::convertStatus(int atcaStatus) {
    switch (atcaStatus) {
        case ATCA_SUCCESS:
            return ATECC_OK;
        case ATCA_WAKE_FAILED:
            return ATECC_ERR_WAKE;
        case ATCA_COMM_FAIL:
        case ATCA_TX_FAIL:
        case ATCA_RX_FAIL:
            return ATECC_ERR_COMM;
        case ATCA_BAD_PARAM:
        case ATCA_INVALID_SIZE:
            return ATECC_ERR_PARAM;
        case ATCA_CHECKMAC_VERIFY_FAILED:
            return ATECC_ERR_VERIFY;
        case ATCA_NOT_LOCKED:
        case ATCA_CONFIG_ZONE_LOCKED:
            return ATECC_ERR_LOCKED;
        default:
            return ATECC_ERR_UNKNOWN;
    }
}
