/**
 * @file    vTaskRfCmd.cpp
 * @brief   RF Command handler task implementation
 *
 * Processes commands received via RF from Master/Gateway.
 * Sends responses asynchronously via txQueue.
 *
 * Command IDs and structures will be defined in rf_commands.h (future).
 * For now, placeholder handlers are provided.
 */

#include "vTaskRfCmd.hpp"
#include "define.h"
#include "CDebug.hpp"
#include "CRfProtocol.hpp"
#include "CRelay.hpp"
#include "rf_types.h"
#include "rf_messages.h"
#include <cstring>

extern "C" {
#include "timers.h"
}

/*===========================================================================*/
/*                          Configuration                                    */
/*===========================================================================*/

#define RF_CMD_TASK_STACK_SIZE  384     /* Stack size in words (increased for relay timer handling) */
#define RF_CMD_TASK_PRIORITY    1       /* Low priority */

/*===========================================================================*/
/*                          Command IDs (placeholder)                        */
/*===========================================================================*/

/* These will be moved to rf_commands.h later */
#define RF_CMD_PING             0x01    /* Ping - respond with pong */
#define RF_CMD_GET_STATUS       0x02    /* Get device status */

/* Response status codes */
#define RF_RESP_OK              0x00
#define RF_RESP_ERROR           0x01
#define RF_RESP_UNKNOWN_CMD     0xFF

/*===========================================================================*/
/*                          Static Allocation                                */
/*===========================================================================*/

static StaticTask_t s_rfCmdTaskTCB;
static StackType_t s_rfCmdTaskStack[RF_CMD_TASK_STACK_SIZE];
static TaskHandle_t s_rfCmdTaskHandle = nullptr;

#if RELAY_ENABLED
/* Relay duration timers (one per relay, static allocation) */
#define RELAY_MAX_COUNT     4

/* Task notification bits for deferred relay operations */
#define RELAY_NOTIFY_REVERT_BASE    (1UL << 24)  /* Bits 24-27 for relay revert */
#define RELAY_NOTIFY_MASK           (0x0FUL << 24)  /* Mask for all relay bits */

struct RelayTimerCtx {
    StaticTimer_t buffer;
    TimerHandle_t handle;
    bool revertState;
};

static RelayTimerCtx s_relayTimers[RELAY_MAX_COUNT];

/**
 * @brief Timer callback - notify task to revert relay
 * @note Cannot call HAL_Delay from timer callback, so we defer to task
 */
static void relayTimerCallback(TimerHandle_t xTimer)
{
    uint8_t relayIdx = (uint8_t)(uintptr_t)pvTimerGetTimerID(xTimer);

    if (relayIdx >= RELAY_MAX_COUNT || s_rfCmdTaskHandle == nullptr) {
        return;
    }

    /* Notify task to handle relay revert (deferred processing) */
    xTaskNotify(s_rfCmdTaskHandle, RELAY_NOTIFY_REVERT_BASE << relayIdx, eSetBits);
}

/**
 * @brief Process deferred relay revert from timer
 */
static void processRelayRevert(uint8_t relayIdx)
{
    if (relayIdx >= RELAY_MAX_COUNT) {
        return;
    }

    bool revertState = s_relayTimers[relayIdx].revertState;

    /* For now only relay 0 is supported */
    if (relayIdx == 0) {
        CRelay& relay = CRelay::getInstance();
        if (revertState) {
            relay.set();
        } else {
            relay.reset();
        }
        DBG_PRINTF("RELAY[%d]: timer -> %s\r\n", relayIdx, revertState ? "SET" : "RESET");
    }
}
#endif

/*===========================================================================*/
/*                          Command Handlers                                 */
/*===========================================================================*/

/**
 * @brief Send response to command source
 */
static void sendResponse(uint8_t dstAddr, uint8_t cmdId, uint8_t status,
                         const uint8_t* data, uint8_t dataLen)
{
    CRfProtocol& proto = CRfProtocol::getInstance();

    RfTxRequest_t resp;
    resp.dstAddr = dstAddr;
    resp.type = RF_PKT_TYPE_RESPONSE;
    resp.encrypt = true;

    /* Response format: [cmdId][status][data...] */
    resp.data[0] = cmdId;
    resp.data[1] = status;
    resp.dataLen = 2;

    if (data != nullptr && dataLen > 0) {
        uint8_t copyLen = (dataLen > RF_MAX_USER_DATA - 2) ? (RF_MAX_USER_DATA - 2) : dataLen;
        memcpy(&resp.data[2], data, copyLen);
        resp.dataLen += copyLen;
    }

    if (!proto.queueTx(&resp)) {
        DBG_PRINT("RF CMD: TX queue full!\r\n");
    }
}

/**
 * @brief Handle PING command
 */
static void handlePing(const RfCommand_t* cmd)
{
    sendResponse(cmd->srcAddr, RF_CMD_PING, RF_RESP_OK, nullptr, 0);
}

/**
 * @brief Handle GET_STATUS command
 */
static void handleGetStatus(const RfCommand_t* cmd)
{
    DBG_PRINTF("RF CMD: GET_STATUS from 0x%02X\r\n", cmd->srcAddr);

    /* Build status response */
    uint8_t statusData[8];
    uint32_t uptime = HAL_GetTick() / 1000;

    statusData[0] = (uptime >> 24) & 0xFF;
    statusData[1] = (uptime >> 16) & 0xFF;
    statusData[2] = (uptime >> 8) & 0xFF;
    statusData[3] = uptime & 0xFF;

    CRfProtocol& proto = CRfProtocol::getInstance();
    statusData[4] = (uint8_t)proto.getTxCount();
    statusData[5] = (uint8_t)proto.getRxCount();
    statusData[6] = (uint8_t)proto.getTxQueueCount();
    statusData[7] = 0;  /* Reserved */

    sendResponse(cmd->srcAddr, RF_CMD_GET_STATUS, RF_RESP_OK, statusData, 8);
}


/**
 * @brief Handle RF_MSG_RELAY_CONTROL (binary relay command)
 *
 * Payload: [msgId=0x16][relayId][action][durationSec]
 * cmd->params contains: [relayId][action][durationSec] (msgId stripped, 3 bytes)
 */
static void handleRelayControl(const RfCommand_t* cmd)
{
    /* Need at least relayId + action + durationSec (3 bytes after msgId) */
    if (cmd->paramsLen < sizeof(RfMsgRelayControl_t) - 1) {
        DBG_PRINTF("RF CMD: RELAY_CONTROL too short (%d)\r\n", cmd->paramsLen);
        sendResponse(cmd->srcAddr, RF_MSG_RELAY_CONTROL, RF_RESP_ERROR, nullptr, 0);
        return;
    }

    /* Parse parameters (msgId already stripped by CRfProtocol) */
    uint8_t relayId = cmd->params[0];
    uint8_t action = cmd->params[1];
    int8_t durationSec = (int8_t)cmd->params[2];

    DBG_PRINTF("RF CMD: RELAY relay=%d action=%d dur=%d from 0x%02X\r\n",
               relayId, action, durationSec, cmd->srcAddr);

#if RELAY_ENABLED
    /* Validate relay ID */
    if (relayId >= RELAY_MAX_COUNT) {
        DBG_PRINTF("RF CMD: RELAY invalid id %d\r\n", relayId);
        sendResponse(cmd->srcAddr, RF_MSG_RELAY_CONTROL, RF_RESP_ERROR, nullptr, 0);
        return;
    }

    /* For now only relay 0 is supported */
    if (relayId != 0) {
        DBG_PRINTF("RF CMD: RELAY id %d not implemented\r\n", relayId);
        sendResponse(cmd->srcAddr, RF_MSG_RELAY_CONTROL, RF_RESP_ERROR, nullptr, 0);
        return;
    }

    CRelay& relay = CRelay::getInstance();
    bool prevState = relay.isSet();

    /* Apply action */
    switch (action) {
        case RF_RELAY_OFF:
            relay.reset();
            break;
        case RF_RELAY_ON:
            relay.set();
            break;
        case RF_RELAY_TOGGLE:
            if (relay.isSet()) {
                relay.reset();
            } else {
                relay.set();
            }
            break;
        default:
            DBG_PRINTF("RF CMD: RELAY unknown action %d\r\n", action);
            sendResponse(cmd->srcAddr, RF_MSG_RELAY_CONTROL, RF_RESP_ERROR, nullptr, 0);
            return;
    }

    /* Handle duration (temporary state change) */
    RelayTimerCtx& tmrCtx = s_relayTimers[relayId];

    if (durationSec > 0) {
        /* Create timer if not exists */
        if (tmrCtx.handle == nullptr) {
            tmrCtx.handle = xTimerCreateStatic(
                "RelayTmr",
                pdMS_TO_TICKS(1000),  /* Placeholder, will be changed */
                pdFALSE,              /* One-shot */
                (void*)(uintptr_t)relayId,  /* Timer ID = relay index */
                relayTimerCallback,
                &tmrCtx.buffer
            );
        }

        if (tmrCtx.handle != nullptr) {
            /* Stop any running timer */
            xTimerStop(tmrCtx.handle, 0);

            /* Set revert state and start timer */
            tmrCtx.revertState = prevState;
            xTimerChangePeriod(tmrCtx.handle, pdMS_TO_TICKS(durationSec * 1000), 0);
            DBG_PRINTF("RF CMD: RELAY[%d] timer %ds\r\n", relayId, durationSec);
        }
    } else if (durationSec == RF_RELAY_DURATION_PERMANENT) {
        /* Permanent: stop any running timer */
        if (tmrCtx.handle != nullptr) {
            xTimerStop(tmrCtx.handle, 0);
        }
    }

    /* Send response with actual relay state */
    uint8_t respData[2] = { relayId, relay.isSet() ? 1u : 0u };
    sendResponse(cmd->srcAddr, RF_MSG_RELAY_CONTROL, RF_RESP_OK, respData, 2);
#else
    /* Relay disabled: respond with error */
    sendResponse(cmd->srcAddr, RF_MSG_RELAY_CONTROL, RF_RESP_ERROR, nullptr, 0);
#endif
}

/**
 * @brief Handle RF_MSG_COMMAND (string-based command from Bridge)
 *
 * Bridge format: [msgId=0x15][cmd 16B][paramsLen][params...]
 * cmd->params contains: [cmd 16B][paramsLen][params...] (msgId stripped)
 */
static void handleMsgCommand(const RfCommand_t* cmd)
{
    /* Need at least cmd[16] + paramsLen byte */
    if (cmd->paramsLen < RF_MSG_CMD_NAME_SIZE + 1) {
        DBG_PRINTF("RF CMD: MSG_COMMAND too short (%d)\r\n", cmd->paramsLen);
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_ERROR, nullptr, 0);
        return;
    }

    /* Cast to structure (without msgId which is in cmd->cmdId) */
    const char* cmdName = reinterpret_cast<const char*>(cmd->params);
    uint8_t paramsLen = cmd->params[RF_MSG_CMD_NAME_SIZE];
    const uint8_t* params = &cmd->params[RF_MSG_CMD_NAME_SIZE + 1];

    DBG_PRINTF("RF CMD: '%s' paramsLen=%d from 0x%02X\r\n",
               cmdName, paramsLen, cmd->srcAddr);

    /* Handle known string commands */
    if (strcmp(cmdName, "ping") == 0) {
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_OK, nullptr, 0);
    }
    else if (strcmp(cmdName, "relay_on") == 0) {
#if RELAY_ENABLED
        CRelay::getInstance().set();
        uint8_t state = CRelay::getInstance().isSet() ? 1u : 0u;
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_OK, &state, 1);
#else
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_ERROR, nullptr, 0);
#endif
    }
    else if (strcmp(cmdName, "relay_off") == 0) {
#if RELAY_ENABLED
        CRelay::getInstance().reset();
        uint8_t state = CRelay::getInstance().isSet() ? 1u : 0u;
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_OK, &state, 1);
#else
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_ERROR, nullptr, 0);
#endif
    }
    else if (strcmp(cmdName, "status") == 0) {
        uint8_t statusData[8];
        uint32_t uptime = HAL_GetTick() / 1000;
        statusData[0] = (uptime >> 24) & 0xFF;
        statusData[1] = (uptime >> 16) & 0xFF;
        statusData[2] = (uptime >> 8) & 0xFF;
        statusData[3] = uptime & 0xFF;
        CRfProtocol& proto = CRfProtocol::getInstance();
        statusData[4] = (uint8_t)proto.getTxCount();
        statusData[5] = (uint8_t)proto.getRxCount();
        statusData[6] = (uint8_t)proto.getTxQueueCount();
        statusData[7] = 0;
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_OK, statusData, 8);
    }
    else {
        DBG_PRINTF("RF CMD: Unknown command '%s'\r\n", cmdName);
        sendResponse(cmd->srcAddr, RF_MSG_COMMAND, RF_RESP_UNKNOWN_CMD, nullptr, 0);
    }
}

/**
 * @brief Process a command from cmdQueue
 */
static void processCommand(const RfCommand_t* cmd)
{
    switch (cmd->cmdId) {
        case RF_CMD_PING:
            handlePing(cmd);
            break;

        case RF_CMD_GET_STATUS:
            handleGetStatus(cmd);
            break;


        case RF_MSG_COMMAND:
            handleMsgCommand(cmd);
            break;

        case RF_MSG_RELAY_CONTROL:
            handleRelayControl(cmd);
            break;

        default:
            DBG_PRINTF("RF CMD: Unknown cmd 0x%02X from 0x%02X\r\n",
                       cmd->cmdId, cmd->srcAddr);
            sendResponse(cmd->srcAddr, cmd->cmdId, RF_RESP_UNKNOWN_CMD, nullptr, 0);
            break;
    }
}

/*===========================================================================*/
/*                          Task Implementation                              */
/*===========================================================================*/

static void vTaskRfCmd_Function(void* pvParameters)
{
    (void)pvParameters;

    CRfProtocol& proto = CRfProtocol::getInstance();
    QueueHandle_t cmdQueue = proto.getCmdQueue();
    RfCommand_t cmd;

    DBG_PRINT("RF CMD task started\r\n");

    for (;;) {
        /* Wait for command from cmdQueue (with timeout to check relay notifications) */
        if (xQueueReceive(cmdQueue, &cmd, pdMS_TO_TICKS(100)) == pdTRUE) {
            DBG_PRINTF("RF CMD: RX 0x%02X from 0x%02X len=%d\r\n",
                       cmd.cmdId, cmd.srcAddr, cmd.paramsLen);
            processCommand(&cmd);
        }

#if RELAY_ENABLED
        /* Check for relay timer notifications (non-blocking)
         * Only clear relay bits, not other notification bits */
        uint32_t notifyValue = 0;
        if (xTaskNotifyWait(0, RELAY_NOTIFY_MASK, &notifyValue, 0) == pdTRUE) {
            /* Process relay revert notifications */
            for (uint8_t i = 0; i < RELAY_MAX_COUNT; i++) {
                if (notifyValue & (RELAY_NOTIFY_REVERT_BASE << i)) {
                    processRelayRevert(i);
                }
            }
        }
#endif
    }
}

/*===========================================================================*/
/*                          Public Functions                                 */
/*===========================================================================*/

TaskHandle_t vTaskRfCmd_Create()
{
    if (s_rfCmdTaskHandle != nullptr) {
        return s_rfCmdTaskHandle;
    }

    s_rfCmdTaskHandle = xTaskCreateStatic(
        vTaskRfCmd_Function,
        "RfCmd",
        RF_CMD_TASK_STACK_SIZE,
        nullptr,
        RF_CMD_TASK_PRIORITY,
        s_rfCmdTaskStack,
        &s_rfCmdTaskTCB
    );

    return s_rfCmdTaskHandle;
}

TaskHandle_t vTaskRfCmd_GetHandle()
{
    return s_rfCmdTaskHandle;
}
