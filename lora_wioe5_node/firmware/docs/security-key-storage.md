# Stockage sécurisé des clés PSK - STM32WLE5

## Vue d'ensemble

Le STM32WLE5 (Wio-E5) dispose de plusieurs mécanismes de sécurité pour protéger les clés cryptographiques (PSK LoRaWAN, etc.).

### Module Crypto Hardware

| Algorithme | Support |
|------------|---------|
| AES-ECB | Oui |
| AES-CBC | Oui |
| AES-CTR | Oui |
| AES-GCM/GMAC | Oui |
| AES-CCM | Oui |

**Tailles de clé:** 128-bit et 256-bit

---

## Options de stockage

| Option | Taille | Persistance | Modifiable | Sécurité |
|--------|--------|-------------|------------|----------|
| Flash normale | 256KB | Permanente | Oui | Faible |
| Flash + RDP L1 | 256KB | Permanente | Oui | Moyenne |
| PCROP | Configurable | Permanente | Non | Haute |
| Backup Registers | 80 octets | VBAT | Oui | RDP |
| AES KEYR | 32 octets | Volatile | N/A | Write-only |

---

## RDP (Read-out Protection)

Protection globale de la flash contre la lecture externe (debugger SWD/JTAG).

### Les 3 niveaux

| Niveau | Protection | Debug | Retour possible |
|--------|-----------|-------|-----------------|
| **Level 0** | Aucune | Complet | - |
| **Level 1** | Flash protégée | Oui, mais lecture flash = mass erase | Oui (efface tout) |
| **Level 2** | Totale | SWD désactivé | **NON, IRREVERSIBLE** |

### Level 0 (défaut usine)
```
┌─────────────────────────────────────┐
│  Debugger SWD/JTAG                  │
│         ↓ ↓ ↓                       │
│  ┌─────────────┐  ┌──────────────┐  │
│  │   Flash     │  │    SRAM      │  │
│  │  LECTURE OK │  │  LECTURE OK  │  │
│  └─────────────┘  └──────────────┘  │
└─────────────────────────────────────┘
```
Tout est accessible - mode développement.

### Level 1 (production)
```
┌─────────────────────────────────────┐
│  Debugger SWD/JTAG                  │
│         ↓                           │
│  ┌─────────────┐  ┌──────────────┐  │
│  │   Flash     │  │    SRAM      │  │
│  │  BLOQUÉ ✗   │  │  LECTURE OK  │  │
│  └─────────────┘  └──────────────┘  │
│                                     │
│  Si tentative lecture flash →       │
│  MASS ERASE automatique             │
└─────────────────────────────────────┘
```

### Level 2 (haute sécurité)
```
┌─────────────────────────────────────┐
│  Debugger SWD/JTAG                  │
│         ✗ DÉSACTIVÉ                 │
│  ┌─────────────┐  ┌──────────────┐  │
│  │   Flash     │  │    SRAM      │  │
│  │  BLOQUÉ     │  │   BLOQUÉ     │  │
│  └─────────────┘  └──────────────┘  │
│                                     │
│  ⚠️  PERMANENT - JTAG fusible grillé │
└─────────────────────────────────────┘
```

### Activation RDP Level 1

```c
void configure_rdp_level1(void) {
    FLASH_OBProgramInitTypeDef ob = {0};

    HAL_FLASH_Unlock();
    HAL_FLASH_OB_Unlock();

    ob.OptionType = OPTIONBYTE_RDP;
    ob.RDPLevel = OB_RDP_LEVEL_1;

    HAL_FLASHEx_OBProgram(&ob);
    HAL_FLASH_OB_Launch();  // Reset!
}
```

---

## PCROP (Proprietary Code Read-Out Protection)

Protection par zone - certaines pages flash deviennent "exécution seule".

### Principe
```
┌────────────────────────────────────────────┐
│                  FLASH                      │
│  ┌──────────────────────────────────────┐  │
│  │  Zone normale                        │  │
│  │  - Lecture OK                        │  │
│  │  - Écriture OK                       │  │
│  │  - Exécution OK                      │  │
│  └──────────────────────────────────────┘  │
│  ┌──────────────────────────────────────┐  │
│  │  Zone PCROP (clés, crypto)           │  │
│  │  - Lecture ✗ (même par le CPU!)      │  │
│  │  - Écriture ✗                        │  │
│  │  - Exécution OK ✓                    │  │
│  └──────────────────────────────────────┘  │
└────────────────────────────────────────────┘
```

### Limitation importante

**PCROP = code immuable**. Les données dans une zone PCROP ne peuvent PAS être modifiées sans désactiver PCROP (ce qui efface la zone).

### Activation PCROP

```c
void configure_pcrop(void) {
    FLASH_OBProgramInitTypeDef ob = {0};

    HAL_FLASH_Unlock();
    HAL_FLASH_OB_Unlock();

    ob.OptionType = OPTIONBYTE_PCROP;
    ob.PCROPConfig = OB_PCROP_ZONE_A | OB_PCROP_RDP_ERASE;
    ob.PCROP1AStartAddr = 0x08020000;  // Début zone PCROP
    ob.PCROP1AEndAddr = 0x08021FFF;    // Fin zone PCROP (8KB)

    HAL_FLASHEx_OBProgram(&ob);
    HAL_FLASH_OB_Launch();  // Reset!
}
```

### Configuration linker script

```ld
MEMORY
{
  FLASH (rx)       : ORIGIN = 0x08000000, LENGTH = 128K
  FLASH_PCROP (rx) : ORIGIN = 0x08020000, LENGTH = 8K
  FLASH_SETTINGS(rw): ORIGIN = 0x0803F800, LENGTH = 2K
  RAM (rwx)        : ORIGIN = 0x20000000, LENGTH = 64K
}

SECTIONS
{
  .pcrop : {
    *(.pcrop)
    *(.pcrop*)
  } > FLASH_PCROP

  .settings : {
    *(.settings)
  } > FLASH_SETTINGS
}
```

---

## Backup Registers

20 registres de 32 bits (80 octets) conservés tant que VBAT est alimenté.

### Caractéristiques
```
┌─────────────────────────────────────────────┐
│              Alimentation                    │
│                                             │
│   VDD ──┬──→ MCU principal                  │
│         │                                   │
│   VBAT ─┴──→ ┌─────────────────────────┐    │
│              │  Domaine Backup         │    │
│              │  ├─ RTC                 │    │
│              │  ├─ 20 Backup Registers │    │
│              │  └─ LSE oscillator      │    │
│              └─────────────────────────┘    │
└─────────────────────────────────────────────┘
```

### Accès

```c
// Écrire
void write_backup_reg(uint32_t reg_num, uint32_t value) {
    HAL_PWR_EnableBkUpAccess();
    HAL_RTCEx_BKUPWrite(&hrtc, reg_num, value);
    HAL_PWR_DisableBkUpAccess();
}

// Lire
uint32_t read_backup_reg(uint32_t reg_num) {
    return HAL_RTCEx_BKUPRead(&hrtc, reg_num);
}
```

### Usage recommandé pour LoRaWAN

```
┌────────────────────────────────────────────┐
│  20 Backup Registers (80 octets)           │
├────────────────────────────────────────────┤
│  BKP_DR0-3  │ Réservé ou flags             │
│  BKP_DR4    │ DevAddr                      │
│  BKP_DR5    │ Frame counter UP             │
│  BKP_DR6    │ Frame counter DOWN           │
│  BKP_DR7-18 │ Libre                        │
│  BKP_DR19   │ Magic value                  │
└────────────────────────────────────────────┘
```

---

## Architecture recommandée

### Organisation mémoire

```
┌──────────────────────────────────────────────────────┐
│                      FLASH                            │
│  ┌────────────────────────────────────────────────┐  │
│  │  Code application (normal)                     │  │
│  │  0x08000000 - 0x0801FFFF                       │  │
│  └────────────────────────────────────────────────┘  │
│  ┌────────────────────────────────────────────────┐  │
│  │  PCROP Zone - Crypto functions (immuable)      │  │
│  │  - Fonctions AES avec clé master intégrée      │  │
│  │  - Fonction de dérivation de clés              │  │
│  │  0x08020000 - 0x08021FFF (8KB)                 │  │
│  └────────────────────────────────────────────────┘  │
│  ┌────────────────────────────────────────────────┐  │
│  │  Settings Zone (normal, modifiable)            │  │
│  │  - PSK chiffrée avec clé master                │  │
│  │  - DevAddr, config LoRa, etc.                  │  │
│  │  0x0803F800 - 0x0803FFFF (2KB = 1 page)        │  │
│  └────────────────────────────────────────────────┘  │
└──────────────────────────────────────────────────────┘
```

### Flux de sécurité

```
┌─────────────────────────────────────────────────────┐
│  Mise à jour PSK                                    │
│                                                     │
│  Nouvelle PSK (clair)                               │
│       │                                             │
│       ▼                                             │
│  ┌─────────────────────┐                            │
│  │  encrypt_psk()      │ ← Fonction PCROP           │
│  │  (master_key)       │   Master key invisible     │
│  └─────────────────────┘                            │
│       │                                             │
│       ▼                                             │
│  PSK chiffrée → Stockée en flash normale            │
└─────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────┐
│  Utilisation PSK                                    │
│                                                     │
│  PSK chiffrée (flash)                               │
│       │                                             │
│       ▼                                             │
│  ┌─────────────────────┐                            │
│  │  decrypt_psk()      │ ← Fonction PCROP           │
│  │  (master_key)       │                            │
│  └─────────────────────┘                            │
│       │                                             │
│       ▼                                             │
│  PSK clair → Chargée dans AES->KEYR (volatile)      │
└─────────────────────────────────────────────────────┘
```

---

## Implémentation

### Zone PCROP - Fonctions crypto (immuable)

```c
// crypto_pcrop.c - Compilé dans section .pcrop

__attribute__((section(".pcrop")))
static const uint8_t master_key[16] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF
};

__attribute__((section(".pcrop")))
void decrypt_psk(const uint8_t *encrypted_psk, uint8_t *psk_out) {
    CRYP_HandleTypeDef hcryp = {0};
    hcryp.Instance = AES;
    hcryp.Init.DataType = CRYP_DATATYPE_8B;
    hcryp.Init.KeySize = CRYP_KEYSIZE_128B;
    hcryp.Init.pKey = (uint32_t*)master_key;
    hcryp.Init.Algorithm = CRYP_AES_ECB;

    HAL_CRYP_Init(&hcryp);
    HAL_CRYP_Decrypt(&hcryp, (uint32_t*)encrypted_psk, 16,
                     (uint32_t*)psk_out, 100);
    HAL_CRYP_DeInit(&hcryp);
}

__attribute__((section(".pcrop")))
void encrypt_psk(const uint8_t *psk, uint8_t *encrypted_out) {
    CRYP_HandleTypeDef hcryp = {0};
    hcryp.Instance = AES;
    hcryp.Init.DataType = CRYP_DATATYPE_8B;
    hcryp.Init.KeySize = CRYP_KEYSIZE_128B;
    hcryp.Init.pKey = (uint32_t*)master_key;
    hcryp.Init.Algorithm = CRYP_AES_ECB;

    HAL_CRYP_Init(&hcryp);
    HAL_CRYP_Encrypt(&hcryp, (uint32_t*)psk, 16,
                     (uint32_t*)encrypted_out, 100);
    HAL_CRYP_DeInit(&hcryp);
}
```

### Zone Settings - Données modifiables

```c
// settings.h

typedef struct {
    uint32_t magic;                  // 0xLORA0001
    uint8_t  encrypted_nwk_key[16];  // Chiffré avec master_key
    uint8_t  encrypted_app_key[16];  // Chiffré avec master_key
    uint32_t dev_addr;
    uint8_t  spreading_factor;
    uint8_t  tx_power;
    uint16_t reserved;
    uint32_t crc;
} settings_t;

#define SETTINGS_ADDR  0x0803F800
#define SETTINGS_MAGIC 0x4C4F5241  // "LORA"
```

```c
// settings.c

void load_psk(uint8_t *nwk_key, uint8_t *app_key) {
    settings_t *settings = (settings_t*)SETTINGS_ADDR;

    if (settings->magic != SETTINGS_MAGIC) {
        // Settings invalides, utiliser valeurs par défaut
        memset(nwk_key, 0, 16);
        memset(app_key, 0, 16);
        return;
    }

    // Déchiffre via fonction PCROP
    decrypt_psk(settings->encrypted_nwk_key, nwk_key);
    decrypt_psk(settings->encrypted_app_key, app_key);
}

HAL_StatusTypeDef save_settings(const settings_t *new_settings) {
    HAL_FLASH_Unlock();

    // Effacer la page
    FLASH_EraseInitTypeDef erase = {
        .TypeErase = FLASH_TYPEERASE_PAGES,
        .Page = (SETTINGS_ADDR - FLASH_BASE) / FLASH_PAGE_SIZE,
        .NbPages = 1
    };
    uint32_t error;
    HAL_FLASHEx_Erase(&erase, &error);

    // Écrire par double-words (64 bits)
    uint64_t *src = (uint64_t*)new_settings;
    uint32_t addr = SETTINGS_ADDR;
    for (size_t i = 0; i < sizeof(settings_t)/8; i++) {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr, src[i]);
        addr += 8;
    }

    HAL_FLASH_Lock();
    return HAL_OK;
}

HAL_StatusTypeDef update_psk(const uint8_t *nwk_key, const uint8_t *app_key) {
    settings_t new_settings;
    settings_t *current = (settings_t*)SETTINGS_ADDR;

    // Copier settings actuels
    memcpy(&new_settings, current, sizeof(settings_t));
    new_settings.magic = SETTINGS_MAGIC;

    // Chiffrer les nouvelles clés via fonction PCROP
    encrypt_psk(nwk_key, new_settings.encrypted_nwk_key);
    encrypt_psk(app_key, new_settings.encrypted_app_key);

    new_settings.crc = calculate_crc(&new_settings);

    return save_settings(&new_settings);
}
```

---

## Protection Tamper (optionnel)

Effacement automatique des backup registers si intrusion détectée.

```c
void configure_tamper(void) {
    RTC_TamperTypeDef tamper = {0};

    tamper.Tamper = RTC_TAMPER_1;
    tamper.Trigger = RTC_TAMPERTRIGGER_FALLINGEDGE;
    tamper.NoErase = RTC_TAMPER_ERASE_BACKUP_ENABLE;
    tamper.MaskFlag = RTC_TAMPERMASK_FLAG_DISABLE;
    tamper.Filter = RTC_TAMPERFILTER_DISABLE;

    HAL_RTCEx_SetTamper(&hrtc, &tamper);
}
```

---

## Checklist déploiement production

- [ ] Master key unique générée pour chaque lot/produit
- [ ] PCROP configuré sur zone crypto
- [ ] RDP Level 1 activé
- [ ] Settings initiaux programmés (PSK chiffrée)
- [ ] Test de lecture flash via debugger (doit échouer)
- [ ] Test fonctionnel LoRaWAN
- [ ] Backup registers utilisés pour frame counters

---

## Références

- STM32WLE5 Reference Manual (RM0461)
- STM32WLE5 Datasheet
- AN5156 - STM32 secure firmware install
- AN4701 - Proprietary code read-out protection (PCROP)
