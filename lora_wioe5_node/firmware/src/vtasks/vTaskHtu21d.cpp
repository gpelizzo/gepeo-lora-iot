/**
 * @file    vTaskHtu21d.cpp
 * @brief   FreeRTOS task for HTU21D sensor reading and RF transmission
 */

#include "vTaskHtu21d.hpp"
#include "define.h"
#include "CHTU21D.hpp"
#include "CI2C.hpp"
#include "CDebug.hpp"
#include "CRfProtocol.hpp"
#include "CIP5306.hpp"
#include "rf_types.h"
#include "rf_messages.h"

#include <cstring>

/*===========================================================================*/
/*                          Static Variables                                 */
/*===========================================================================*/

/* HTU21D instance */
static CHTU21D* s_pHtu21d = nullptr;

/* TX interval in milliseconds */
static uint32_t s_intervalMs = 0;

/* Task handle */
static TaskHandle_t s_htu21dTaskHandle = nullptr;

/* Static allocation for FreeRTOS task */
static StaticTask_t s_htu21dTaskTCB;
static StackType_t s_htu21dTaskStack[512];

/*===========================================================================*/
/*                          Task Function                                    */
/*===========================================================================*/

static void vTaskHtu21d(void* pvParameters)
{
    (void)pvParameters;

    CHTU21D::Measurements data;
    RfMsgHtu21d_t rfData;
    CRfProtocol& rfProto = CRfProtocol::getInstance();

    /* Send device boot notification (async via TX queue) */
    {
        RfMsgDeviceBoot_t bootMsg;
        bootMsg.msgId = RF_MSG_DEVICE_BOOT;
        bootMsg.batteryLevel = CIP5306::getInstance().getInstantBatteryLevel();

        DBG_PRINTF("BOOT: notify (batt=%u)\r\n", bootMsg.batteryLevel);

        RfTxRequest_t txReq;
        txReq.dstAddr = rfProto.getMasterAddr();
        txReq.type = RF_PKT_TYPE_DATA;
        txReq.encrypt = true;
        txReq.dataLen = sizeof(bootMsg);
        memcpy(txReq.data, &bootMsg, sizeof(bootMsg));

        if (rfProto.queueTx(&txReq)) {
            DBG_PRINT("BOOT: queued\r\n");
        } else {
            DBG_PRINT("BOOT: queue full!\r\n");
        }
    }

    /* Wait interval before first temperature reading */
    vTaskDelay(pdMS_TO_TICKS(s_intervalMs));

    while (true) {
        if (s_pHtu21d == nullptr || s_intervalMs == 0) {
            /* Sensor not initialized or interval not set - wait and retry */
            vTaskDelay(pdMS_TO_TICKS(10000));
            continue;
        }

        /* Read all measurements */
        if (s_pHtu21d->readAll(&data)) {
            DBG_PRINTF("HTU21D: T=%.1fC H=%.1f%%\r\n",
                data.temperature,
                data.humidity);

            /* Pack data for RF transmission */
            rfData.msgId = RF_MSG_HTU21D;
            rfData.tempX100 = (int16_t)(data.temperature * 100.0f);
            rfData.humidityX100 = (uint16_t)(data.humidity * 100.0f);
            rfData.timestamp_ms = HAL_GetTick();

            /* Send to master (async via TX queue, vTaskLoRa handles ACK) */
            RfTxRequest_t txReq;
            txReq.dstAddr = rfProto.getMasterAddr();
            txReq.type = RF_PKT_TYPE_DATA;
            txReq.encrypt = true;
            txReq.dataLen = sizeof(rfData);
            memcpy(txReq.data, &rfData, sizeof(rfData));

            if (rfProto.queueTx(&txReq)) {
                DBG_PRINT("HTU21D: queued\r\n");
            } else {
                DBG_PRINT("HTU21D: queue full!\r\n");
            }
        } else {
            DBG_PRINT("HTU21D: read fail\r\n");
        }

        /* Wait before next reading */
        vTaskDelay(pdMS_TO_TICKS(s_intervalMs));
    }
}

/*===========================================================================*/
/*                          Public Functions                                 */
/*===========================================================================*/

bool vTaskHtu21d_Init(CI2C* pI2c, uint16_t intervalMinutes)
{
    if (pI2c == nullptr || intervalMinutes == 0) {
        return false;
    }

    /* Store interval in milliseconds */
    s_intervalMs = (uint32_t)intervalMinutes * 60UL * 1000UL;

    /* Create HTU21D instance (static) */
    static CHTU21D htu21d(pI2c);
    s_pHtu21d = &htu21d;

    /* Initialize sensor */
    if (!htu21d.init()) {
        DBG_PRINT("HTU21D: NOT FOUND\r\n");
        s_pHtu21d = nullptr;
        return false;
    }

    DBG_PRINTF("HTU21D: OK (TX every %u min)\r\n", intervalMinutes);
    return true;
}

TaskHandle_t vTaskHtu21d_Create()
{
    if (s_pHtu21d == nullptr) {
        /* Sensor not initialized */
        return nullptr;
    }

    s_htu21dTaskHandle = xTaskCreateStatic(
        vTaskHtu21d,
        "HTU21D",
        sizeof(s_htu21dTaskStack) / sizeof(StackType_t),
        nullptr,
        tskIDLE_PRIORITY + 1,
        s_htu21dTaskStack,
        &s_htu21dTaskTCB
    );

    return s_htu21dTaskHandle;
}

CHTU21D* vTaskHtu21d_GetInstance()
{
    return s_pHtu21d;
}
