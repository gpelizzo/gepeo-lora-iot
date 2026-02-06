/**
 * @file    rf_config.h
 * @brief   RF Protocol configuration - addresses, PSK, timeouts
 * @note    Settings will be implemented later for hardware_type=1 compatibility
 */

#ifndef RF_CONFIG_H
#define RF_CONFIG_H

#include <stdint.h>
#include "settings_defaults.h"

/*===========================================================================*/
/*                          Network Addresses                                */
/*===========================================================================*/

#define RF_ADDR_BROADCAST   0x00                    /* Broadcast (no ACK) */
#define RF_ADDR_GATEWAY     DEFAULT_RF_GATEWAY_ADDR /* Gateway address */
#define RF_ADDR_NODE        DEFAULT_RF_ADDRESS      /* This device address */

/*===========================================================================*/
/*                          Protocol Parameters                              */
/*===========================================================================*/

#define RF_PROTOCOL_VERSION     0x22    /* v2.2 */
#define RF_PACKET_MAGIC         0xAA    /* Sync byte */

#define RF_PROTO_MAX_PAYLOAD    51      /* Max protocol payload (header excluded) */
#define RF_UUID_SIZE            4       /* UUID size in bytes */
#define RF_MAX_USER_DATA        (RF_PROTO_MAX_PAYLOAD - RF_UUID_SIZE)  /* 47 bytes */

#define RF_HEADER_SIZE          12      /* Packet header size (v2.2: +2 for 32-bit seq) */

/*===========================================================================*/
/*                          Anti-Replay Protection                           */
/*===========================================================================*/

#define RF_REPLAY_WINDOW_SIZE   64      /* Track last 64 seq numbers per source */
#define RF_MAX_TRACKED_SOURCES  8       /* Max sources to track */
#define RF_SEQ_MAX_JUMP         1000    /* Max acceptable sequence jump forward */

/*===========================================================================*/
/*                          Timing Parameters                                */
/*===========================================================================*/

#define RF_ACK_TIMEOUT_MS       2000    /* ACK timeout in ms */
#define RF_MAX_RETRIES          3       /* Max TX retries */
#define RF_TX_MUTEX_TIMEOUT_MS  5000    /* TX mutex timeout */

/*===========================================================================*/
/*                          Security                                         */
/*===========================================================================*/

/*
 * AES-128 Pre-Shared Key (PSK) is stored in flash via CSettings.
 * Use CSettings::getInstance().getPsk() to access it.
 * Default value defined in settings_defaults.h
 */

/*===========================================================================*/
/*                          Session                                          */
/*===========================================================================*/

/* Session ID: generated at boot (random, non-zero) for anti-replay */
/* Sequence number: 32-bit, starts random (v2.2) */

#endif /* RF_CONFIG_H */
