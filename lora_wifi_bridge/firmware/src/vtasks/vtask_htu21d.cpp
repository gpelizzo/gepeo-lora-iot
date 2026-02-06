#include "vtask_htu21d.h"
#include "config.h"
#include "CHTU21D.h"
#include "CI2C.h"
#include "libs/storage/settings/CAppSettings.h"
#include "libs/utils/debug/debug_config.h"
#include "pico/stdlib.h"

// TX includes based on hardware type
#if HARDWARE_TYPE == 1
    // Gateway: send via WebSocket (or HTTP fallback)
    #include "vtask_net.h"
#elif HARDWARE_TYPE == 2
    // Sensor: send via RF to master
    #include "libs/rf_protocol/rf_protocol.h"
    #include "libs/rf_protocol/rf_messages.h"
#endif

// Static instances
static CHTU21D* s_pHtu21d = nullptr;
static CAppSettings* s_pSettings = nullptr;

CHTU21D* vTaskHTU21D_GetInstance() {
    return s_pHtu21d;
}

bool vTaskHTU21D_Init(CI2C* pI2c, CAppSettings* pSettings) {
    if (pI2c == nullptr || pSettings == nullptr) {
        return false;
    }

    s_pSettings = pSettings;

    // Create HTU21D instance
    static CHTU21D htu21d(pI2c, HTU21D_I2C_ADDRESS);
    s_pHtu21d = &htu21d;

    // Initialize sensor
    if (!htu21d.init()) {
        DEBUG_PRINTF("HTU21D: NOT FOUND\r\n");
        s_pHtu21d = nullptr;
        return false;
    }

    // Configure with default settings
    CHTU21D::Settings l_settings;
    CHTU21D::getDefaultSettings(&l_settings);
    if (!htu21d.configure(&l_settings)) {
        DEBUG_PRINTF("HTU21D: CONFIG FAILED\r\n");
        s_pHtu21d = nullptr;
        return false;
    }

    DEBUG_PRINTF("HTU21D: OK\r\n");
    return true;
}

void vTaskHTU21D(void* pvParameters) {
    (void)pvParameters;

    if (s_pHtu21d == nullptr || s_pSettings == nullptr) {
        // Sensor not initialized, exit task
        vTaskDelete(nullptr);
        return;
    }

    // Get interval in minutes, convert to ms
    uint16_t l_intervalMin = s_pSettings->getTxTempIntervalMin();
    if (l_intervalMin == 0) {
        // Disabled - exit task
        DEBUG_PRINTF("HTU21D: interval=0, task disabled\r\n");
        vTaskDelete(nullptr);
        return;
    }

    uint32_t l_intervalMs = (uint32_t)l_intervalMin * 60UL * 1000UL;
    DEBUG_PRINTF("HTU21D: interval=%d min (%lu ms)\r\n", l_intervalMin, l_intervalMs);

    CHTU21D::Measurements l_data;

    while (true) {
        // Read all measurements (HTU21D uses hold master mode)
        if (s_pHtu21d->readAll(&l_data)) {
            DEBUG_PRINTF("HTU21D: T=%.1fC H=%.1f%%\r\n",
                l_data.temperature,
                l_data.humidity);

#if HARDWARE_TYPE == 1
            // Gateway: send local HTU21D data via WebSocket
            if (vTaskNet_IsAuthenticated()) {
                uint8_t l_myAddr = s_pSettings->getRfDeviceAddress();
                // Local sensor: rssi=0, snr=0 (not from RF)
                if (vTaskNet_SendSensor(l_myAddr, l_data.temperature, l_data.humidity, 0.0f, 0, 0)) {
                    DEBUG_PRINTF("[HTU->NET] Queued local (addr=0x%02X)\r\n", l_myAddr);
                }
            }
#elif HARDWARE_TYPE == 2
            // Sensor: send HTU21D data to master via RF
            RfMsg_TempHum_t l_tempHumMsg;
            rf_msg_build_temp_hum(&l_tempHumMsg,
                l_data.temperature,
                l_data.humidity,
                (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS)
            );

            uint8_t l_masterAddr = s_pSettings->getRfMasterAddress();
            RfProtoResult_t l_result = rf_send_data_with_ack(
                l_masterAddr,
                (const uint8_t*)&l_tempHumMsg,
                sizeof(l_tempHumMsg),
                true  // encrypt=true
            );

            if (l_result == RF_PROTO_OK) {
                DEBUG_PRINTF("[HTU->RF] Sent to master 0x%02X OK\r\n", l_masterAddr);
            } else {
                DEBUG_PRINTF("[HTU->RF] Send to 0x%02X failed (%d)\r\n", l_masterAddr, l_result);
            }
#endif
        }

        // Wait before next reading (uses setting interval)
        vTaskDelay(pdMS_TO_TICKS(l_intervalMs));
    }
}
