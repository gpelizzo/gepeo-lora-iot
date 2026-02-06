# Wio-E5 Node - Pin Configuration

## Module Used
- **Module:** Seeed Wio-E5 (STM32WLE5JC)
- **Package:** 28-pin SMT (12mm x 12mm)
- **Datasheet:** [Wio-E5 Datasheet](https://files.seeedstudio.com/products/317990687/res/LoRa-E5%20module%20datasheet_V1.1.pdf)

## Complete Pin Table

| Module Pin | GPIO | Function | Type | AF | Notes |
|------------|------|----------|------|-----|-------|
| 1 | VCC | Power | Power | - | 3.3V |
| 2 | GND | Ground | Power | - | |
| 3 | PA13 | SWDIO | Debug | AF0 | SWD Programming |
| 4 | PA14 | SWCLK | Debug | AF0 | SWD Programming |
| 5 | PB15 | IP5306_D2 | Input | - | Battery 25% threshold |
| 6 | PA15 | Buzzer PWM | Output | AF1 | TIM2_CH1 |
| 7 | PB4 | LED | Output | - | Simple status LED |
| 8 | PB3 | SK9822_CLK | Output | AF5 | SPI1_SCK (DotStar) |
| 9 | PB7 | UART RX | Input | AF7 | USART1_RX (debug) |
| 10 | PB6 | UART TX | Output | AF7 | USART1_TX (debug) |
| 11 | PB5 | SK9822_SDI | Output | AF5 | SPI1_MOSI (DotStar) |
| 12 | PC1 | EXT_INPUT_2 | Input | - | External dry contact |
| 13 | PC0 | EXT_INPUT_1 | Input | - | External dry contact |
| 14 | GND | Ground | Power | - | |
| 15 | RFIO | RF Antenna | RF | - | LoRa antenna |
| 16 | GND | Ground | Power | - | |
| 17 | RST | Reset | Input | - | NRST |
| 18 | PA3 | Config Button | Input | - | Internal pull-up |
| 19 | PA2 | USB_Connected | Input | - | USB power detection |
| 20 | PB10 | Relay RESET | Output | - | Bistable relay |
| 21 | PA9 | I2C1_SCL | I/O | AF4 | HTU21D |
| 22 | GND | Ground | Power | - | |
| 23 | PA0 | POWER_DOWN | Output | - | N-FET power off |
| 24 | PB13 | IP5306_D1 | Input | - | Battery 3% threshold |
| 25 | PB9 | Relay SET | Output | - | Bistable relay |
| 26 | PB14 | EXT_ANALOG | Input | - | ADC_IN1 (0-3.3V) |
| 27 | PA10 | I2C1_SDA | I/O | AF4 | HTU21D |
| 28 | PB0 | - | - | - | **UNAVAILABLE** (TCXO) |

## Summary by Function

### Communication
| Function | Pins | Peripheral |
|----------|------|------------|
| Debug UART | PB6 (TX), PB7 (RX) | USART1 @ 115200 baud |
| I2C (HTU21D) | PA9 (SCL), PA10 (SDA) | I2C1 @ 400kHz |
| SPI (SK9822) | PB3 (SCK), PB5 (MOSI) | SPI1 |
| LoRa | Internal | SubGHz radio |
| SWD Debug | PA13 (SWDIO), PA14 (SWCLK) | - |

### Outputs
| Function | Pin | Type |
|----------|-----|------|
| Status LED | PB4 | GPIO Output |
| RGB LED (SK9822) | PB3, PB5 | SPI1 |
| Buzzer | PA15 | PWM (TIM2_CH1) |
| Relay SET | PB9 | GPIO Output |
| Relay RESET | PB10 | GPIO Output |
| Power OFF | PA0 | GPIO Output (N-FET) |

### Inputs
| Function | Pin | Type |
|----------|-----|------|
| Config Button | PA3 | GPIO Input (pull-up) |
| USB Connected | PA2 | GPIO Input |
| IP5306 LED D1 | PB13 | GPIO Input (3% threshold) |
| IP5306 LED D2 | PB15 | GPIO Input (25% threshold) |
| External Input 1 | PC0 | GPIO Input (pull-up) |
| External Input 2 | PC1 | GPIO Input (pull-up) |
| External Analog | PB14 | ADC_IN1 (0-3.3V) |

## Alternate Functions Used

| AF | Function | Pins |
|----|----------|------|
| AF0 | SWD | PA13, PA14 |
| AF1 | TIM2 | PA15 (TIM2_CH1) |
| AF4 | I2C1 | PA9 (SCL), PA10 (SDA) |
| AF5 | SPI1 | PB3 (SCK), PB5 (MOSI) |
| AF7 | USART1 | PB6 (TX), PB7 (RX) |

## Battery Management (IP5306)

### Battery Level Indication
| LED | Pin | Threshold | Firmware Action |
|-----|-----|-----------|-----------------|
| D2 | PB15 | < 25% | Send "battery_low" alert |
| D1 | PB13 | < 3% | Clean shutdown (TX risky) |

### Detection Logic
```c
// Battery OK (> 25%)
if (PB15 == HIGH && PB13 == HIGH) -> battery_ok

// Battery low (< 25%) - Send LoRa alert
if (PB15 == LOW && PB13 == HIGH) -> battery_low

// Battery critical (< 3%) - Do not transmit, shutdown
if (PB13 == BLINKING) -> battery_critical
```

## External Inputs

### Dry Contacts (PC0, PC1)
- Configuration: Input with internal pull-up
- Logic: LOW = contact closed, HIGH = contact open
- Usage: External relay detection, switch, sensor

### Analog Input (PB14)
- Channel: ADC_IN1
- Range: 0 - 3.3V (12-bit: 0-4095)
- Usage: External analog sensor

### Voltage Calculation with VREFINT
```c
// Calibrate with internal reference
uint32_t vrefint_raw = read_adc(ADC_CHANNEL_VREFINT);
uint32_t vdda_mv = __HAL_ADC_CALC_VREFANALOG_VOLTAGE(vrefint_raw, ADC_RESOLUTION_12B);

// Convert measurement to mV
uint32_t ext_raw = read_adc(ADC_CHANNEL_1);  // PB14
uint32_t ext_mv = __HAL_ADC_CALC_DATA_TO_VOLTAGE(vdda_mv, ext_raw, ADC_RESOLUTION_12B);
```

## Unused Pins

| Pin | GPIO | Possible Function |
|-----|------|-------------------|
| 28 | PB0 | **UNAVAILABLE** (Internal TCXO) |

## Important Notes

1. **PB0 (pin 28)** must remain floating - internally connected to 32MHz TCXO
2. **PA13/PA14** reserved for SWD - do not use in production if debugging needed
3. **PB13** is also the Boot pin (active low) - caution at startup
4. **I2C1** on PA9/PA10 is validated and working (alternative to I2C2 on PB15/PA15)

## GPIO Clock Enables

Required RCC clock enables for each port:

```c
__HAL_RCC_GPIOA_CLK_ENABLE();  // PA0, PA2, PA3, PA9, PA10, PA13, PA14, PA15
__HAL_RCC_GPIOB_CLK_ENABLE();  // PB3, PB4, PB5, PB6, PB7, PB9, PB10, PB13, PB14, PB15
__HAL_RCC_GPIOC_CLK_ENABLE();  // PC0, PC1
```

## Source Files

Pin definitions are centralized in:
- [../src/define.h](../src/define.h) - All hardware pin definitions
