# Wio-E5 LoRa Firmware

LoRa firmware for the Seeed Wio-E5 module (STM32WLE5JC) using Makefile + ARM GCC + VSCode.

## Prerequisites

### Tools to Install

1. **ARM GCC Toolchain**
   - Download from: https://developer.arm.com/downloads/-/gnu-rm
   - Add to PATH: `arm-none-eabi-gcc`, `arm-none-eabi-gdb`

2. **Make**
   - Windows: Install via MSYS2 or use GNU Make
   - Linux/macOS: Usually pre-installed

3. **Segger J-Link**
   - https://www.segger.com/downloads/jlink/

4. **VSCode Extensions**
   - C/C++ (Microsoft)
   - Cortex-Debug

### STM32 HAL Files

You need to download the HAL files from ST. Two options:

#### Option 1: STM32CubeWL (Recommended)

1. Download the STM32CubeWL pack from:
   https://www.st.com/en/embedded-software/stm32cubewl.html

2. Copy the following files:

```
STM32CubeWL/
├── Drivers/
│   ├── CMSIS/
│   │   ├── Include/           → drivers/CMSIS/Include/
│   │   └── Device/ST/STM32WLxx/Include/  → drivers/CMSIS/Device/ST/STM32WLxx/Include/
│   └── STM32WLxx_HAL_Driver/
│       ├── Inc/               → drivers/STM32WLxx_HAL/Inc/
│       └── Src/               → drivers/STM32WLxx_HAL/Src/
```

3. Copy the SVD file for debugging:
```
STM32CubeWL/Drivers/CMSIS/Device/ST/STM32WLxx/SVD/STM32WLE5x.svd
→ drivers/CMSIS/Device/ST/STM32WLxx/SVD/STM32WLE5x.svd
```

#### Option 2: Direct GitHub Download

```bash
# CMSIS Core
git clone --depth 1 https://github.com/ARM-software/CMSIS_5.git
cp -r CMSIS_5/CMSIS/Core/Include/* drivers/CMSIS/Include/

# STM32WLxx Device
git clone --depth 1 https://github.com/STMicroelectronics/cmsis_device_wl.git
cp -r cmsis_device_wl/Include/* drivers/CMSIS/Device/ST/STM32WLxx/Include/

# STM32WLxx HAL Driver
git clone --depth 1 https://github.com/STMicroelectronics/stm32wlxx_hal_driver.git
cp -r stm32wlxx_hal_driver/Inc/* drivers/STM32WLxx_HAL/Inc/
cp -r stm32wlxx_hal_driver/Src/* drivers/STM32WLxx_HAL/Src/
```

## Project Structure

```
wio-e5-lora/
├── .vscode/
│   ├── c_cpp_properties.json   # IntelliSense
│   └── launch.json             # J-Link debug
├── drivers/
│   ├── CMSIS/                  # ARM CMSIS (download required)
│   ├── STM32WLxx_HAL/          # STM32 HAL (download required)
│   ├── FreeRTOS/               # FreeRTOS kernel
│   └── SX1262/                 # SubGHz radio driver
├── include/
│   ├── main.h
│   ├── FreeRTOSConfig.h
│   └── stm32wlxx_hal_conf.h
├── scripts/
│   └── flash.jlink             # J-Link script
├── src/
│   ├── main.cpp                # Application (C++)
│   ├── define.h                # Hardware definitions
│   ├── libs/                   # Application libraries
│   │   ├── CLoRa/              # LoRa wrapper class
│   │   ├── CUart/              # UART wrapper class
│   │   ├── CDebug/             # Debug output
│   │   ├── rf_protocol/        # RF protocol layer
│   │   ├── crypto/             # AES encryption
│   │   ├── settings/           # Flash settings manager
│   │   └── drivers/            # Sensor drivers (HTU21D, I2C)
│   ├── vtasks/                 # FreeRTOS tasks
│   └── system/                 # System init files
├── startup/
│   ├── startup_stm32wle5xx.s   # Startup assembly
│   └── STM32WLE5JCIX_FLASH.ld  # Linker script
└── Makefile
```

## Build Setup

### Local Configuration (Makefile.local)

Create a `Makefile.local` file to override tool paths for your machine:

```makefile
# Local configuration - DO NOT COMMIT
JLINK_EXE = "C:/Program Files/SEGGER/JLink/JLink.exe"
STLINK_CLI = "C:/Program Files/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI.exe"
```

This file is git-ignored and allows each developer to use their own tool paths.

## Building

### From Terminal

```bash
# Build
make

# Clean and rebuild
make rebuild

# Show configuration
make config
```

### From VSCode

- `Ctrl+Shift+B` → Build
- Or use the command palette: `Tasks: Run Build Task`

## Flashing with J-Link

### Method 1: VSCode Task

`Ctrl+Shift+P` → `Tasks: Run Task` → `Flash (J-Link)`

### Method 2: Command Line

```bash
make flash
```

### Method 3: J-Flash Lite

1. Open J-Flash Lite
2. Device: `STM32WLE5JC`
3. Interface: `SWD`
4. Load `build/wio-e5-lora.hex`
5. Program Device

## Flashing with ST-Link

```bash
# Standard speed (4000 kHz)
make flash-stlink

# Slow speed for connection issues (480 kHz)
make flash-stlink-slow
```

## Debugging with J-Link

1. Connect J-Link to Wio-E5:
   - SWDIO → SWDIO
   - SWCLK → SWCLK
   - GND → GND
   - 3.3V → VCC (optional if powered separately)

2. In VSCode: `F5` or `Run → Start Debugging`

3. Available features:
   - Breakpoints
   - Variable inspection
   - Peripheral register view (via SVD)
   - Memory view

## LoRa Configuration

Modify in `src/main.cpp`:

```cpp
static RadioConfig_t loraConfig = {
    .frequency = 868100000,    // Frequency in Hz
    .txPower = 14,             // TX power in dBm (-9 to +22)
    .sf = LORA_SF7,            // Spreading Factor (SF5-SF12)
    .bw = LORA_BW_125,         // Bandwidth
    .cr = LORA_CR_4_5,         // Coding Rate
    .preambleLength = 8,
    .crcEnabled = true,
    .invertIQ = false
};
```

## Device Configuration

Settings are stored in flash and can be modified via serial commands in config mode.

### Entering Config Mode

Hold the **Config Button (PB13)** during boot. The LED will blink rapidly to indicate config mode.

### Configuration Commands

```
GET                     # Show current settings as JSON
SET {"psk":"..."}       # Set pre-shared key (32 hex chars)
SET {"addr":2}          # Set device RF address (1-254)
SET {"gateway":8}       # Set gateway address
SET {"name":"MyNode"}   # Set device name
SAVE                    # Save settings to flash
RESET                   # Reset to factory defaults
EXIT                    # Exit config mode and reboot
```

### Security: Pre-Shared Key (PSK)

⚠️ **IMPORTANT**: The default PSK (`000102030405060708090A0B0C0D0E0F`) is a placeholder and **MUST be changed** before deployment.

All devices in the same network must share the same PSK:

```
SET {"psk":"YOUR_RANDOM_32_HEX_CHARACTERS"}
SAVE
```

Generate a random PSK:
```bash
# Linux/macOS
openssl rand -hex 16

# Windows PowerShell
-join ((1..16) | ForEach-Object { '{0:X2}' -f (Get-Random -Maximum 256) })
```

## Wio-E5 Pinout

See [docs/pinout.md](docs/pinout.md) for detailed pin documentation.

| Function | Pin |
|----------|-----|
| LED | PB4 |
| UART TX | PB6 (USART1) |
| UART RX | PB7 (USART1) |
| Config Button | PA3 |
| I2C SCL | PA9 |
| I2C SDA | PA10 |
| TCXO (32 MHz) | Internal |

## Frequency Bands

| Region | Frequency |
|--------|-----------|
| EU868 | 863-870 MHz |
| US915 | 902-928 MHz |
| AS923 | 915-928 MHz |
| AU915 | 915-928 MHz |

## Important Technical Notes

### Fixed Bug in Startup File

The `startup_stm32wle5xx.s` file provided by ST contains an error in the interrupt vector table. A reserved entry for IRQ 46 is missing, which shifts all subsequent handlers by one position.

**Symptom**: The system hangs when the SUBGHZ radio interrupt is enabled via NVIC.

**Cause**: The CMSIS header defines `SUBGHZ_Radio_IRQn = 50`, but the `SUBGHZ_Radio_IRQHandler` was at position 49 in the vector table. When IRQ 50 fired, the CPU jumped to `AES_IRQHandler` (position 50) which pointed to `Default_Handler` (infinite loop).

**Fix applied** in `startup/startup_stm32wle5xx.s`:

```asm
    .word SUBGHZSPI_IRQHandler
    .word 0                             /* IRQ 45 reserved */
    .word 0                             /* IRQ 46 reserved - ADDED */
    .word HSEM_IRQHandler
    .word I2C3_EV_IRQHandler
    .word I2C3_ER_IRQHandler
    .word SUBGHZ_Radio_IRQHandler       /* Now at IRQ 50 */
    .word AES_IRQHandler                /* Now at IRQ 51 */
```

### Radio IRQ Configuration

The radio interrupt uses:

- **EXTI Line 44**: bit 12 in IMR2/RTSR2/PR2 registers
- **NVIC IRQ 50**: bit 18 in ISER[1]/ICER[1]

The ISR handler must be minimal (no HAL calls) to avoid SPI conflicts:

```c
void SUBGHZ_Radio_IRQHandler(void)
{
    NVIC->ICER[1] = (1UL << 18);    // Disable IRQ 50
    EXTI->PR2 = (1UL << 12);         // Clear EXTI pending
    radioIrqFlag = 1;                // Signal main loop
}
```

## Resources

- [STM32WLE5JC Datasheet](https://www.st.com/resource/en/datasheet/stm32wle5jc.pdf)
- [STM32WLE5 Reference Manual](https://www.st.com/resource/en/reference_manual/rm0461-stm32wlex-advanced-armbased-32bit-mcus-with-subghz-radio-solution-stmicroelectronics.pdf)
- [Seeed Wio-E5 Wiki](https://wiki.seeedstudio.com/LoRa-E5_STM32WLE5JC_Module/)
- [SX1262 Datasheet](https://www.semtech.com/products/wireless-rf/lora-connect/sx1262)
