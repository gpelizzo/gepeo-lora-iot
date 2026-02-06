# LoRa WiFi Bridge

A bridge device connecting LoRa networks to WiFi, based on RP2350.

## Project Structure

```
├── firmware/       # RP2350 firmware (C++)
├── hardware/       # KiCad schematics and PCB
│   ├── libs/       # Custom symbols and footprints
│   └── v1/         # PCB version 1
├── tools/          # Utilities and scripts
└── docs/           # Documentation
```

## Firmware

### Requirements

- Raspberry Pi Pico SDK 2.2.0
- ARM GCC Toolchain
- CMake + Ninja

### Build

```bash
cd firmware
cmake -B build -G Ninja
cmake --build build
```

### Flash

Drag and drop `build/lora_wifi_bridge.uf2` to the RP2350 in BOOTSEL mode.

## Hardware

KiCad 8.x project with hierarchical schematics:
- MCU (RP2350)
- WiFi module
- LoRa module
- USB-C power supply
- I2C/SPI peripherals
- Connectors

## License

TBD
