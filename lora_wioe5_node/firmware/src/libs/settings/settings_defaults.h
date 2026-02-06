/**
 * @file    settings_defaults.h
 * @brief   Default settings values and constants
 * @note    Compatible with LORA_WIFI_Bridge HARDWARE_TYPE=1
 */

#ifndef SETTINGS_DEFAULTS_H
#define SETTINGS_DEFAULTS_H

/*===========================================================================*/
/*                          Settings Constants                               */
/*===========================================================================*/

#define SETTINGS_MAGIC          0x53455454  /* "SETT" - same as Bridge */
#define SETTINGS_VERSION        6           /* Structure version */

/*===========================================================================*/
/*                          Field Sizes                                      */
/*===========================================================================*/

#define DEVICE_NAME_MAX_LEN     64

/*===========================================================================*/
/*                          Default Values                                   */
/*===========================================================================*/

#define DEFAULT_DEVICE_ID       1
#define DEFAULT_DEVICE_NAME     "WioE5-Node"

/* RF Settings */
#define DEFAULT_RF_ADDRESS      0x02        /* This node address */
#define DEFAULT_RF_GATEWAY_ADDR 0x08        /* Gateway address */
#define DEFAULT_RF_TX_POWER     1           /* Level 1 = 14 dBm */

/* Default PSK - PLACEHOLDER, MUST BE CHANGED before deployment!
 * Use config mode SET command: SET {"psk":"YOUR_32_HEX_CHARS"}
 * All devices in the same network must share the same PSK */
#define DEFAULT_PSK_KEY { \
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, \
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F  \
}

/*===========================================================================*/
/*                          Flash Settings                                   */
/*===========================================================================*/

/* Settings stored in last flash page (2KB) */
#define SETTINGS_FLASH_PAGE     127         /* Last page of 256KB flash */
#define SETTINGS_FLASH_ADDR     0x0803F800  /* 0x08000000 + 127*2048 */
#define SETTINGS_FLASH_SIZE     2048        /* Page size */

#endif /* SETTINGS_DEFAULTS_H */
