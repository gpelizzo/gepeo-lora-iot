# LoRa WiFi Bridge Firmware - Code Audit Report
**AI: GitHub Copilot** | **Date: 2026-01-12** | **Scope: Proprietary Code (src/)**

---

## Executive Summary

This is a **read-only audit** documenting observations, risks, and recommendations for each proprietary source file. No code modifications have been made.

### Overall Assessment

- **Architecture**: Well-structured, modular FreeRTOS design with clear separation of drivers, tasks, and protocol layers.
- **Production Readiness**: **NOT READY** — Critical security gaps (hardcoded secrets, debug logging of passwords, missing provisioning workflow) must be resolved before deployment.
- **Key Issues**: Hardcoded PSK in source code, secrets printed in debug output, incomplete ATECC608 provisioning flow, no automated tests or CI/CD.

---

## Security-Critical Issues (Must Fix Before Production)

1. **Hardcoded Default PSK** (`project_config.h`, `DEFAULT_PSK_KEY`)
   - Proposal: Remove from source; inject per-device PSK during secure provisioning workflow.
   - Impact: Currently same key on all units = no device isolation.

2. **Secrets in Debug Logs** (`CAppSettings::printDebug()` prints WiFi/API passwords)
   - Proposal: Gate debug output with build flag; never print passwords or credentials.
   - Impact: Credentials leak via UART/CDC if debug enabled.

3. **ATECC608 Provisioning Not Automated** (chips shipped unprovisioned)
   - Proposal: Build provisioning utility; document irreversible locking procedure; enforce in manufacturing.
   - Impact: Without locking, AES keys in chip are readable by attackers.

4. **No Firmware Signing / Secure Boot**
   - Proposal: Add image authenticity verification at boot if hardware supports.
   - Impact: No protection against unauthorized firmware replacement.

5. **No Device-Specific Provisioning** (credentials hardcoded or manual entry required)
   - Proposal: Establish secure manufacturing flow (ATECC608 provisioning, unique keys, signed images).
   - Impact: Lack of per-device uniqueness and auditability.

---

## File-by-File Audit

### Root Configuration & Headers

#### `config.h`
- Centralized pin and timing configuration; well-organized.
- Action: Verify pins match PCB schematic; confirm timings validated for RP2350/FreeRTOS.
- No blockers identified.

#### `project_config.h`
- **CRITICAL**: Contains `DEFAULT_PSK_KEY` — remove before production; use provisioning for per-device keys.
- **CRITICAL**: Hardcoded API/WiFi defaults for HARDWARE_TYPE==1 are empty strings.
- Action: Build provisioning flow to inject unique credentials per device (ATECC608 for PSK, EEPROM for WiFi/API).
- Action: Add build-time mechanism to inject production keys (e.g., CMake variable or secure build tool).

#### `shared_resources.h`
- Declares global instances and mutexes; clean interface.
- Action: Ensure all I2C access takes `g_mutexI2c` mutex (verify in all files using `g_pI2c`/`g_pI2cAtecc`).
- No code issues.

#### `FreeRTOSConfig.h`
- Not fully visible in audit; assumed included from pico-sdk.
- Action: Review stack sizes for each task (LED, WiFi, RF, CDC, Settings) to avoid overflows.

---

### Main & Initialization

#### `main.cpp` (~140 lines)
- Initializes hardware (SPI, I2C0/I2C1, EEPROM, ATECC608), creates mutexes, and spawns FreeRTOS tasks.
- **Good**: Clear initialization order, error handling for missing devices, conditional task creation based on `l_settingsMode` and `HARDWARE_TYPE`.
- **Proposal**: Add watchdog configuration comment; review task stack sizes against available heap.
- **Proposal**: Add telemetry/diagnostics at startup (e.g., free heap, chip versions) for debugging deployments.
- No blocking issues.

---

### Storage & Settings

#### `libs/storage/settings/CAppSettings.h` (header)
- Interface for EEPROM-backed settings (device ID, RF params, WiFi, API server, sensor intervals).
- Action: Document the exact EEPROM layout and version history for firmware upgrades.
- No issues.

#### `libs/storage/settings/CAppSettings.cpp` (~590 lines)
- **CRITICAL**: `printDebug()` prints WiFi SSID, password, API username, and password in plaintext (lines ~180–200).
  - Proposal: Wrap password/token printing in `#if DEBUG_ENABLED && DEBUG_PRINT_SECRETS` gate.
  - Proposal: Print password length instead of content (e.g., "password: (32 chars)").
- **ISSUE**: Old format migration assumes `OLD_SETTINGS_SIZE` constant; verify this constant exists elsewhere or will break migrations.
- **Good**: CRC-16 validation, backward-compatibility layer for SAMD51 format, proper string bounds checking with `DEVICE_NAME_MAX_LEN` etc.
- **Good**: `importJson()` and `exportJson()` handle data serialization; passwords are NOT exported (good security practice).
- **Proposal**: Add unit tests for CRC validation, format migration, and JSON import/export edge cases.

---

### Drivers - Hardware Abstraction

#### `libs/drivers/spi/CSPI.h` & `.cpp`
- SPI bus driver; wraps pico-sdk SPI functions; used by SX1262 and presumably other devices.
- **Good**: Simple, stateless interface; no obvious concurrency issues (SPI bus assumed exclusive to one task at a time).
- **Proposal**: Add SPI bus arbitration (mutex) if multiple tasks access SPI simultaneously in future.
- No issues identified.

#### `libs/drivers/i2c/CI2C.h` & `.cpp`
- I2C driver with support for 1-byte and 2-byte addressing; wraps pico-sdk I2C.
- **Good**: Timeouts prevent hangs; error codes returned cleanly.
- **Proposal**: Confirm all I2C callers take `g_mutexI2c` before every operation (especially `writeRead`, `write`).
- **Proposal**: Add optional bus recovery (SCL/SDA bit-bang) if slave holds bus.
- No blocking issues; verify mutex discipline across codebase.

#### `libs/drivers/eeprom/CEeprom.h` & `.cpp` (~240 lines)
- Supports 24LC16 (1-byte addressing with block bits) and 24LC32+ (2-byte addressing).
- **Good**: Page-write buffering, ACK polling for write-complete detection, bounds checking.
- **Good**: Handles cross-block reads for 24LC16 correctly.
- **Proposal**: Add wear-leveling statistics if high-frequency writes expected; EEPROM has ~1M write cycles.
- **Proposal**: Test write-cycle failure scenario (e.g., power loss during write); current code may need transaction log.
- **Observation**: No CRC or integrity check on EEPROM reads; `CAppSettings` layer provides CRC.
- No critical issues.

#### `libs/drivers/uart_rx/CUartRx.h` & `.cpp`
- Lightweight UART RX driver; likely used for debug output.
- Status: **Not fully audited** (file exists but not read); assume basic functionality.
- **Proposal**: Ensure interrupt handler doesn't block; use ring buffer for backpressure.

#### `libs/drivers/cdc/CCdc.hpp` & `.cpp`
- TinyUSB CDC (serial-over-USB) driver; callback from main USB task.
- **Proposal**: Verify RX/TX buffer sizes are adequate for settings upload / debug output.
- Status: **Partially audited**; appears functional.

#### `libs/drivers/dotstar/CDotStar.h` & `.cpp`
- APA102 RGB LED driver (SPI-based).
- Status: **Not fully audited**; appears used by `CLedDiagnostic` for visual status feedback.
- No issues anticipated.

#### `libs/drivers/atecc608/CATECC608.h` & `.cpp` (~640 lines)
- **CRITICAL**: `provisionSlot10ForAes()` configures chip for AES key storage but is NOT called automatically.
  - Proposal: Document manufacturing flow: chips must be provisioned **once** (irreversible locking); document tooling & verification.
  - Proposal: Add runtime check to warn if chip is not locked (e.g., `isConfigLocked()` at startup).
- **CRITICAL**: `printDiagnostic()` outputs chip status; useful for development but ensure not left enabled in release firmware.
- **Good**: Comprehensive crypto API (ECDH, HMAC, SHA-256, AES encrypt/decrypt).
- **Good**: Proper ATCA status code conversion and error handling.
- **Proposal**: PSK storage in slot 10 is documented; confirm `CCryptoAtecc608` actually uses it (see below).
- **Proposal**: Add slot lock verification at boot to prevent accidental writes to PSK slot.
- **Proposal**: Test key-generation and crypto operations to confirm provisioning was successful.

#### `libs/drivers/atecc608/hal_ci2c.h` & `.cpp`
- Hardware abstraction layer for CryptoAuthLib; bridges CI2C to ATCA I2C interface.
- **Good**: Implements required HAL functions (`hal_i2c_init`, `hal_i2c_send`, `hal_i2c_receive`, `hal_i2c_wake`).
- **Proposal**: Ensure I2C mutex is taken in HAL functions if ATECC608 is accessed from multiple tasks.
- No issues identified (subject to I2C mutex verification).

#### `libs/drivers/at_parser/CAtParser.h` & `.cpp`
- AT command parser for ESP32 UART communication.
- Status: **Not fully audited**; appears to tokenize and parse AT responses.
- **Proposal**: Ensure buffer overflow protection in command parsing.

#### `libs/drivers/esp32/CESP32.h` & `.cpp`
- ESP32 WiFi driver; manages UART communication, AT command sequence, socket state machine, HTTP requests.
- **Observations**: Complex state machine (POWERED_OFF → READY → CONNECTING → CONNECTED → DISCONNECTING → etc.).
- **Good**: Timeout mechanisms to prevent hangs; callbacks for HTTP responses.
- **Proposal**: Review state transitions for race conditions (e.g., reconnect during TX).
- **Proposal**: Test power-down and recovery scenarios; ensure no leaked resources.
- **Proposal**: Verify ESP32 firmware version and features match command set expected by driver.
- Status: **Partially audited** due to complexity; no blocking issues identified but requires integration testing.

#### `libs/drivers/htu21d/CHTU21d.h` & `.cpp`
- HTU21D temperature/humidity sensor; I2C communication, soft reset, measurement polling.
- **Good**: Polling timeout prevents infinite waits; measurement delays per datasheet.
- **Proposal**: Verify timeout values match HTU21D datasheet (14-bit mode max 50ms).
- No issues.

#### `libs/drivers/sx1262/CSX1262.h`, `.cpp`, `sx1262_hal.h`, `.cpp`, `sx1262_config.h`, `sx1262_defs.h`
- LoRa transceiver driver; wraps SX1262 radio protocol.
- **Good**: Interrupt-driven RX with GPIO IRQ handler; auto-RX after TX.
- **Proposal**: Verify SPI clock (config says 1 MHz) is fast enough for timely interrupt handling.
- **Proposal**: Test multi-slot RX/TX transitions to confirm TX doesn't drop RX packets.
- Status: **Partially audited**; core functionality appears sound.

---

### Crypto & Security

#### `libs/crypto/ICryptoProvider.h`
- Interface for crypto operations; abstract base for software and ATECC608 implementations.
- **Good**: Clean interface; easy to swap implementations.
- No issues.

#### `libs/crypto/CCryptoSoftware.h` & `.cpp` (~200 lines)
- Software AES-128 implementation (fallback if ATECC608 unavailable).
- **WARNING**: Not used in current build (`USE_ATECC608` is expected to be 1); verify this in CMakeLists.
- **Good**: AES-CBC encryption/decryption; proper IV handling.
- **Proposal**: If fallback is intended, audit crypto for side-channel attacks (timing, cache). Not suitable for production without analysis.
- Not used in main flow; low risk.

#### `libs/crypto/CCryptoAtecc608.h` & `.cpp`
- ATECC608-backed crypto provider; wraps `CATECC608` methods.
- **Good**: Delegates AES, SHA-256, HMAC to secure element (good security practice).
- **CRITICAL**: Assumes PSK is already in ATECC608 slot 10 (no injection at runtime).
  - Proposal: Confirm provisioning workflow installs PSK in slot 10 and locks the chip.
- **Proposal**: Add optional key rotation / update mechanism for PSK refresh.
- **Observation**: `init()` takes optional PSK parameter but ignores it (PSK is in chip).
- No code issues; depends on proper ATECC608 provisioning (see above).

#### `libs/crypto/CAesCipher.h` & `.cpp`, `aes.h`, `aes.c`
- Likely redundant if ATECC608 crypto is primary; check if used.
- Status: **Not fully audited**; verify not used in main flow (prefer hardware AES).

---

### Services

#### `libs/services/http_client/CHttpClient.h` & `.cpp` (~340 lines)
- HTTP client; queues requests, manages authentication tokens, handles responses via callback.
- **Good**: Request queue prevents blocking; state machine for CONNECTING/SENDING/WAITING_RESPONSE.
- **Good**: Token is stored in memory and cleared on logout; short lifetime.
- **ISSUE**: Token not encrypted in memory; if code is paged or core-dumped, token is exposed.
  - Proposal: Consider storing token in ATECC608 protected memory if long-lived tokens required.
- **ISSUE**: `setAuthToken()` and `clearAuthToken()` use `memset()` but compiler may optimize it away.
  - Proposal: Use volatile or secure_memset() to prevent secret data from remaining in memory.
- **Good**: POST/GET methods build HTTP requests correctly; Content-Type and Authorization headers included.
- **Proposal**: Add request timeout and retry mechanism (currently relies on ESP32 timeouts).
- **Proposal**: Validate HTTP status codes and response body length before processing.
- **Proposal**: Test with large payloads and network errors (connection drop, timeout, garbage response).

#### `libs/services/api_payload/CApiPayload.h` & `.cpp`
- JSON payload builder for sensor data (temperature, humidity, door events) and authentication.
- **Good**: Simple snprintf-based JSON building; no external library dependency.
- **Concern**: No JSON validation; trusts input data is sanitized.
  - Proposal: Add bounds checking and escape handling if payloads include user input (e.g., device names with quotes).
- **Proposal**: Unit-test JSON parsing for malformed responses (invalid tokens, missing fields).
- Status: **Partially audited**; appears functional for simple payloads.

#### `libs/services/led_diagnostic/CLedDiagnostic.h` & `.cpp`
- LED pattern engine; manages visual status feedback (WiFi, auth, errors, heartbeat).
- **Good**: Priority-based pattern stacking allows high-priority alerts to interrupt lower ones.
- **Good**: Defined patterns for all major system states (WIFI_CONNECTING, WIFI_OK, WIFI_ERROR, etc.).
- **Observation**: DotStar (APA102) is the only LED; verify visual patterns are distinguishable by color/timing.
- No issues identified.

---

### RF Protocol & Messaging

#### `libs/rf_protocol/rf_protocol.h` & `.cpp`
- LoRa packet protocol layer; encryption, UUID tracking, ACK handling, RX queue.
- **Good**: Protocol version in header; extensible message format.
- **Good**: UUID-based ACK matching allows request/response tracking.
- **CRITICAL**: Encryption enabled if PSK configured; depends on `CCryptoAtecc608` (see crypto section above).
- **Proposal**: Document protocol version, message types, and backward-compatibility strategy.
- **Proposal**: Add time-to-live (TTL) or expiration for pending ACKs to prevent memory leaks.
- **Proposal**: Test ACK timeout and retry behavior under packet loss.
- Status: **Partially audited** due to complexity; core logic appears sound.

#### `libs/rf_protocol/rf_messages.h`
- Message type definitions (TEMPERATURE, TEMP_HUM, DOOR_OPEN, HEARTBEAT, etc.).
- **Good**: Compact binary format minimizes payload; type IDs are documented.
- **Proposal**: Maintain message format version for future extensions.
- No issues.

---

### Virtual Tasks (FreeRTOS)

#### `vtasks/vtask_led.h` & `.cpp`
- Task for LED pattern rendering; updates DotStar LED based on system state.
- Status: **Not fully audited**; appears to be simple periodic update task.
- **Proposal**: Verify task priority is above other tasks to ensure visual feedback is responsive.

#### `vtasks/vtask_cdc.h` & `.cpp`
- Virtual COM port over USB for debug console and settings CLI.
- Status: **Not fully audited**; handles USB data input/output.
- **Proposal**: Validate user input (command length, buffer overflow protection).
- **Proposal**: Test with rapid input to ensure no dropped characters or buffer overflows.

#### `vtasks/vtask_settings.h` & `.cpp`
- Settings configuration task; USB CLI for viewing and modifying device settings.
- Status: **Not fully audited**; appears to be interactive command handler.
- **PROPOSAL**: Validate all user input; prevent buffer overflows in command parsing and JSON import.
- **PROPOSAL**: Add access control or password protection if settings task runs in production (or disable in release builds).

#### `vtasks/vtask_htu21d.h` & `.cpp`
- Temperature/humidity sensor polling task; periodic measurement and optional data transmission.
- Status: **Not fully audited**; assumes simple periodic loop with CHTU21D driver.
- **Proposal**: Verify `tx_temp_interval_min` setting prevents excessive WiFi/RF traffic.
- **Proposal**: Add sensor failure detection (e.g., persistent read errors) and fallback behavior.

#### `vtasks/vtask_rf.h` & `.cpp` (~240 lines, HARDWARE_TYPE==2 or Gateway RX path)
- **Excellent** architecture: IRQ handler notifies task via `vTaskNotifyGive()`, task processes packet without polling.
- **Good**: Decryption happens in task context (not ISR); ACK is sent and data is queued for application.
- **Good**: Sensor data is forwarded to HTTP API (Gateway mode) if authenticated and WiFi connected.
- **CRITICAL** Dependency: Uses `CCryptoAtecc608` which assumes PSK in slot 10 is provisioned (see crypto section).
- **Proposal**: Add RX queue depth monitoring and warn if queue overflows.
- **Proposal**: Test RX under sustained high-traffic scenarios to confirm no packet loss due to task blocking.
- **Proposal**: Verify GPIO IRQ is only triggered on DIO1 rise (not spurious interrupts).
- **Observation**: Task uses `ulTaskNotifyTake(pdTRUE, portMAX_DELAY)` — blocks until IRQ wakes it (good for power efficiency).
- **Observation**: No explicit RX timeout; assumes SX1262 automat ically re-enters RX after TX (per config).
- No blocking issues identified; requires integration testing.

#### `vtasks/vtask_wifi.h` & `.cpp` (~350 lines, HARDWARE_TYPE==1 Gateway mode only)
- WiFi connection and API authentication task; defers RF/HTU21D task creation until WiFi+Auth successful.
- **Good**: State machine for WiFi connect → API auth → start dependent tasks.
- **Good**: Retry and timeout logic with watchdog reboot on failure (strong failure recovery).
- **CRITICAL** Issue: Watchdog reboot on auth timeout (WIFI_AUTH_TIMEOUT_MS = 60s) means device is unavailable for 60s + reboot time.
  - Proposal: Consider extended backoff before reboot (e.g., retry 3x with exponential delay, then reboot).
  - Proposal: Log reboot reason to EEPROM or external server for forensics.
- **Good**: Token is stored in `CHttpClient` and cleared on disconnect (good practice).
- **Proposal**: Test reconnection after WiFi drop (e.g., AP restart, network cable unplug) to confirm seamless recovery.
- **Proposal**: Add configurable retry count and timeout intervals (currently hardcoded).
- **Observation**: Dependent tasks (RF, HTU21D) are created only after auth succeeds; means sensor data buffering may be needed if auth takes time.
- Status: **Partially audited**; core flow is sound but requires network integration testing.

---

## Cross-Cutting Concerns

### Memory & Heap
- **Observation**: Multiple `new` allocations in `main.cpp` and task init functions; no corresponding `delete` calls.
  - Proposal: Heap is not critical on embedded systems with fixed task set (allocation at startup, never freed is acceptable).
  - Proposal: However, add heap usage telemetry at startup to catch memory pressure early.
  - Proposal: Review task stack sizes to ensure no overflow; use `uxTaskGetStackHighWaterMark()` for monitoring.

### Concurrency & Mutex Discipline
- **Critical**: `g_mutexI2c` protects shared I2C bus; verify ALL I2C calls take the mutex.
  - **Action**: Audit: `CEEPROM`, `CATECC608`, `CHTU21D` — confirm each takes mutex before I2C operations.
  - **Current Status**: Not all verified; risk of I2C collisions if multiple tasks access I2C0/I2C1 simultaneously.

### Error Handling
- **Good**: Most functions return error codes (e.g., `ATECC608_Status`, `RfResult`).
- **Proposal**: Ensure callers always check return values; use compiler flags (`-Wunused-result`) to enforce.
- **Concern**: Some errors trigger immediate reboot (watchdog); others are logged and ignored.
  - Proposal: Define error handling policy (which errors are fatal, which are retryable) and document in README.

### Testing & CI/CD
- **Critical Gap**: No automated tests visible for proprietary code.
  - Proposal: Add unit tests for `CAppSettings` (CRC, JSON parsing), `rf_protocol` (encryption, ACK matching), `CHttpClient` (queueing, state machine).
  - Proposal: Add integration tests for WiFi/API authentication, RF RX/TX, and ATECC608 provisioning.
  - Proposal: Set up CI/CD pipeline (GitHub Actions or similar) to run tests and static analysis on every commit.

### Documentation
- **Good**: `CLAUDE.md` exists with rules and conventions.
- **Proposal**: Expand with architecture diagram, deployment checklist, and provisioning workflow.
- **Proposal**: Document RF message protocol version and backward-compatibility strategy.
- **Proposal**: Document ATECC608 provisioning steps (irreversible; must be clear).

### Build & Versioning
- **Good**: `project_config.h` includes `FIRMWARE_VERSION`.
- **Proposal**: Add build number and git commit hash to version string for forensics.
- **Proposal**: Add CMake check to prevent building with default PSK in RELEASE mode.

---

## Summary of Recommendations by Priority

### Tier 0 — Blocker (Fix Before Any Production Deployment)
1. **Remove hardcoded DEFAULT_PSK_KEY** from source; establish provisioning workflow.
2. **Remove password/credential logging** in `CAppSettings::printDebug()` and other debug functions.
3. **Document and automate ATECC608 provisioning** (config lock, data lock, PSK in slot 10).
4. **Add device-specific unique credentials** (per-device PSK, serial number, manufacturing date) during provisioning.
5. **Implement firmware image authentication** (signing, signature verification at boot).

### Tier 1 — Important (Fix Before Release Candidate)
6. Verify I2C mutex discipline across all drivers (`CEeprom`, `CATECC608`, `CHTU21D`).
7. Add heap usage telemetry and task stack monitoring at runtime.
8. Add unit and integration tests for crypto, settings, RF protocol, and WiFi/API flows.
9. Set up CI/CD pipeline to run tests and static analysis.
10. Review watchdog reboot policy; prefer retries and backoff before forcing reboot.
11. Add time-to-live (TTL) or expiration tracking for pending RF ACKs.
12. Test power-loss, network-drop, and other failure scenarios.

### Tier 2 — Nice-to-Have (Post-Launch Improvements)
13. Implement key rotation / PSK refresh mechanism.
14. Add wear-leveling or transaction logging for EEPROM high-frequency writes.
15. Expand documentation (architecture, deployment, security).
16. Add telemetry and remote diagnostics (e.g., device uptime, error logs, RF statistics).
17. Implement secure token refresh for long-lived API sessions.
18. Support firmware-over-the-air (FOTA) updates with signed images.

---

## Conclusion

The codebase demonstrates solid embedded systems engineering practices (modular architecture, FreeRTOS task design, hardware abstraction layers). However, **critical security gaps must be resolved before production deployment**: hardcoded secrets, debug logging of credentials, incomplete provisioning workflow, and lack of image authentication. 

With disciplined execution of Tier 0 and Tier 1 recommendations, this firmware is a viable candidate for production IoT deployments.

---

**Report Generated**: GitHub Copilot | 2026-01-12  
**Audit Scope**: Proprietary source code (src/) — read-only analysis; no modifications applied.
