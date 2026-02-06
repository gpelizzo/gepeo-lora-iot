#ifndef CONFIG_H
#define CONFIG_H

// =============================================================================
// GPIO - LED
// =============================================================================
#define PIN_LED             23

// =============================================================================
// GPIO - Button (settings mode at boot)
// =============================================================================
#define PIN_BUTTON_SETTINGS 14

// =============================================================================
// GPIO - SPI (shared bus)
// =============================================================================
#define SPI_PORT            spi0
#define PIN_SPI_MISO        16
#define PIN_SPI_SCK         18
#define PIN_SPI_MOSI        19
#define SPI_FREQUENCY       1000000

// =============================================================================
// GPIO - SX1262 LoRa Module
// =============================================================================
#define PIN_SX1262_CS       17
#define PIN_SX1262_RESET    20
#define PIN_SX1262_BUSY     21
#define PIN_SX1262_DIO1     15

// =============================================================================
// GPIO - I2C0 (EEPROM)
// =============================================================================
#define I2C0_PORT           i2c0
#define PIN_I2C0_SDA        8
#define PIN_I2C0_SCL        9
#define I2C0_FREQUENCY      400000

// =============================================================================
// GPIO - I2C1 (ATECC608)
// =============================================================================
#define I2C1_PORT           i2c1
#define PIN_I2C1_SDA        2
#define PIN_I2C1_SCL        3
#define I2C1_FREQUENCY      100000      // ATECC608 max 1MHz, but 100kHz safer

// =============================================================================
// EEPROM (24LC16 = 1-byte addr, 24LC32/64/256 = 2-byte addr)
// =============================================================================
#define EEPROM_TYPE_SIZE        EEPROM_SIZE_24LC16
#define EEPROM_TYPE_PAGE_SIZE   EEPROM_PAGE_SIZE_24LC16
#define EEPROM_I2C_ADDRESS      0x50    // On I2C0

// =============================================================================
// ATECC608 Secure Element (on I2C1)
// =============================================================================
#define ATECC608_I2C_ADDRESS    0x60

// =============================================================================
// Crypto Provider
// =============================================================================
#define CRYPTO_I2C_MUTEX_TIMEOUT_MS     100     // I2C mutex timeout for ATECC608

// =============================================================================
// HTU21D Temperature/Humidity Sensor (on I2C0)
// =============================================================================
#define HTU21D_I2C_ADDRESS          0x40    // Fixed address
#define HTU21D_RESET_DELAY_MS       15      // Wait after soft reset (max 15ms per datasheet)
#define HTU21D_MEASURE_DELAY_MS     50      // Wait for measurement (14-bit: max 50ms)
#define HTU21D_MEASURE_TIMEOUT_MS   100     // Max wait for measurement
#define HTU21D_POLL_DELAY_MS        5       // Poll interval during measurement
#define HTU21D_READ_INTERVAL_MS     15000   // Read interval (15 seconds)

// =============================================================================
// GPIO - UART1 (Debug)
// =============================================================================
#define UART_PORT           uart1
#define UART_BAUD_RATE      115200
#define PIN_UART_TX         4
#define PIN_UART_RX         5

// =============================================================================
// GPIO - ESP32-WROOM WiFi Module (UART0)
// =============================================================================
#define UART0_PORT          uart0
#define UART0_BAUD_RATE     115200
#define PIN_UART0_TX        0           // GPIO0 -> ESP32 RX
#define PIN_UART0_RX        1           // GPIO1 <- ESP32 TX
#define PIN_ESP32_PWR       6           // P-MOSFET gate (LOW = power ON)
#define PIN_ESP32_EN        7           // ESP32 EN (HIGH = run, pulse to reset)
#define PIN_ESP32_IO0       12          // ESP32 IO0 (LOW = download mode)

// =============================================================================
// ESP32 Timing and Buffer Configuration
// =============================================================================
#define ESP32_POWER_ON_DELAY_MS     2000    // Wait after power on (ESP32 needs 2-3s to boot)
#define ESP32_POWER_STABILIZE_MS    100     // Power stabilization after GPIO init
#define ESP32_RESET_PULSE_MS        10      // EN pin reset pulse duration
#define ESP32_READY_TIMEOUT_MS      5000    // Wait for "ready" after boot
#define ESP32_CMD_TIMEOUT_MS        2000    // Default AT command timeout
#define ESP32_INIT_TIMEOUT_MS       5000    // Init sequence timeout
#define ESP32_WIFI_TIMEOUT_MS       30000   // WiFi connection timeout
#define ESP32_HTTP_TIMEOUT_MS       30000   // HTTP request timeout
#define ESP32_WIFI_RETRY_COUNT      3       // WiFi connection retry count
#define ESP32_WIFI_RETRY_DELAY_MS   5000    // Delay between WiFi retries
#define ESP32_RETRY_COUNT           3       // Retry count for commands
#define ESP32_UPDATE_INTERVAL_MS    10      // State machine update interval
#define ESP32_INTER_CMD_DELAY_MS    50      // Delay between AT commands (stability)
#define ESP32_RESET_DELAY_MS        1000    // Delay before ESP32 reset (error recovery)

// ESP32 HTTP Method (0 = socket-based, 1 = AT+HTTPCLIENT)
#define ESP32_USE_HTTPCLIENT        1       // Use AT+HTTPCLIENT (escape " and , in JSON)

// ESP32 Buffer Sizes
#define ESP32_RX_BUFFER_SIZE        512     // UART RX buffer
#define ESP32_SSID_MAX_LEN          32      // Max SSID length
#define ESP32_PASSWORD_MAX_LEN      64      // Max password length
#define ESP32_IP_MAX_LEN            16      // Max IP address length
#define ESP32_FW_VERSION_MAX_LEN    32      // Firmware version string

// =============================================================================
// GPIO - DotStar RGB LED (APA102)
// =============================================================================
#define PIN_DOTSTAR_CLK     11
#define PIN_DOTSTAR_DATA    10

// =============================================================================
// Timing
// =============================================================================
#define LED_BLINK_MS                500
#define BUTTON_STABILIZE_DELAY_MS   1       // Button read stabilization

// =============================================================================
// LED Task
// =============================================================================
#define LED_BRIGHTNESS              15      // DotStar brightness (0-255)
#define LED_UPDATE_INTERVAL_MS      10      // Pattern update interval

// =============================================================================
// WiFi Task
// =============================================================================
#define WIFI_AUTH_TIMEOUT_MS        60000   // API authentication timeout
#define WIFI_CONNECT_TIMEOUT_MS     30000   // WiFi connection timeout

// =============================================================================
// Settings Task
// =============================================================================
#define SETTINGS_CMD_BUFFER_SIZE    1024    // USB CDC command buffer
#define SETTINGS_JSON_MAX_SIZE      256     // JSON payload buffer

// =============================================================================
// RF Protocol
// =============================================================================
#define RF_DEFAULT_SESSION_ID       0x42    // Fallback session ID
#define RF_RX_QUEUE_SIZE            8       // RX data queue depth
#define RF_DEFAULT_ADDRESS          0x01    // Default device address
#define RF_CMD_POLL_INTERVAL_MS     100     // Command queue poll interval
#define RF_RX_BUFFER_SIZE           255     // Max RF packet size

// =============================================================================
// Network Message Queue
// =============================================================================
#define NET_MSG_DEFAULT_TIMEOUT_MS  100     // Queue send timeout for helpers

// =============================================================================
// HTTP Client
// =============================================================================
#define HTTPS_DEFAULT_PORT          443     // Default HTTPS port

// =============================================================================
// WebSocket
// =============================================================================
#define WS_RETRY_DELAY_MS           5000    // Delay between reconnection attempts
#define WS_MAX_RETRIES              20      // Reboot after this many consecutive failures
#define WS_CONNECT_TIMEOUT_MS       30000   // WebSocket connection timeout
#define WS_JSON_BUFFER_SIZE         512     // JSON message buffer size

// =============================================================================
// API Configuration
// =============================================================================
#define API_AUTH_PATH               "/api/auth/login"
#define REBOOT_DELAY_MS             3000    // Delay before watchdog reboot (for LED feedback)

// =============================================================================
// Debug Output
// =============================================================================
#define DEBUG_ENABLED       1       // Master switch (0 = zero overhead)
#define DEBUG_USE_UART      1       // Output to UART (always available)
#define DEBUG_USE_CDC       0       // Output to USB CDC (after enumeration)

#endif // CONFIG_H
