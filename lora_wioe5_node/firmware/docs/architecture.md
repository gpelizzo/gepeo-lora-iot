# Software Architecture

## Overview

The Wio-E5 Node firmware is a real-time embedded application running on an STM32WLE5JC microcontroller. It implements a LoRa sensor node with encrypted RF communication, multiple peripheral drivers, and a configuration system.

```
┌─────────────────────────────────────────────────────────────┐
│                     APPLICATION LAYER                        │
│  ┌─────────┐ ┌─────────┐ ┌─────────┐ ┌─────────┐ ┌────────┐│
│  │vTaskLoRa│ │vTaskHtu │ │vTaskDot │ │vTaskCmd │ │vTaskLed││
│  │         │ │   21d   │ │  Star   │ │         │ │        ││
│  └────┬────┘ └────┬────┘ └────┬────┘ └────┬────┘ └───┬────┘│
└───────┼──────────┼──────────┼──────────┼─────────────┼─────┘
        │          │          │          │             │
┌───────┴──────────┴──────────┴──────────┴─────────────┴─────┐
│                      SERVICE LAYER                          │
│  ┌───────────┐ ┌───────────┐ ┌───────────┐ ┌─────────────┐ │
│  │CRfProtocol│ │ CSettings │ │  CCrypto  │ │CLedDiagnostic│ │
│  └─────┬─────┘ └─────┬─────┘ └───────────┘ └─────────────┘ │
└────────┼─────────────┼──────────────────────────────────────┘
         │             │
┌────────┴─────────────┴──────────────────────────────────────┐
│                      DRIVER LAYER                            │
│  ┌──────┐ ┌──────┐ ┌───────┐ ┌───────┐ ┌────────┐ ┌───────┐│
│  │CLoRa │ │CUart │ │CI2C   │ │CDotStar│ │CBuzzer │ │CRelay ││
│  └──────┘ └──────┘ └───────┘ └───────┘ └────────┘ └───────┘│
│  ┌───────┐ ┌───────┐                                        │
│  │CHTU21D│ │CIP5306│                                        │
│  └───────┘ └───────┘                                        │
└─────────────────────────────────────────────────────────────┘
         │
┌────────┴────────────────────────────────────────────────────┐
│                    HAL / HARDWARE LAYER                      │
│  STM32 HAL  │  FreeRTOS  │  SubGHz Radio  │  Flash          │
└─────────────────────────────────────────────────────────────┘
```

## Target Hardware

| Parameter | Value |
|-----------|-------|
| MCU | STM32WLE5JC (Cortex-M4, 48 MHz) |
| Flash | 256 KB |
| RAM | 64 KB |
| Radio | Integrated SX1262 (SubGHz) |
| Module | Seeed Wio-E5 |

## FreeRTOS Configuration

### Memory Model

**Static allocation only** - No dynamic memory allocation (`configSUPPORT_DYNAMIC_ALLOCATION = 0`).

All FreeRTOS objects (tasks, queues, semaphores, mutexes) are statically allocated at compile time to ensure deterministic memory usage and prevent fragmentation.

### Core Settings

| Parameter | Value | Notes |
|-----------|-------|-------|
| `configTICK_RATE_HZ` | 1000 | 1 ms tick period |
| `configMAX_PRIORITIES` | 5 | Priority levels 0-4 |
| `configMINIMAL_STACK_SIZE` | 128 words | 512 bytes minimum |
| `configTOTAL_HEAP_SIZE` | 0 | No heap |

### Features Enabled

- Preemptive scheduling with time slicing
- Mutexes (non-recursive)
- Counting semaphores
- Task notifications
- Software timers
- Stack overflow detection (both methods)

### Interrupt Priorities

| Level | Usage |
|-------|-------|
| 0-4 | Reserved (not FreeRTOS safe) |
| 5-14 | FreeRTOS-safe ISRs |
| 15 | Kernel (SysTick, PendSV) |

## Tasks

| Task | Priority | Stack (words) | Period | Function |
|------|----------|---------------|--------|----------|
| `vTaskLoRa` | 3 | 512 | Event-driven | RF packet RX/TX handling |
| `vTaskHtu21d` | 2 | 256 | 10 s | Temperature/humidity reading |
| `vTaskDotStar` | 1 | 256 | 20 ms | RGB LED animation, IP5306 monitoring |
| `vTaskCmd` | 2 | 512 | Event-driven | UART command processing |
| `vTaskLed` | 1 | 128 | 500 ms | Simple status LED |

### Task Communication

```
vTaskHtu21d ──[RF TX]──> vTaskLoRa ──[Queue]──> RF Protocol
                              ↑
                         [Notification]
                              │
                    SUBGHZ_Radio_IRQHandler
```

- **Task Notifications**: Used for ISR-to-task signaling (radio IRQ → vTaskLoRa)
- **Queues**: Used for RX packet delivery to application
- **Mutexes**: Protect shared resources (UART, SPI, RF TX)

## Directory Structure

```
firmware/
├── docs/                    # Documentation
│   ├── architecture.md      # This file
│   ├── pinout.md           # Hardware pin configuration
│   └── security-key-storage.md
├── include/                 # Header files
│   ├── FreeRTOSConfig.h    # FreeRTOS configuration
│   └── stm32wlxx_hal_conf.h
├── src/
│   ├── main.cpp            # Entry point, initialization
│   ├── define.h            # Global definitions, pin mappings
│   ├── libs/
│   │   ├── CUart/          # UART driver
│   │   ├── CDebug/         # Debug printf wrapper
│   │   ├── CLoRa/          # LoRa radio abstraction
│   │   ├── crypto/         # AES-128 encryption (CTR + CMAC)
│   │   ├── rf_protocol/    # RF packet protocol layer
│   │   ├── settings/       # Flash settings management
│   │   ├── drivers/
│   │   │   ├── i2c/        # I2C master driver
│   │   │   ├── htu21d/     # Temperature/humidity sensor
│   │   │   ├── dotstar/    # SK9822/APA102 RGB LED
│   │   │   ├── buzzer/     # PWM buzzer driver
│   │   │   ├── relay/      # Bistable relay (L9110S)
│   │   │   └── ip5306/     # Battery monitor
│   │   └── services/
│   │       └── led_diagnostic/  # LED status patterns
│   └── vtasks/             # FreeRTOS task implementations
│       ├── vTaskLoRa.*     # RF communication task
│       ├── vTaskHtu21d.*   # Sensor reading task
│       ├── vTaskDotStar.*  # RGB LED task
│       ├── vTaskCmd.*      # Command processing task
│       ├── vTaskLed.*      # Status LED task
│       └── vTaskSettings.* # Configuration mode task
└── Makefile                # Build system
```

## Libraries

### Core Libraries

| Library | Description | Singleton |
|---------|-------------|-----------|
| `CUart` | UART driver with TX/RX buffers | No |
| `CDebug` | Debug output (DBG_PRINT macro) | No |
| `CLoRa` | LoRa radio abstraction over SubGHz | Yes |
| `CSettings` | Flash-based persistent settings | Yes |

### Drivers

| Driver | Description | Interface | Singleton |
|--------|-------------|-----------|-----------|
| `CI2C` | I2C master driver | I2C1 | No |
| `CHTU21D` | HTU21D temp/humidity sensor | I2C | No |
| `CDotStar` | SK9822/APA102 RGB LED | SPI1 | Yes |
| `CBuzzer` | PWM buzzer with patterns | TIM2 | Yes |
| `CRelay` | Bistable relay control | GPIO | Yes |
| `CIP5306` | Battery level monitoring | GPIO | Yes |

### Protocol Stack

| Component | Description |
|-----------|-------------|
| `CRfProtocol` | RF packet framing, ACK handling, encryption |
| `CCrypto` | AES-128-CTR encryption, AES-CMAC authentication |
| `rf_packet.h` | Packet structure definitions |
| `rf_messages.h` | Application message types |

## RF Protocol

### Packet Format

```
┌──────────────────────────────────────────────────────────┐
│ HEADER (10 bytes, cleartext)                             │
│ [MAGIC][TYPE][FLAGS][DST][SRC][SEQ_HI][SEQ_LO][LEN][SID][RSV]│
├──────────────────────────────────────────────────────────┤
│ PAYLOAD (0-51 bytes, optionally encrypted)               │
│ [UUID 4B][USER_DATA 0-47B][MAC 4B if encrypted]          │
└──────────────────────────────────────────────────────────┘
```

### Security

- **Encryption**: AES-128-CTR
- **Authentication**: AES-CMAC (4-byte truncated MAC)
- **Key**: 16-byte PSK stored in flash
- **Anti-replay**: Session ID + sequence number in nonce

## Initialization Sequence

```
main()
  │
  ├── SystemClock_Config()      # 48 MHz from 32 MHz HSE
  ├── GPIO_Init()               # Status LED
  ├── ConfigBtn_Init()          # Configuration button
  │
  ├── [If button pressed]
  │     └── vTaskSettings_Run() # Configuration mode (blocking)
  │
  ├── CSettings::init()         # Load from flash
  ├── CUart::init()             # Debug UART
  ├── CLoRa::init()             # LoRa radio
  ├── CRfProtocol::init()       # RF protocol + crypto
  ├── CI2C::init()              # I2C bus
  ├── CDotStar::init()          # RGB LED
  ├── CBuzzer::init()           # Buzzer
  ├── CIP5306::init()           # Battery monitor
  ├── CRelay::init()            # Relay
  │
  ├── vTaskDotStar_Create()     # Create tasks
  ├── vTaskHtu21d_Create()
  ├── vTaskLoRa_Create()
  ├── vTaskCmd_Create()
  │
  └── vTaskStartScheduler()     # Start FreeRTOS
```

## Build System

### Toolchain

- **Compiler**: arm-none-eabi-gcc
- **Standard**: C++17 / C11
- **Optimization**: -Os (size)

### Build Commands

```bash
make              # Build firmware
make flash        # Build and flash via ST-Link
make clean        # Clean build artifacts
make size         # Show memory usage
```

### Memory Layout

| Section | Address | Size |
|---------|---------|------|
| Flash | 0x08000000 | 256 KB |
| RAM | 0x20000000 | 64 KB |
| Settings | 0x0803F800 | 2 KB (last flash page) |

## Configuration

### Compile-time (define.h)

All hardware configuration is centralized in `src/define.h`:
- Pin assignments
- Peripheral settings
- RF parameters
- Feature enables (`*_ENABLED` macros)

### Runtime (CSettings)

Persistent settings stored in flash:
- Device ID and name
- RF address and gateway address
- PSK encryption key
- TX power level

Configuration via UART in config mode:
```
GET              # Show current settings
SET {"key":"value"}  # Update setting
SAVE             # Write to flash
RESET            # Factory defaults
EXIT             # Exit config mode
```

## Error Handling

### Fault Handlers

Custom fault handlers with LED blinking patterns for debugging:
- **HardFault**: Fast blink
- **MemManage**: Medium blink
- **BusFault**: Slow blink
- **UsageFault**: Very slow blink

### Stack Overflow

FreeRTOS stack overflow detection enabled (both check methods). On overflow, LED blinks and system halts.

## Power Management

Not yet implemented. Future considerations:
- STOP2 mode between sensor readings
- Radio duty cycling
- Wake on external interrupt (door sensor)
