#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "tusb.h"
#include "bsp/board_api.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "config.h"
#include "shared_resources.h"
#include "libs/drivers/spi/CSPI.h"
#include "libs/drivers/i2c/CI2C.h"
#include "libs/drivers/eeprom/CEeprom.h"
#include "libs/drivers/atecc608/CATECC608.h"
#include "libs/drivers/cdc/CCdc.hpp"
#include "libs/storage/settings/CAppSettings.h"
#include "vtask_rf.h"
#include "vtask_led.h"
#include "vtask_settings.h"
#include "vtask_cdc.h"
#include "vtask_htu21d.h"
#include "vtask_net.h"

// =============================================================================
// TinyUSB CDC callback
// =============================================================================
extern "C" void tud_cdc_rx_cb(uint8_t itf) {
    (void)itf;
    CCdc::onRxData();
}

// =============================================================================
// FreeRTOS Static Allocation Callbacks
// =============================================================================
static StaticTask_t s_idleTaskTCB;
static StackType_t s_idleTaskStack[configMINIMAL_STACK_SIZE];

extern "C" void vApplicationGetIdleTaskMemory(StaticTask_t** ppxIdleTaskTCBBuffer,
                                               StackType_t** ppxIdleTaskStackBuffer,
                                               configSTACK_DEPTH_TYPE* pulIdleTaskStackSize) {
    *ppxIdleTaskTCBBuffer = &s_idleTaskTCB;
    *ppxIdleTaskStackBuffer = s_idleTaskStack;
    *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

static StaticTask_t s_timerTaskTCB;
static StackType_t s_timerTaskStack[configTIMER_TASK_STACK_DEPTH];

extern "C" void vApplicationGetTimerTaskMemory(StaticTask_t** ppxTimerTaskTCBBuffer,
                                                StackType_t** ppxTimerTaskStackBuffer,
                                                configSTACK_DEPTH_TYPE* pulTimerTaskStackSize) {
    *ppxTimerTaskTCBBuffer = &s_timerTaskTCB;
    *ppxTimerTaskStackBuffer = s_timerTaskStack;
    *pulTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}

// SMP: Passive idle task for second core
static StaticTask_t s_passiveIdleTaskTCB;
static StackType_t s_passiveIdleTaskStack[configMINIMAL_STACK_SIZE];

extern "C" void vApplicationGetPassiveIdleTaskMemory(StaticTask_t** ppxIdleTaskTCBBuffer,
                                                      StackType_t** ppxIdleTaskStackBuffer,
                                                      configSTACK_DEPTH_TYPE* pulIdleTaskStackSize,
                                                      BaseType_t xPassiveIdleTaskIndex) {
    (void)xPassiveIdleTaskIndex;
    *ppxIdleTaskTCBBuffer = &s_passiveIdleTaskTCB;
    *ppxIdleTaskStackBuffer = s_passiveIdleTaskStack;
    *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

// =============================================================================
// Debug - uses unified debug system from debug_config.h
// =============================================================================
#include "libs/utils/debug/debug_config.h"

// =============================================================================
// Global Shared Resources (declared in shared_resources.h)
// =============================================================================

// Mutexes
SemaphoreHandle_t g_mutexI2c = nullptr;

// Hardware instances
CSPI* g_pSpi = nullptr;
CI2C* g_pI2c = nullptr;
CI2C* g_pI2cAtecc = nullptr;

// Device instances
CEeprom* g_pEeprom = nullptr;
CATECC608* g_pAtecc = nullptr;

// Local (not shared)
static CAppSettings* s_pSettings = nullptr;

// USB task - handles TinyUSB polling and CDC
static void vTaskUSB(void* pvParameters) {
    (void)pvParameters;

    while (true) {
        tud_task();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

int main() {
    // Initialize debug output first
    DEBUG_INIT();
    DEBUG_PRINTF("\r\n=== LoRa WiFi Bridge ===\r\n");
    DEBUG_PRINTF("Build: %s %s\r\n", __DATE__, __TIME__);

    // Read settings button at boot (active low with pull-up)
    gpio_init(PIN_BUTTON_SETTINGS);
    gpio_set_dir(PIN_BUTTON_SETTINGS, GPIO_IN);
    gpio_pull_up(PIN_BUTTON_SETTINGS);
    sleep_ms(BUTTON_STABILIZE_DELAY_MS);  // Let pull-up stabilize after reset
    bool l_settingsMode = (gpio_get(PIN_BUTTON_SETTINGS) == 0);
    DEBUG_PRINTF("Mode: %s\r\n", l_settingsMode ? "SETTINGS" : "NORMAL");

    // USB/TinyUSB init
    stdio_init_all();
    stdio_usb_init();
    tusb_init();
    board_init_after_tusb();

    // Initialize CDC driver
    CCdc::init();
    DEBUG_PRINTF("CDC: initialized\r\n");

    // Initialize shared SPI
    g_pSpi = new CSPI(SPI_PORT, PIN_SPI_SCK, PIN_SPI_MOSI, PIN_SPI_MISO, SPI_FREQUENCY);
    DEBUG_PRINTF("SPI: %s\r\n", (g_pSpi != nullptr && g_pSpi->bIsValid()) ? "OK" : "FAILED");

    // Initialize I2C0 for EEPROM (external pull-ups on PCB)
    g_pI2c = new CI2C(I2C0_PORT, PIN_I2C0_SDA, PIN_I2C0_SCL, I2C0_FREQUENCY);
    DEBUG_PRINTF("I2C: %s\r\n", (g_pI2c != nullptr && g_pI2c->bIsValid()) ? "OK" : "FAILED");

    // Create I2C mutex for shared bus access
    g_mutexI2c = xSemaphoreCreateMutex();
    DEBUG_PRINTF("I2C Mutex: %s\r\n", (g_mutexI2c != nullptr) ? "OK" : "FAILED");

    // Initialize EEPROM
    g_pEeprom = new CEeprom(g_pI2c, EEPROM_TYPE_SIZE, EEPROM_TYPE_PAGE_SIZE, EEPROM_I2C_ADDRESS);
    if (g_pEeprom != nullptr && g_pEeprom->isPresent()) {
        DEBUG_PRINTF("EEPROM: OK (%d bytes)\r\n", g_pEeprom->getSize());

        s_pSettings = new CAppSettings(g_pEeprom);
        bool l_settingsValid = s_pSettings->init();
        s_pSettings->printDebug();

        // Force settings mode if EEPROM content is invalid (CRC mismatch)
        if (!l_settingsValid) {
            l_settingsMode = true;
            DEBUG_PRINTF("EEPROM INVALID - forcing SETTINGS mode\r\n");
        }
    } else {
        DEBUG_PRINTF("EEPROM: NOT FOUND\r\n");
        l_settingsMode = true;  // No EEPROM = settings mode
    }

    // Initialize I2C1 for ATECC608 (dedicated bus)
    g_pI2cAtecc = new CI2C(I2C1_PORT, PIN_I2C1_SDA, PIN_I2C1_SCL, I2C1_FREQUENCY);
    DEBUG_PRINTF("I2C1 (ATECC): %s\r\n", (g_pI2cAtecc != nullptr && g_pI2cAtecc->bIsValid()) ? "OK" : "FAILED");

    // Initialize ATECC608 Secure Element
    g_pAtecc = new CATECC608(g_pI2cAtecc, PIN_I2C1_SDA, PIN_I2C1_SCL, ATECC608_I2C_ADDRESS);
    if (g_pAtecc != nullptr && g_pAtecc->init()) {
        uint8_t l_serial[9];
        ATECC608_Status l_snStatus = g_pAtecc->getSerialNumber(l_serial);
        if (l_snStatus == ATECC_OK) {
            DEBUG_PRINTF("ATECC608: OK (SN: %02X%02X%02X%02X%02X%02X%02X%02X%02X)\r\n",
                l_serial[0], l_serial[1], l_serial[2], l_serial[3], l_serial[4],
                l_serial[5], l_serial[6], l_serial[7], l_serial[8]);
        } else {
            DEBUG_PRINTF("ATECC608: SN read failed (status=%d)\r\n", (int)l_snStatus);
        }
        g_pAtecc->printDiagnostic();  // Show full chip status
        g_pAtecc->idle();  // Put back to idle
    } else {
        DEBUG_PRINTF("ATECC608: NOT FOUND\r\n");
    }

    // Create tasks - common to all modes
    xTaskCreate(vTaskUSB, "USB", 512, NULL, 1, NULL);
    xTaskCreate(vTaskLED, VTASK_LED_NAME, VTASK_LED_STACK_SIZE,
                (void*)(uintptr_t)l_settingsMode, VTASK_LED_PRIORITY, NULL);

    if (l_settingsMode) {
        // SETTINGS MODE: Only USB, LED, and Settings tasks
        xTaskCreate(vTaskSettings, VTASK_SETTINGS_NAME, VTASK_SETTINGS_STACK_SIZE,
                    s_pSettings, VTASK_SETTINGS_PRIORITY, NULL);
    } else {
        // NORMAL MODE: USB, LED, CDC tasks
        xTaskCreate(vTaskCdc, VTASK_CDC_NAME, VTASK_CDC_STACK_SIZE, NULL, VTASK_CDC_PRIORITY, NULL);

#if HARDWARE_TYPE == 1
        // Gateway: Network task starts first, RF+HTU21D start after authentication
        // Using vtask_net (WebSocket-ready) instead of vtask_wifi (HTTP-only)
        vTaskNet_SetDependencies(g_pSpi, g_pI2c);
        if (s_pSettings != nullptr && vTaskNet_Init(s_pSettings)) {
            xTaskCreate(vTaskNet, VTASK_NET_NAME, VTASK_NET_STACK_SIZE, NULL, VTASK_NET_PRIORITY, NULL);
        }

        // NOTE: Old HTTP-only task commented out for easy rollback:
        // vTaskWiFi_SetDependencies(g_pSpi, g_pI2c);
        // if (s_pSettings != nullptr && vTaskWiFi_Init(s_pSettings)) {
        //     xTaskCreate(vTaskWiFi, VTASK_WIFI_NAME, VTASK_WIFI_STACK_SIZE, NULL, VTASK_WIFI_PRIORITY, NULL);
        // }
#else
        // Sensor: No WiFi, RF+HTU21D start immediately
        if (g_pSpi != nullptr) {
            vTaskRF_Init(g_pSpi, s_pSettings);
            xTaskCreate(vTaskRF, VTASK_RF_NAME, VTASK_RF_STACK_SIZE, NULL, VTASK_RF_PRIORITY, NULL);
        }

        // Initialize HTU21D (on I2C0) - task will self-delete if interval=0
        if (vTaskHTU21D_Init(g_pI2c, s_pSettings)) {
            xTaskCreate(vTaskHTU21D, VTASK_HTU21D_NAME, VTASK_HTU21D_STACK_SIZE, NULL, VTASK_HTU21D_PRIORITY, NULL);
        }
#endif
    }


    vTaskStartScheduler();

    while (true) {}
}
