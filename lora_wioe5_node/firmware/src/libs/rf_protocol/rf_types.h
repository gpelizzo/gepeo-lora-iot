/**
 * @file    rf_types.h
 * @brief   RF Protocol types, enums, and error codes
 */

#ifndef RF_TYPES_H
#define RF_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include "rf_config.h"

/*===========================================================================*/
/*                          Error Codes                                      */
/*===========================================================================*/

typedef enum {
    RF_PROTO_OK             =  0,   /* Success */
    RF_PROTO_ERROR          = -1,   /* Generic error */
    RF_PROTO_TIMEOUT        = -2,   /* ACK timeout */
    RF_PROTO_INVALID_PARAM  = -3,   /* Invalid parameter */
    RF_PROTO_NOT_INIT       = -4,   /* Protocol not initialized */
    RF_PROTO_TX_BUSY        = -5,   /* TX in progress (mutex timeout) */
    RF_PROTO_DECRYPT_FAIL   = -6,   /* MAC verification failed */
    RF_PROTO_QUEUE_FULL     = -7,   /* RX queue overflow */
    RF_PROTO_INVALID_PACKET = -8,   /* Invalid packet format */
} RfProtoResult_t;

/*===========================================================================*/
/*                          Packet Types                                     */
/*===========================================================================*/

typedef enum {
    RF_PKT_TYPE_DATA        = 0x01, /* Application data (ACK required for unicast) */
    RF_PKT_TYPE_ACK         = 0x02, /* Acknowledgment packet */
    RF_PKT_TYPE_HEARTBEAT   = 0x03, /* Keepalive (no ACK) */
    RF_PKT_TYPE_CMD         = 0x04, /* Command packet */
    RF_PKT_TYPE_RESPONSE    = 0x05, /* Command response */
} RfPacketType_t;

/*===========================================================================*/
/*                          Packet Flags                                     */
/*===========================================================================*/

typedef enum {
    RF_FLAG_NONE            = 0x00,
    RF_FLAG_ENCRYPTED       = 0x01, /* Payload is encrypted */
    RF_FLAG_URGENT          = 0x02, /* High priority */
    RF_FLAG_FRAGMENT        = 0x04, /* Fragmented packet (reserved) */
    RF_FLAG_LAST_FRAGMENT   = 0x08, /* Last fragment (reserved) */
} RfPacketFlags_t;

/*===========================================================================*/
/*                          RX Data Structure                                */
/*===========================================================================*/

/**
 * @brief Received data structure (queued to application)
 */
typedef struct {
    uint8_t  srcAddr;                       /* Source address */
    uint8_t  type;                          /* Packet type (RfPacketType_t) */
    uint8_t  data[RF_MAX_USER_DATA];        /* User data (after UUID) */
    uint8_t  dataLen;                       /* User data length */
    int16_t  rssi;                          /* RSSI in dBm */
    int8_t   snr;                           /* SNR in dB */
    uint32_t uuid;                          /* Packet UUID */
} RfRxData_t;

/*===========================================================================*/
/*                          TX Power Levels                                  */
/*===========================================================================*/

typedef enum {
    RF_TX_POWER_LOW     = 10,   /* 10 dBm - Development/testing */
    RF_TX_POWER_14      = 14,   /* 14 dBm - Standard (default) */
    RF_TX_POWER_17      = 17,   /* 17 dBm - Extended range */
    RF_TX_POWER_20      = 20,   /* 20 dBm - Long distance */
    RF_TX_POWER_22      = 22,   /* 22 dBm - Maximum */
} RfTxPower_t;

/*===========================================================================*/
/*                          TX Request Structure                             */
/*===========================================================================*/

/**
 * @brief TX request structure (queued for transmission)
 */
typedef struct {
    uint8_t  dstAddr;                       /* Destination address */
    uint8_t  type;                          /* Packet type (RfPacketType_t) */
    uint8_t  data[RF_MAX_USER_DATA];        /* User data */
    uint8_t  dataLen;                       /* User data length */
    bool     encrypt;                       /* Encrypt payload */
} RfTxRequest_t;

/*===========================================================================*/
/*                          Command Structure                                */
/*===========================================================================*/

#define RF_CMD_PARAMS_MAX   32              /* Max command parameters (for RF_MSG_COMMAND) */

/**
 * @brief Command structure (queued to vTaskCmd)
 */
typedef struct {
    uint8_t  srcAddr;                       /* Source address (for response) */
    uint8_t  cmdId;                         /* Command ID */
    uint8_t  params[RF_CMD_PARAMS_MAX];     /* Command parameters */
    uint8_t  paramsLen;                     /* Parameters length */
} RfCommand_t;

/*===========================================================================*/
/*                          State Machine                                    */
/*===========================================================================*/

/**
 * @brief LoRa task state machine states
 */
typedef enum {
    RF_STATE_IDLE_RX,                       /* Listening for packets */
    RF_STATE_TX,                            /* Transmitting */
    RF_STATE_WAIT_ACK,                      /* Waiting for ACK */
} RfState_t;

#endif /* RF_TYPES_H */
