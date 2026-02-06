/**
 * @file    radio.h
 * @brief   SX1262 (SubGHz) Radio driver for STM32WLE5JC
 *          This driver uses the internal SUBGHZSPI interface
 */

#ifndef __RADIO_H
#define __RADIO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32wlxx_hal.h"
#include <stdint.h>
#include <stdbool.h>

/* Radio operating modes */
typedef enum {
    RADIO_MODE_SLEEP = 0,
    RADIO_MODE_STDBY_RC,
    RADIO_MODE_STDBY_XOSC,
    RADIO_MODE_FS,
    RADIO_MODE_TX,
    RADIO_MODE_RX,
    RADIO_MODE_RX_DC,
    RADIO_MODE_CAD
} RadioMode_t;

/* LoRa spreading factors */
typedef enum {
    LORA_SF5 = 5,
    LORA_SF6 = 6,
    LORA_SF7 = 7,
    LORA_SF8 = 8,
    LORA_SF9 = 9,
    LORA_SF10 = 10,
    LORA_SF11 = 11,
    LORA_SF12 = 12
} LoRaSpreadingFactor_t;

/* LoRa bandwidths */
typedef enum {
    LORA_BW_7   = 0x00,   /* 7.81 kHz */
    LORA_BW_10  = 0x08,   /* 10.42 kHz */
    LORA_BW_15  = 0x01,   /* 15.63 kHz */
    LORA_BW_20  = 0x09,   /* 20.83 kHz */
    LORA_BW_31  = 0x02,   /* 31.25 kHz */
    LORA_BW_41  = 0x0A,   /* 41.67 kHz */
    LORA_BW_62  = 0x03,   /* 62.50 kHz */
    LORA_BW_125 = 0x04,   /* 125 kHz */
    LORA_BW_250 = 0x05,   /* 250 kHz */
    LORA_BW_500 = 0x06    /* 500 kHz */
} LoRaBandwidth_t;

/* LoRa coding rates */
typedef enum {
    LORA_CR_4_5 = 0x01,
    LORA_CR_4_6 = 0x02,
    LORA_CR_4_7 = 0x03,
    LORA_CR_4_8 = 0x04
} LoRaCodingRate_t;

/* Radio configuration structure */
typedef struct {
    uint32_t frequency;               /* RF frequency in Hz */
    int8_t   txPower;                 /* TX power in dBm */
    LoRaSpreadingFactor_t sf;         /* Spreading factor */
    LoRaBandwidth_t bw;               /* Bandwidth */
    LoRaCodingRate_t cr;              /* Coding rate */
    uint16_t preambleLength;          /* Preamble length */
    bool     fixedLength;             /* Fixed length packets */
    uint8_t  payloadLength;           /* Payload length for fixed mode */
    bool     crcEnabled;              /* CRC enabled */
    bool     invertIQ;                /* Invert IQ */
    uint16_t syncWord;                /* LoRa sync word (0x1424=public, 0x1442=private) */
} RadioConfig_t;

/* Radio status */
typedef struct {
    int16_t  rssi;
    int8_t   snr;
    uint8_t  rxLen;
    bool     rxDone;
    bool     txDone;
    bool     timeout;
    bool     crcError;
    uint8_t  lastTxError;  /* Debug: 1=stby, 2=pktParams, 3=buf, 4=setTx */
} RadioStatus_t;

/* Radio functions */
HAL_StatusTypeDef Radio_Init(void);
HAL_StatusTypeDef Radio_DeInit(void);
HAL_StatusTypeDef Radio_SetConfig(RadioConfig_t *config);
HAL_StatusTypeDef Radio_SetFrequency(uint32_t frequency);
HAL_StatusTypeDef Radio_SetTxPower(int8_t power);
HAL_StatusTypeDef Radio_SetModulationParams(LoRaSpreadingFactor_t sf, LoRaBandwidth_t bw, LoRaCodingRate_t cr);
HAL_StatusTypeDef Radio_SetPacketParams(uint16_t preambleLen, bool fixedLen, uint8_t payloadLen, bool crcOn, bool invertIQ);
HAL_StatusTypeDef Radio_SetSyncWord(uint16_t syncWord);

HAL_StatusTypeDef Radio_Send(uint8_t *data, uint8_t len, uint32_t timeout);
HAL_StatusTypeDef Radio_Receive(uint8_t *data, uint8_t *len, uint32_t timeout);
HAL_StatusTypeDef Radio_StartRx(uint32_t timeout);
HAL_StatusTypeDef Radio_SetSleep(void);
HAL_StatusTypeDef Radio_SetStandby(void);

RadioStatus_t Radio_GetStatus(void);
int16_t Radio_GetRssi(void);
int8_t Radio_GetSnr(void);

void Radio_IRQHandler(void);
void Radio_ProcessIRQ(void);

/**
 * @brief  Get received data after RX_DONE IRQ (non-blocking)
 * @param  data Output buffer for received data
 * @param  len  Output: number of bytes received
 * @return HAL_OK on success, HAL_ERROR if no data or CRC error
 * @note   Call this after Radio_ProcessIRQ() reports rxDone=true
 */
HAL_StatusTypeDef Radio_GetRxData(uint8_t *data, uint8_t *len);

#ifdef __cplusplus
}
#endif

#endif /* __RADIO_H */
