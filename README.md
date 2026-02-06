# LoRA IoT Projects - AI-Assisted Development

**These two embedded IoT projects were developed entirely with Claude AI. Not a single line of code was written by hand.**

This repository accompanies a LinkedIn article sharing the experience of developing professional-grade IoT systems in collaboration with an AI assistant over several months.

## Projects

### [lora_wifi_bridge](lora_wifi_bridge/)

A LoRA-to-WiFi gateway built on custom hardware:
- **MCU**: RP2350 (dual-core ARM Cortex-M33) - custom PCB design
- **WiFi**: ESP32-WROOM module (UART AT commands)
- **LoRA**: SX1262 transceiver (868 MHz)
- **Security**: ATECC608 secure element + AES-128-CTR encryption
- **RTOS**: FreeRTOS with multi-task architecture
- **Connectivity**: WebSocket + REST API relay to cloud

### [lora_wioe5_node](lora_wioe5_node/)

A standalone LoRA sensor node:
- **MCU**: STM32WLE5JC (Cortex-M4, integrated SX1262 radio)
- **Sensors**: HTU21D (temperature/humidity), door/window contacts, battery monitor
- **Actuators**: Bistable relay, RGB LED, buzzer
- **Communication**: Encrypted LoRA with ACK/retry mechanism
- **Power**: Battery-optimized design

### Tools

- **Flutter/Web app** for device configuration via USB serial (CDC)
- **Dart/Python test servers** for API and WebSocket testing
- **Python scripts** for settings management

## Key Numbers

| Metric | Count |
|--------|-------|
| Lines of code (custom, excl. frameworks) | ~28,400 |
| Source files | ~140 |
| Documentation pages | ~150 |
| Languages | C++17, Dart, Python, PHP |
| Lines written by hand | 0 |

## RF Protocol

Both devices implement the same RF protocol v2.1, enabling full interoperability:
- AES-128-CTR encryption with CMAC authentication
- Anti-replay protection (session ID + sequence counter)
- ACK/retry mechanism (2s timeout, 3 retries)
- 254 unicast addresses + broadcast

## Hardware

Both projects include complete KiCad schematics and PCB designs.

## License

This code is shared as-is for educational purposes, accompanying a LinkedIn article on AI-assisted embedded development. No warranty is provided.

## Article

Read the full experience report on LinkedIn: [link to article]
