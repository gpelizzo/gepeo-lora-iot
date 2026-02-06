# ATECC608 PSK Provisioning - Procédure Sécurisée

## AVERTISSEMENT CRITIQUE

L'ATECC608 a des opérations **IRRÉVERSIBLES**:
- `lockConfigZone()` - Verrouille config = PERMANENT
- `lockDataZone()` - Verrouille data = PERMANENT

**Si mal configuré avant lock = chip BRIQUÉ définitivement.**

---

## WriteConfig - IMPORTANT (Datasheet Table 2-6)

| WriteConfig | Valeur | Comportement après Data Zone Lock |
|-------------|--------|-----------------------------------|
| Never | 0 | Écriture JAMAIS permise |
| PubInvalid | 1 | Conditions spéciales |
| **Always** | **2-3** | **Écriture TOUJOURS permise** |
| Encrypt | 4-7 | Écriture chiffrée requise |
| ECDH | 8-11 | Opérations ECDH |
| MAC | 12-15 | MAC requis |

**IMPORTANT**: Pour pouvoir réécrire la PSK après Data Zone Lock,
il faut **WriteConfig = 2 ou 3** (pas 0 !).

Le code actuel utilise `WriteConfig = 2` (0x2080 dans SlotConfig).

---

## État requis pour AES

| Zone | État | Opération |
|------|------|-----------|
| Config | LOCKED | Obligatoire pour data access |
| Data | LOCKED | Obligatoire pour AES operations |

**Slot 10 requirements:**
- KeyType = 6 (AES-128)
- IsSecret = 1 (clé non lisible)
- WriteConfig = 2 (réécritures permises)

---

## Procédure de provisioning sûre

### PHASE 1: Diagnostic (READ-ONLY, sans risque)

```cpp
// Dans main.cpp ou vtask_settings.cpp
g_pAtecc->printDiagnostic();
```

**Vérifier dans la sortie:**
```
Config Zone: UNLOCKED (0x55) ou LOCKED (0x00)
Data Zone:   UNLOCKED (0x55) ou LOCKED (0x00)
AES Enabled: YES
Slot 10 KeyConfig: KeyType = AES-128 (6)
```

### PHASE 2: Provisioning config (si config UNLOCKED)

```cpp
// ATTENTION: Action IRRÉVERSIBLE
if (!g_pAtecc->isConfigLocked()) {
    ATECC608_Status status = g_pAtecc->provisionSlot10ForAes();
    // Cette fonction:
    // 1. Active AES (byte 13 bit 0)
    // 2. Configure slots 9,10,11 pour AES (KeyType=6, IsSecret=1, Lockable=0)
    // 3. LOCK la config zone (PERMANENT)
}
```

### PHASE 3: Écriture PSK (si data UNLOCKED)

```cpp
// Sécuritaire tant que data zone est UNLOCKED
if (g_pAtecc->isConfigLocked() && !g_pAtecc->isDataLocked()) {
    uint8_t psk[16] = {0x01, 0x02, ..., 0x10};  // Ta clé PSK
    ATECC608_Status status = g_pAtecc->writeAesKey(10, psk);
    if (status != ATECC_OK) {
        DEBUG_PRINTF("ERREUR: writeAesKey failed: %d\n", status);
    }
}
```

### PHASE 4: Test AES (AVANT de lock data)

```cpp
// Test encrypt/decrypt AVANT de locker
if (g_pAtecc->isConfigLocked() && !g_pAtecc->isDataLocked()) {
    uint8_t plaintext[16] = "Hello ATECC608!";
    uint8_t ciphertext[16];
    uint8_t decrypted[16];

    // Encrypt
    ATECC608_Status status = g_pAtecc->aesEncrypt(10, plaintext, ciphertext);
    if (status != ATECC_OK) {
        DEBUG_PRINTF("ERREUR: AES encrypt failed: %d\n", status);
        // NE PAS LOCK - config potentiellement incorrecte
        return;
    }

    // Decrypt
    status = g_pAtecc->aesDecrypt(10, ciphertext, decrypted);
    if (status != ATECC_OK) {
        DEBUG_PRINTF("ERREUR: AES decrypt failed: %d\n", status);
        return;
    }

    // Vérifier
    if (memcmp(plaintext, decrypted, 16) == 0) {
        DEBUG_PRINTF("TEST OK - AES fonctionne!\n");
        // Maintenant seulement on peut considérer locker
    } else {
        DEBUG_PRINTF("ERREUR: Decrypt mismatch!\n");
    }
}
```

### PHASE 5: Lock Data Zone (DERNIÈRE ÉTAPE)

```cpp
// ATTENTION: IRRÉVERSIBLE - faire SEULEMENT si test OK
// Noter: AES ne fonctionne qu'après ce lock
if (testOk) {
    ATECC608_Status status = g_pAtecc->lockDataZone();
    if (status == ATECC_OK) {
        DEBUG_PRINTF("Data zone locked - AES opérationnel\n");
    }
}
```

---

## Ce qui a probablement détruit les chips précédents

### Scénario 1: Lock config avec mauvaise config
- KeyType != 6 pour slot AES
- AES non activé (byte 13)
- → Impossible d'utiliser AES, impossible de corriger

### Scénario 2: Lock data prématurément
- PSK pas écrite ou invalide
- Config incorrecte
- → AES échoue, impossible de ré-écrire

### Scénario 3: Slot verrouillé individuellement
- Si Lockable=1 dans config et slot locké
- → Impossible de changer la clé

---

## Code de test complet

```cpp
void testAteccProvisioning(CATECC608* pAtecc) {
    DEBUG_PRINTF("\n=== ATECC608 PROVISIONING TEST ===\n");

    // 1. Diagnostic
    pAtecc->printDiagnostic();

    bool configLocked = pAtecc->isConfigLocked();
    bool dataLocked = pAtecc->isDataLocked();

    DEBUG_PRINTF("Config: %s\n", configLocked ? "LOCKED" : "UNLOCKED");
    DEBUG_PRINTF("Data:   %s\n", dataLocked ? "LOCKED" : "UNLOCKED");

    // 2. Si tout déjà locké, tester AES
    if (configLocked && dataLocked) {
        DEBUG_PRINTF("\nChip déjà provisionné, test AES...\n");
        uint8_t plain[16] = {0};
        uint8_t cipher[16];
        if (pAtecc->aesEncrypt(10, plain, cipher) == ATECC_OK) {
            DEBUG_PRINTF("AES OK!\n");
        } else {
            DEBUG_PRINTF("AES FAILED - chip peut être briqué\n");
        }
        return;
    }

    // 3. Config unlocked - STOP et attendre confirmation
    if (!configLocked) {
        DEBUG_PRINTF("\n>>> Config UNLOCKED\n");
        DEBUG_PRINTF(">>> Pour provisionner: appeler provisionSlot10ForAes()\n");
        DEBUG_PRINTF(">>> ATTENTION: Irréversible!\n");
        return;
    }

    // 4. Config locked, data unlocked - peut écrire PSK
    if (configLocked && !dataLocked) {
        DEBUG_PRINTF("\n>>> Prêt pour écriture PSK\n");
        DEBUG_PRINTF(">>> Écrire PSK avec writeAesKey(10, psk)\n");
        DEBUG_PRINTF(">>> Puis tester AVANT de locker data\n");
    }
}
```

---

## Checklist avant chaque opération

### Avant provisionSlot10ForAes():
- [ ] Config zone est UNLOCKED
- [ ] Tu comprends que c'est PERMANENT
- [ ] Tu as un backup de ta PSK

### Avant writeAesKey():
- [ ] Config zone est LOCKED
- [ ] Data zone est UNLOCKED
- [ ] PSK est correcte (16 bytes)

### Avant lockDataZone():
- [ ] PSK écrite avec succès
- [ ] Test AES encrypt/decrypt OK
- [ ] Tu comprends que c'est PERMANENT

---

## Slots recommandés

Le code actuel utilise:
- **Slot 10**: PSK principale
- **Slots 9, 11**: Backup (même config)

Tu peux utiliser slot 9 ou 11 si slot 10 pose problème.
