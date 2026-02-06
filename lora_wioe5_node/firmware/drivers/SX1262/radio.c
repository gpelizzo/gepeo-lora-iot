/**
 * @file    radio.c
 * @brief   SX1262 (SubGHz) Radio driver implementation for STM32WLE5JC
 */

#include "radio.h"
#include "main.h"
#include "define.h"
#include "debug.h"
#include <string.h>

/* SX1262 Commands */
#define CMD_SET_SLEEP                   0x84
#define CMD_SET_STANDBY                 0x80
#define CMD_SET_FS                      0xC1
#define CMD_SET_TX                      0x83
#define CMD_SET_RX                      0x82
#define CMD_STOP_TIMER_ON_PREAMBLE      0x9F
#define CMD_SET_CAD                     0xC5
#define CMD_SET_TX_CONTINUOUS           0xD1
#define CMD_SET_TX_INFINITE_PREAMBLE    0xD2
#define CMD_SET_REGULATOR_MODE          0x96
#define CMD_CALIBRATE                   0x89
#define CMD_CALIBRATE_IMAGE             0x98
#define CMD_SET_PA_CONFIG               0x95
#define CMD_SET_RX_TX_FALLBACK_MODE     0x93

#define CMD_WRITE_REGISTER              0x0D
#define CMD_READ_REGISTER               0x1D
#define CMD_WRITE_BUFFER                0x0E
#define CMD_READ_BUFFER                 0x1E

#define CMD_SET_DIO_IRQ_PARAMS          0x08
#define CMD_GET_IRQ_STATUS              0x12
#define CMD_CLR_IRQ_STATUS              0x02
#define CMD_SET_DIO2_AS_RF_SWITCH_CTRL  0x9D
#define CMD_SET_DIO3_AS_TCXO_CTRL       0x97

#define CMD_SET_RF_FREQUENCY            0x86
#define CMD_SET_PKT_TYPE                0x8A
#define CMD_GET_PKT_TYPE                0x11
#define CMD_SET_TX_PARAMS               0x8E
#define CMD_SET_MODULATION_PARAMS       0x8B
#define CMD_SET_PACKET_PARAMS           0x8C
#define CMD_SET_CAD_PARAMS              0x88
#define CMD_SET_BUFFER_BASE_ADDRESS     0x8F
#define CMD_SET_LORA_SYMB_NUM_TIMEOUT   0xA0

#define CMD_GET_STATUS                  0xC0
#define CMD_GET_RSSI_INST               0x15
#define CMD_GET_RX_BUFFER_STATUS        0x13
#define CMD_GET_PACKET_STATUS           0x14
#define CMD_GET_DEVICE_ERRORS           0x17
#define CMD_CLR_DEVICE_ERRORS           0x07
#define CMD_GET_STATS                   0x10
#define CMD_RESET_STATS                 0x00

/* Packet types */
#define PACKET_TYPE_GFSK                0x00
#define PACKET_TYPE_LORA                0x01

/* IRQ flags */
#define IRQ_TX_DONE                     (1 << 0)
#define IRQ_RX_DONE                     (1 << 1)
#define IRQ_PREAMBLE_DETECTED           (1 << 2)
#define IRQ_SYNC_WORD_VALID             (1 << 3)
#define IRQ_HEADER_VALID                (1 << 4)
#define IRQ_HEADER_ERROR                (1 << 5)
#define IRQ_CRC_ERROR                   (1 << 6)
#define IRQ_CAD_DONE                    (1 << 7)
#define IRQ_CAD_ACTIVITY_DETECTED       (1 << 8)
#define IRQ_RX_TX_TIMEOUT               (1 << 9)
#define IRQ_ALL                         0x03FF

/* Regulator modes */
#define REGULATOR_LDO                   0x00
#define REGULATOR_DC_DC                 0x01

/* LoRa Sync Word register address */
#define REG_LORA_SYNC_WORD_MSB          0x0740

/* STM32WLE5 specific registers */
#define REG_OCP_CONFIGURATION           0x08E7
#define REG_TX_CLAMP_CONFIG             0x08D8

/* Standby modes */
#define STDBY_RC                        0x00
#define STDBY_XOSC                      0x01

/* Global SUBGHZ handle - needed for HAL IRQ handler */
SUBGHZ_HandleTypeDef hsubghz;

/* Private variables - radioStatus is volatile as modified in IRQ */
static volatile RadioStatus_t radioStatus;
static RadioConfig_t currentConfig;
static uint8_t rxBuffer[256];

/* External flag set by ISR in main.c */
extern volatile uint8_t radioIrqFlag;

/* Private function prototypes */
static HAL_StatusTypeDef Radio_WriteCommand(uint8_t cmd, uint8_t *data, uint16_t len);
static HAL_StatusTypeDef Radio_ReadCommand(uint8_t cmd, uint8_t *data, uint16_t len);
static HAL_StatusTypeDef Radio_WriteRegisters(uint16_t addr, uint8_t *data, uint16_t len);
static HAL_StatusTypeDef Radio_ReadRegisters(uint16_t addr, uint8_t *data, uint16_t len);
static HAL_StatusTypeDef Radio_WriteBuffer(uint8_t offset, uint8_t *data, uint16_t len);
static HAL_StatusTypeDef Radio_ReadBuffer(uint8_t offset, uint8_t *data, uint16_t len);
/* Radio_ProcessIRQ declared in radio.h */

/**
 * @brief  Initialize the radio
 */
HAL_StatusTypeDef Radio_Init(void)
{
    HAL_StatusTypeDef status;
    uint8_t data[8];

    /* Enable SUBGHZ clock and power */
    __HAL_RCC_SUBGHZSPI_CLK_ENABLE();

    /* Enable SUBGHZ radio - wakeup from deep sleep */
    PWR->SUBGHZSPICR = 0;  /* NSS = 0 to enable radio */
    PWR->CR3 |= PWR_CR3_EWRFBUSY;  /* Enable radio busy wakeup */

    /* Wait for radio to power up and exit deep sleep */
    HAL_Delay(50);  /* Increased delay for reliable wakeup */

    /* Initialize SUBGHZ peripheral - zero out handle first */
    memset(&hsubghz, 0, sizeof(hsubghz));
    hsubghz.Init.BaudratePrescaler = SUBGHZSPI_BAUDRATEPRESCALER_8;  /* Slower SPI for reliability */
    status = HAL_SUBGHZ_Init(&hsubghz);
    if (status != HAL_OK) {
        return status;
    }

    /* Reset radio and wait */
    HAL_Delay(10);

    /* Test: Try to read radio status to verify SPI communication */
    uint8_t radioStatTest;
    status = Radio_ReadCommand(CMD_GET_STATUS, &radioStatTest, 1);
    if (status != HAL_OK) {
        /* SPI communication failed - blink LED fast forever */
        while (1) {
            HAL_GPIO_TogglePin(LED_PORT, LED_PIN);
            HAL_Delay(100);
        }
    }

    /* Clear all pending IRQ flags from previous operations */
    data[0] = 0xFF;
    data[1] = 0xFF;
    status = Radio_WriteCommand(CMD_CLR_IRQ_STATUS, data, 2);
    if (status != HAL_OK) {
        return status;
    }

    /* Set standby mode (RC oscillator) for initial setup */
    data[0] = STDBY_RC;
    status = Radio_WriteCommand(CMD_SET_STANDBY, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* Configure TCXO - Wio-E5 uses 1.7V TCXO on DIO3 */
    /* SetDIO3AsTcxoCtrl: voltage=1.7V (0x01), timeout=5ms (0x140 = 320 * 15.625us) */
    data[0] = 0x01;  /* TCXO voltage: 1.7V */
    data[1] = 0x00;  /* Timeout MSB */
    data[2] = 0x01;  /* Timeout */
    data[3] = 0x40;  /* Timeout LSB = 320 * 15.625us = 5ms */
    status = Radio_WriteCommand(CMD_SET_DIO3_AS_TCXO_CTRL, data, 4);
    if (status != HAL_OK) {
        return status;
    }

    /* Set standby mode with XOSC (TCXO) to start TCXO */
    data[0] = STDBY_XOSC;
    status = Radio_WriteCommand(CMD_SET_STANDBY, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* Wait for TCXO to stabilize */
    HAL_Delay(10);

    /* Calibrate all blocks after TCXO is stable */
    data[0] = 0x7F;  /* Calibrate all: RC64k, RC13M, PLL, ADC, Image, PLL_TX */
    status = Radio_WriteCommand(CMD_CALIBRATE, data, 1);
    if (status != HAL_OK) {
        return status;
    }
    HAL_Delay(10);

    /* Set regulator mode to DC-DC for better efficiency */
    data[0] = REGULATOR_DC_DC;
    status = Radio_WriteCommand(CMD_SET_REGULATOR_MODE, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* STM32WLE5 specific: Configure OCP to maximum current (140mA) */
    data[0] = 0x38;  /* OCP = 140mA for STM32WLE5 */
    status = Radio_WriteRegisters(REG_OCP_CONFIGURATION, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* STM32WLE5 specific: Enable TX clamp for proper PA operation */
    data[0] = 0x1E;  /* Enable TX clamp */
    status = Radio_WriteRegisters(REG_TX_CLAMP_CONFIG, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* Set DIO2 as RF switch control */
    data[0] = 0x01;  /* Enable */
    status = Radio_WriteCommand(CMD_SET_DIO2_AS_RF_SWITCH_CTRL, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* Set RX/TX fallback mode to STDBY_XOSC to keep TCXO active */
    data[0] = STDBY_XOSC;  /* Fallback to Standby XOSC mode */
    status = Radio_WriteCommand(CMD_SET_RX_TX_FALLBACK_MODE, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* Calibrate image for 868 MHz (or 915 MHz) */
    data[0] = 0xD7;  /* 863-870 MHz: 0xD7, 0xDB */
    data[1] = 0xDB;  /* 902-928 MHz: 0xE1, 0xE9 */
    status = Radio_WriteCommand(CMD_CALIBRATE_IMAGE, data, 2);
    if (status != HAL_OK) {
        return status;
    }

    /* Set packet type to LoRa */
    data[0] = PACKET_TYPE_LORA;
    status = Radio_WriteCommand(CMD_SET_PKT_TYPE, data, 1);
    if (status != HAL_OK) {
        return status;
    }

    /* Set buffer base addresses */
    data[0] = 0x00;  /* TX base address */
    data[1] = 0x00;  /* RX base address */
    status = Radio_WriteCommand(CMD_SET_BUFFER_BASE_ADDRESS, data, 2);
    if (status != HAL_OK) {
        return status;
    }

    /* Configure IRQs - MINIMAL set to avoid spurious interrupts */
    uint16_t irqMask = IRQ_TX_DONE | IRQ_RX_DONE | IRQ_RX_TX_TIMEOUT | IRQ_CRC_ERROR;
    data[0] = (uint8_t)((irqMask >> 8) & 0xFF);
    data[1] = (uint8_t)(irqMask & 0xFF);
    data[2] = (uint8_t)((irqMask >> 8) & 0xFF);  /* DIO1 mask */
    data[3] = (uint8_t)(irqMask & 0xFF);
    data[4] = 0x00;  /* DIO2 mask */
    data[5] = 0x00;
    data[6] = 0x00;  /* DIO3 mask */
    data[7] = 0x00;
    status = Radio_WriteCommand(CMD_SET_DIO_IRQ_PARAMS, data, 8);
    if (status != HAL_OK) {
        return status;
    }

    /* Set default configuration */
    currentConfig.frequency = 868000000;
    currentConfig.txPower = 14;
    currentConfig.sf = LORA_SF7;
    currentConfig.bw = LORA_BW_125;
    currentConfig.cr = LORA_CR_4_5;
    currentConfig.preambleLength = 8;
    currentConfig.fixedLength = false;
    currentConfig.payloadLength = 255;
    currentConfig.crcEnabled = true;
    currentConfig.invertIQ = false;
    currentConfig.syncWord = 0x1442;

    status = Radio_SetConfig(&currentConfig);

    /* Clear status */
    memset(&radioStatus, 0, sizeof(radioStatus));

    return status;
}

/**
 * @brief  Deinitialize the radio
 */
HAL_StatusTypeDef Radio_DeInit(void)
{
    Radio_SetSleep();
    return HAL_SUBGHZ_DeInit(&hsubghz);
}

/**
 * @brief  Set radio configuration
 */
HAL_StatusTypeDef Radio_SetConfig(RadioConfig_t *config)
{
    HAL_StatusTypeDef status;

    memcpy(&currentConfig, config, sizeof(RadioConfig_t));

    status = Radio_SetFrequency(config->frequency);
    if (status != HAL_OK) return status;

    status = Radio_SetTxPower(config->txPower);
    if (status != HAL_OK) return status;

    status = Radio_SetModulationParams(config->sf, config->bw, config->cr);
    if (status != HAL_OK) return status;

    status = Radio_SetPacketParams(config->preambleLength, config->fixedLength,
                                   config->payloadLength, config->crcEnabled, config->invertIQ);
    if (status != HAL_OK) return status;

    status = Radio_SetSyncWord(config->syncWord);

    return status;
}

/**
 * @brief  Set RF frequency
 *         Formula: freqReg = frequency * 2^25 / 32000000
 *         For 868 MHz: freqReg = 868000000 * 33554432 / 32000000 = 910163968 = 0x364CCCCC
 */
HAL_StatusTypeDef Radio_SetFrequency(uint32_t frequency)
{
    uint8_t data[4];

    /* Correct formula: freqReg = frequency * 2^25 / XTAL_FREQ */
    uint32_t freqReg = (uint32_t)(((uint64_t)frequency << 25) / 32000000UL);

    data[0] = (uint8_t)((freqReg >> 24) & 0xFF);
    data[1] = (uint8_t)((freqReg >> 16) & 0xFF);
    data[2] = (uint8_t)((freqReg >> 8) & 0xFF);
    data[3] = (uint8_t)(freqReg & 0xFF);

    currentConfig.frequency = frequency;
    return Radio_WriteCommand(CMD_SET_RF_FREQUENCY, data, 4);
}

/**
 * @brief  Set TX power
 */
HAL_StatusTypeDef Radio_SetTxPower(int8_t power)
{
    HAL_StatusTypeDef status;
    uint8_t data[4];

    /* Clamp power to valid range (-9 to +22 dBm) */
    if (power > 22) power = 22;
    if (power < -9) power = -9;

    /* Set PA config for high power (HP PA) */
    data[0] = 0x04;  /* paDutyCycle */
    data[1] = 0x07;  /* hpMax */
    data[2] = 0x00;  /* deviceSel: 0 = SX1262 (HP) */
    data[3] = 0x01;  /* paLut: reserved, always 1 */
    status = Radio_WriteCommand(CMD_SET_PA_CONFIG, data, 4);
    if (status != HAL_OK) return status;

    /* Set TX params */
    data[0] = (uint8_t)power;
    data[1] = 0x04;  /* rampTime: 200us */
    status = Radio_WriteCommand(CMD_SET_TX_PARAMS, data, 2);

    currentConfig.txPower = power;
    return status;
}

/**
 * @brief  Set modulation parameters for LoRa
 */
HAL_StatusTypeDef Radio_SetModulationParams(LoRaSpreadingFactor_t sf, LoRaBandwidth_t bw, LoRaCodingRate_t cr)
{
    uint8_t data[4];

    /* Low data rate optimization for SF11 and SF12 with BW125 */
    uint8_t ldro = ((sf == LORA_SF11 || sf == LORA_SF12) && bw == LORA_BW_125) ? 0x01 : 0x00;

    data[0] = (uint8_t)sf;
    data[1] = (uint8_t)bw;
    data[2] = (uint8_t)cr;
    data[3] = ldro;

    currentConfig.sf = sf;
    currentConfig.bw = bw;
    currentConfig.cr = cr;

    return Radio_WriteCommand(CMD_SET_MODULATION_PARAMS, data, 4);
}

/**
 * @brief  Set packet parameters for LoRa
 */
HAL_StatusTypeDef Radio_SetPacketParams(uint16_t preambleLen, bool fixedLen, uint8_t payloadLen, bool crcOn, bool invertIQ)
{
    uint8_t data[6];

    data[0] = (uint8_t)((preambleLen >> 8) & 0xFF);
    data[1] = (uint8_t)(preambleLen & 0xFF);
    data[2] = fixedLen ? 0x01 : 0x00;
    data[3] = payloadLen;
    data[4] = crcOn ? 0x01 : 0x00;
    data[5] = invertIQ ? 0x01 : 0x00;

    currentConfig.preambleLength = preambleLen;
    currentConfig.fixedLength = fixedLen;
    currentConfig.payloadLength = payloadLen;
    currentConfig.crcEnabled = crcOn;
    currentConfig.invertIQ = invertIQ;

    return Radio_WriteCommand(CMD_SET_PACKET_PARAMS, data, 6);
}

/**
 * @brief  Set LoRa sync word
 *         0x1424 = public network (LoRaWAN)
 *         0x1442 = private network
 */
HAL_StatusTypeDef Radio_SetSyncWord(uint16_t syncWord)
{
    uint8_t data[2];

    data[0] = (uint8_t)((syncWord >> 8) & 0xFF);
    data[1] = (uint8_t)(syncWord & 0xFF);

    currentConfig.syncWord = syncWord;
    return Radio_WriteRegisters(REG_LORA_SYNC_WORD_MSB, data, 2);
}

/**
 * @brief  Send data (blocking - waits for TX_DONE)
 */
HAL_StatusTypeDef Radio_Send(uint8_t *data, uint8_t len, uint32_t timeout)
{
    HAL_StatusTypeDef status;
    uint8_t cmd[3];
    uint8_t irqStatus[2];
    uint16_t irq;
    uint32_t startTick = HAL_GetTick();

    /* Disable radio NVIC to prevent LoRa task from preempting and clearing IRQ */
    NVIC->ICER[1] = (1UL << 18);

    /* Put radio in standby first (required if in RX mode) */
    status = Radio_SetStandby();
    if (status != HAL_OK) {
        radioStatus.lastTxError = 1;  /* standby fail */
        NVIC->ISER[1] = (1UL << 18);  /* Re-enable before return */
        return status;
    }

    /* Clear status */
    radioStatus.txDone = false;
    radioStatus.timeout = false;

    /* Update payload length */
    status = Radio_SetPacketParams(currentConfig.preambleLength, currentConfig.fixedLength,
                                   len, currentConfig.crcEnabled, currentConfig.invertIQ);
    if (status != HAL_OK) {
        radioStatus.lastTxError = 2;  /* pkt params fail */
        NVIC->ISER[1] = (1UL << 18);
        return status;
    }

    /* Write data to buffer */
    status = Radio_WriteBuffer(0x00, data, len);
    if (status != HAL_OK) {
        radioStatus.lastTxError = 3;  /* buffer fail */
        NVIC->ISER[1] = (1UL << 18);
        return status;
    }

    /* Clear IRQ flags before TX */
    uint8_t clrIrq[2] = {0xFF, 0xFF};
    Radio_WriteCommand(CMD_CLR_IRQ_STATUS, clrIrq, 2);

    /* Set TX mode with timeout */
    uint32_t timeoutVal = timeout * 64;  /* Convert ms to 15.625us units */
    cmd[0] = (uint8_t)((timeoutVal >> 16) & 0xFF);
    cmd[1] = (uint8_t)((timeoutVal >> 8) & 0xFF);
    cmd[2] = (uint8_t)(timeoutVal & 0xFF);

    status = Radio_WriteCommand(CMD_SET_TX, cmd, 3);
    if (status != HAL_OK) {
        radioStatus.lastTxError = 4;  /* set TX fail */
        NVIC->ISER[1] = (1UL << 18);
        return status;
    }

    radioStatus.lastTxError = 0;  /* No error so far */

    /* Poll for TX_DONE or timeout */
    while (1) {
        HAL_Delay(1);

        Radio_ReadCommand(CMD_GET_IRQ_STATUS, irqStatus, 2);
        irq = ((uint16_t)irqStatus[0] << 8) | irqStatus[1];

        if (irq & IRQ_TX_DONE) {
            Radio_WriteCommand(CMD_CLR_IRQ_STATUS, irqStatus, 2);
            radioStatus.txDone = true;
            Radio_SetStandby();
            NVIC->ISER[1] = (1UL << 18);  /* Re-enable radio IRQ */
            return HAL_OK;
        }

        if (irq & IRQ_RX_TX_TIMEOUT) {
            Radio_WriteCommand(CMD_CLR_IRQ_STATUS, irqStatus, 2);
            radioStatus.timeout = true;
            Radio_SetStandby();
            NVIC->ISER[1] = (1UL << 18);  /* Re-enable radio IRQ */
            return HAL_TIMEOUT;
        }

        /* Software timeout */
        if ((HAL_GetTick() - startTick) > timeout) {
            Radio_SetStandby();
            NVIC->ISER[1] = (1UL << 18);  /* Re-enable radio IRQ */
            return HAL_TIMEOUT;
        }
    }
}

/**
 * @brief  Start RX mode
 */
HAL_StatusTypeDef Radio_StartRx(uint32_t timeout)
{
    uint8_t cmd[3];
    HAL_StatusTypeDef status;

    /* Clear status */
    radioStatus.rxDone = false;
    radioStatus.timeout = false;
    radioStatus.crcError = false;

    /* Clear radio IRQ flags to prevent retriggering from old data */
    uint8_t clrIrq[2] = {0xFF, 0xFF};
    Radio_WriteCommand(CMD_CLR_IRQ_STATUS, clrIrq, 2);

    /* Timeout: 0xFFFFFF = continuous, 0x000000 = single */
    /* Timeout in 15.625us steps: 1ms = 64 steps */
    uint32_t timeoutVal;
    if (timeout == 0) {
        timeoutVal = 0xFFFFFF;  /* Continuous RX */
    } else {
        timeoutVal = timeout * 64;  /* Convert ms to 15.625us units */
    }

    cmd[0] = (uint8_t)((timeoutVal >> 16) & 0xFF);
    cmd[1] = (uint8_t)((timeoutVal >> 8) & 0xFF);
    cmd[2] = (uint8_t)(timeoutVal & 0xFF);

    status = Radio_WriteCommand(CMD_SET_RX, cmd, 3);
    return status;
}

/**
 * @brief  Receive data using IRQ-based detection
 *         Radio timeout is handled internally by SX1262
 */
HAL_StatusTypeDef Radio_Receive(uint8_t *data, uint8_t *len, uint32_t timeout)
{
    HAL_StatusTypeDef status;
    uint8_t rxStatusBuf[2];
    uint8_t rxLen, rxOffset;
    uint32_t startTick = HAL_GetTick();
    uint32_t loopCount = 0;

    *len = 0;

    /* Clear status flags */
    radioStatus.rxDone = false;
    radioStatus.timeout = false;
    radioStatus.crcError = false;

    /* IRQ 50 is correct (CMSIS SUBGHZ_Radio_IRQn) - startup vector table fixed */
    extern volatile uint32_t irqCount;
    uint32_t nvicBit = (1UL << (SUBGHZ_Radio_IRQn - 32));  /* IRQ 50 = bit 18 */

    /* Start RX mode - radio will handle timeout internally */
    status = Radio_StartRx(timeout);
    if (status != HAL_OK) {
        return status;
    }

    /* Clear any pending radio IRQs BEFORE enabling NVIC */
    uint8_t clrIrq[2] = {0xFF, 0xFF};
    Radio_WriteCommand(CMD_CLR_IRQ_STATUS, clrIrq, 2);

    /* Verify IRQs were cleared by reading back */
    uint8_t irqCheck[2];
    Radio_ReadCommand(CMD_GET_IRQ_STATUS, irqCheck, 2);
    uint16_t irqVal = ((uint16_t)irqCheck[0] << 8) | irqCheck[1];

    /* If IRQs still pending, try clearing again */
    if (irqVal != 0) {
        Radio_WriteCommand(CMD_CLR_IRQ_STATUS, clrIrq, 2);
    }

    /* Clear EXTI pending and wait a bit */
    EXTI->PR2 = (1UL << 12);
    radioIrqFlag = 0;

    /* Small delay to let things settle */
    for (volatile int i = 0; i < 1000; i++);

    /* Check if EXTI got set again (IRQ line still high?) */
    uint32_t extiPending = (EXTI->PR2 >> 12) & 1;
    if (extiPending) {
        /* Line is still high - clear again */
        EXTI->PR2 = (1UL << 12);
    }

    /* RX loop - IRQ based with NVIC */
    radioIrqFlag = 0;
    loopCount = 0;

    /* Enable NVIC now - after clearing IRQs */
    NVIC->ISER[1] = nvicBit;

    /* Wait for IRQ flag or timeout */
    while (1) {
        loopCount++;

        /* Check if ISR set the flag */
        if (radioIrqFlag) {
            radioIrqFlag = 0;

            /* Read and process radio IRQ status */
            uint8_t irqBuf[2];
            Radio_ReadCommand(CMD_GET_IRQ_STATUS, irqBuf, 2);
            uint16_t irqVal = ((uint16_t)irqBuf[0] << 8) | irqBuf[1];

            /* Clear radio IRQs */
            uint8_t clr[2] = {0xFF, 0xFF};
            Radio_WriteCommand(CMD_CLR_IRQ_STATUS, clr, 2);

            /* Re-enable NVIC for next IRQ */
            EXTI->PR2 = (1UL << 12);
            NVIC->ISER[1] = nvicBit;

            if (irqVal & IRQ_RX_DONE) {
                goto rx_done_label;
            }

            if (irqVal & IRQ_RX_TX_TIMEOUT) {
                Radio_SetStandby();
                return HAL_TIMEOUT;
            }
        }

        /* Busy wait ~10ms */
        for (volatile uint32_t d = 0; d < 10000; d++);

        /* Software timeout fallback */
        if (loopCount > timeout * 10) {
            NVIC->ICER[1] = nvicBit;
            Radio_SetStandby();
            return HAL_TIMEOUT;
        }
    }

rx_done_label:

    /* RX_DONE - read packet status (RSSI/SNR) first */
    {
        uint8_t pktStatus[3];
        Radio_ReadCommand(CMD_GET_PACKET_STATUS, pktStatus, 3);
        radioStatus.rssi = -(pktStatus[0] / 2);
        radioStatus.snr = (int8_t)pktStatus[1] / 4;
        radioStatus.rxDone = true;
    }

    /* Read buffer status */
    status = Radio_ReadCommand(CMD_GET_RX_BUFFER_STATUS, rxStatusBuf, 2);
    if (status != HAL_OK) {
        Radio_SetStandby();
        return status;
    }

    rxLen = rxStatusBuf[0];
    rxOffset = rxStatusBuf[1];

    /* Read data from buffer */
    status = Radio_ReadBuffer(rxOffset, data, rxLen);
    *len = rxLen;

    Radio_SetStandby();
    return status;
}

/**
 * @brief  Set sleep mode
 */
HAL_StatusTypeDef Radio_SetSleep(void)
{
    uint8_t data[1] = {0x04};  /* Warm start, RTC timeout disabled */
    return Radio_WriteCommand(CMD_SET_SLEEP, data, 1);
}

/**
 * @brief  Set standby mode
 */
HAL_StatusTypeDef Radio_SetStandby(void)
{
    uint8_t data[1] = {STDBY_XOSC};  /* Use XOSC (TCXO) instead of RC for frequency stability */
    return Radio_WriteCommand(CMD_SET_STANDBY, data, 1);
}

/**
 * @brief  Get radio status
 */
RadioStatus_t Radio_GetStatus(void)
{
    return radioStatus;
}

/**
 * @brief  Get instantaneous RSSI
 */
int16_t Radio_GetRssi(void)
{
    uint8_t rssiRaw;
    Radio_ReadCommand(CMD_GET_RSSI_INST, &rssiRaw, 1);
    return -(rssiRaw / 2);
}

/**
 * @brief  Get SNR from last packet
 */
int8_t Radio_GetSnr(void)
{
    return radioStatus.snr;
}

/**
 * @brief  Radio IRQ handler - call from SUBGHZ_Radio_IRQHandler
 *         NOTE: This function is no longer used - ISR sets radioIrqFlag directly
 */
void Radio_IRQHandler(void)
{
    /* ISR now handles everything directly - this is kept for API compatibility */
    radioIrqFlag = 1;
}

/**
 * @brief  Process radio IRQ - reads and clears IRQ status
 */
void Radio_ProcessIRQ(void)
{
    uint8_t irqStatus[2];
    uint16_t irq;

    /* Get IRQ status */
    if (Radio_ReadCommand(CMD_GET_IRQ_STATUS, irqStatus, 2) != HAL_OK) {
        return;
    }

    irq = ((uint16_t)irqStatus[0] << 8) | irqStatus[1];

    /* Clear IRQs immediately */
    Radio_WriteCommand(CMD_CLR_IRQ_STATUS, irqStatus, 2);

    if (irq & IRQ_TX_DONE) {
        radioStatus.txDone = true;
    }

    if (irq & IRQ_RX_DONE) {
        radioStatus.rxDone = true;

        /* Get packet status (RSSI, SNR) */
        uint8_t pktStatus[3];
        Radio_ReadCommand(CMD_GET_PACKET_STATUS, pktStatus, 3);
        radioStatus.rssi = -(pktStatus[0] / 2);
        radioStatus.snr = (int8_t)pktStatus[1] / 4;
    }

    if (irq & IRQ_RX_TX_TIMEOUT) {
        radioStatus.timeout = true;
    }

    if (irq & IRQ_CRC_ERROR) {
        radioStatus.crcError = true;
    }
}

/**
 * @brief  Get received data after RX_DONE IRQ (non-blocking)
 */
HAL_StatusTypeDef Radio_GetRxData(uint8_t *data, uint8_t *len)
{
    HAL_StatusTypeDef status;
    uint8_t rxStatusBuf[2];
    uint8_t rxLen, rxOffset;

    *len = 0;

    /* Check if we have valid RX data */
    if (!radioStatus.rxDone) {
        return HAL_ERROR;
    }

    /* Check for CRC error */
    if (radioStatus.crcError) {
        radioStatus.rxDone = false;
        radioStatus.crcError = false;
        return HAL_ERROR;
    }

    /* Read buffer status */
    status = Radio_ReadCommand(CMD_GET_RX_BUFFER_STATUS, rxStatusBuf, 2);
    if (status != HAL_OK) {
        return status;
    }

    rxLen = rxStatusBuf[0];
    rxOffset = rxStatusBuf[1];

    /* Read data from buffer */
    status = Radio_ReadBuffer(rxOffset, data, rxLen);
    if (status == HAL_OK) {
        *len = rxLen;
        radioStatus.rxLen = rxLen;
    }

    /* Clear rxDone flag */
    radioStatus.rxDone = false;

    return status;
}

/* Private functions */

/* Critical section macros - direct NVIC register access for safety */
/* IRQ 50 = bit 18 in ISER[1]/ICER[1] (startup vector table now correct) */
#define SUBGHZ_NVIC_BIT  (1UL << (SUBGHZ_Radio_IRQn - 32))
static uint32_t nvicWasEnabled = 0;
#define RADIO_CRITICAL_SECTION_BEGIN()  do { \
    nvicWasEnabled = (NVIC->ISER[1] & SUBGHZ_NVIC_BIT); \
    if (nvicWasEnabled) NVIC->ICER[1] = SUBGHZ_NVIC_BIT; \
} while(0)
#define RADIO_CRITICAL_SECTION_END()    do { \
    if (nvicWasEnabled) NVIC->ISER[1] = SUBGHZ_NVIC_BIT; \
} while(0)

static HAL_StatusTypeDef Radio_WriteCommand(uint8_t cmd, uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    RADIO_CRITICAL_SECTION_BEGIN();
    status = HAL_SUBGHZ_ExecSetCmd(&hsubghz, cmd, data, len);
    RADIO_CRITICAL_SECTION_END();
    return status;
}

static HAL_StatusTypeDef Radio_ReadCommand(uint8_t cmd, uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    RADIO_CRITICAL_SECTION_BEGIN();
    status = HAL_SUBGHZ_ExecGetCmd(&hsubghz, cmd, data, len);
    RADIO_CRITICAL_SECTION_END();
    return status;
}

static HAL_StatusTypeDef Radio_WriteRegisters(uint16_t addr, uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    RADIO_CRITICAL_SECTION_BEGIN();
    status = HAL_SUBGHZ_WriteRegisters(&hsubghz, addr, data, len);
    RADIO_CRITICAL_SECTION_END();
    return status;
}

static HAL_StatusTypeDef Radio_ReadRegisters(uint16_t addr, uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    RADIO_CRITICAL_SECTION_BEGIN();
    status = HAL_SUBGHZ_ReadRegisters(&hsubghz, addr, data, len);
    RADIO_CRITICAL_SECTION_END();
    return status;
}

static HAL_StatusTypeDef Radio_WriteBuffer(uint8_t offset, uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    RADIO_CRITICAL_SECTION_BEGIN();
    status = HAL_SUBGHZ_WriteBuffer(&hsubghz, offset, data, len);
    RADIO_CRITICAL_SECTION_END();
    return status;
}

static HAL_StatusTypeDef Radio_ReadBuffer(uint8_t offset, uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    RADIO_CRITICAL_SECTION_BEGIN();
    status = HAL_SUBGHZ_ReadBuffer(&hsubghz, offset, data, len);
    RADIO_CRITICAL_SECTION_END();
    return status;
}

/*============================================================================
 * HAL Callbacks - Called by HAL_SUBGHZ_IRQHandler
 * NOTE: NO UART/slow ops in IRQ context!
 *===========================================================================*/

void HAL_SUBGHZ_TxCpltCallback(SUBGHZ_HandleTypeDef *hsubghz)
{
    (void)hsubghz;
    radioStatus.txDone = true;
}

void HAL_SUBGHZ_RxCpltCallback(SUBGHZ_HandleTypeDef *hsubghz)
{
    (void)hsubghz;
    radioStatus.rxDone = true;
}

void HAL_SUBGHZ_CRCErrorCallback(SUBGHZ_HandleTypeDef *hsubghz)
{
    (void)hsubghz;
    radioStatus.crcError = true;
}

void HAL_SUBGHZ_RxTxTimeoutCallback(SUBGHZ_HandleTypeDef *hsubghz)
{
    (void)hsubghz;
    radioStatus.timeout = true;
}

void HAL_SUBGHZ_PreambleDetectedCallback(SUBGHZ_HandleTypeDef *hsubghz)
{
    (void)hsubghz;
    /* Preamble detected - just set flag if needed */
}

void HAL_SUBGHZ_SyncWordValidCallback(SUBGHZ_HandleTypeDef *hsubghz)
{
    (void)hsubghz;
    /* Sync word valid */
}

void HAL_SUBGHZ_HeaderValidCallback(SUBGHZ_HandleTypeDef *hsubghz)
{
    (void)hsubghz;
    /* Header valid */
}
