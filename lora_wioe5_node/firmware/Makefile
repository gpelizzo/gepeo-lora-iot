# Makefile for Wio-E5 (STM32WLE5JC)
# LoRa module with integrated SX1262

# Include local configuration if exists (for tool paths, etc.)
-include Makefile.local

# Project name
PROJECT = wio-e5-lora

# Directories
BUILD_DIR = build
SRC_DIR = src
LIBS_DIR = $(SRC_DIR)/libs
SYSTEM_DIR = $(SRC_DIR)/system
VTASKS_DIR = $(SRC_DIR)/vtasks
DRIVERS_DIR = drivers
STARTUP_DIR = startup
FREERTOS_DIR = $(DRIVERS_DIR)/FreeRTOS/Source
FREERTOS_PORT = $(FREERTOS_DIR)/portable/GCC/ARM_CM3

# Toolchain
CC = arm-none-eabi-gcc
CXX = arm-none-eabi-g++
AS = arm-none-eabi-gcc
LD = arm-none-eabi-g++
OBJCOPY = arm-none-eabi-objcopy
OBJDUMP = arm-none-eabi-objdump
SIZE = arm-none-eabi-size

# Programming tools (override with environment variables or command line)
# Example: make flash JLINK_EXE=/path/to/JLink
JLINK_EXE ?= JLink
STLINK_CLI ?= STM32_Programmer_CLI

# Device: STM32WLE5JC (Cortex-M4, no FPU, 256KB Flash, 64KB RAM)
DEVICE = STM32WLE5xx

# CPU options for Cortex-M4 (no FPU on STM32WL)
CPU = -mcpu=cortex-m4
FPU =
FLOAT_ABI = -mfloat-abi=soft
MCU = $(CPU) -mthumb $(FPU) $(FLOAT_ABI)

# Linker script
LDSCRIPT = $(STARTUP_DIR)/STM32WLE5JCIX_FLASH.ld

# Include paths
INCLUDES = -I.
INCLUDES += -I$(SRC_DIR)
INCLUDES += -Iinclude
INCLUDES += -I$(LIBS_DIR)/CUart
INCLUDES += -I$(LIBS_DIR)/CDebug
INCLUDES += -I$(LIBS_DIR)/CLoRa
INCLUDES += -I$(LIBS_DIR)/rf_protocol
INCLUDES += -I$(LIBS_DIR)/crypto
INCLUDES += -I$(LIBS_DIR)/settings
INCLUDES += -I$(LIBS_DIR)/drivers/i2c
INCLUDES += -I$(LIBS_DIR)/drivers/htu21d
INCLUDES += -I$(LIBS_DIR)/drivers/dotstar
INCLUDES += -I$(LIBS_DIR)/drivers/buzzer
INCLUDES += -I$(LIBS_DIR)/drivers/ip5306
INCLUDES += -I$(LIBS_DIR)/drivers/relay
INCLUDES += -I$(LIBS_DIR)/services/led_diagnostic
INCLUDES += -I$(LIBS_DIR)
INCLUDES += -I$(VTASKS_DIR)
INCLUDES += -I$(DRIVERS_DIR)/CMSIS/Include
INCLUDES += -I$(DRIVERS_DIR)/CMSIS/Device/ST/STM32WLxx/Include
INCLUDES += -I$(DRIVERS_DIR)/STM32WLxx_HAL/Inc
INCLUDES += -I$(DRIVERS_DIR)/SX1262
INCLUDES += -I$(FREERTOS_DIR)/include
INCLUDES += -I$(FREERTOS_PORT)

# Defines
DEFINES = -D$(DEVICE)
DEFINES += -DUSE_HAL_DRIVER
DEFINES += -DHSE_VALUE=32000000
DEFINES += -DHSI_VALUE=16000000
DEFINES += -DLSE_VALUE=32768

# C flags
CFLAGS = $(MCU)
CFLAGS += $(DEFINES)
CFLAGS += $(INCLUDES)
CFLAGS += -Wall -Wextra
CFLAGS += -fdata-sections -ffunction-sections
CFLAGS += -g3 -Os
CFLAGS += -std=gnu11

# C++ flags
CXXFLAGS = $(MCU)
CXXFLAGS += $(DEFINES)
CXXFLAGS += $(INCLUDES)
CXXFLAGS += -Wall -Wextra
CXXFLAGS += -fdata-sections -ffunction-sections
CXXFLAGS += -g3 -Os
CXXFLAGS += -std=c++17
CXXFLAGS += -fno-exceptions
CXXFLAGS += -fno-rtti
CXXFLAGS += -fno-threadsafe-statics
CXXFLAGS += -fno-use-cxa-atexit

# Assembler flags
ASFLAGS = $(MCU)
ASFLAGS += -x assembler-with-cpp

# Linker flags
LDFLAGS = $(MCU)
LDFLAGS += -T$(LDSCRIPT)
LDFLAGS += -Wl,--gc-sections
LDFLAGS += -Wl,--print-memory-usage
LDFLAGS += -Wl,-Map=$(BUILD_DIR)/$(PROJECT).map
LDFLAGS += --specs=nano.specs
LDFLAGS += --specs=nosys.specs
LDFLAGS += -u _printf_float

# Source files
C_SOURCES = $(wildcard $(SRC_DIR)/*.c)
C_SOURCES += $(wildcard $(SYSTEM_DIR)/*.c)
C_SOURCES += $(wildcard $(DRIVERS_DIR)/SX1262/*.c)
C_SOURCES += $(wildcard $(DRIVERS_DIR)/STM32WLxx_HAL/Src/*.c)
C_SOURCES += $(wildcard $(LIBS_DIR)/crypto/*.c)

# FreeRTOS sources
C_SOURCES += $(FREERTOS_DIR)/tasks.c
C_SOURCES += $(FREERTOS_DIR)/queue.c
C_SOURCES += $(FREERTOS_DIR)/list.c
C_SOURCES += $(FREERTOS_DIR)/timers.c
C_SOURCES += $(FREERTOS_DIR)/event_groups.c
C_SOURCES += $(FREERTOS_PORT)/port.c

# C++ source files
CXX_SOURCES = $(wildcard $(SRC_DIR)/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/CUart/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/CDebug/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/CLoRa/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/rf_protocol/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/crypto/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/settings/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/drivers/i2c/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/drivers/htu21d/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/drivers/dotstar/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/drivers/buzzer/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/drivers/ip5306/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/drivers/relay/*.cpp)
CXX_SOURCES += $(wildcard $(LIBS_DIR)/services/led_diagnostic/*.cpp)
CXX_SOURCES += $(wildcard $(VTASKS_DIR)/*.cpp)

# Assembly sources
ASM_SOURCES = $(STARTUP_DIR)/startup_stm32wle5xx.s

# Object files
C_OBJECTS = $(patsubst %.c,$(BUILD_DIR)/%.o,$(notdir $(C_SOURCES)))
CXX_OBJECTS = $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(notdir $(CXX_SOURCES)))
ASM_OBJECTS = $(patsubst %.s,$(BUILD_DIR)/%.o,$(notdir $(ASM_SOURCES)))
OBJECTS = $(C_OBJECTS) $(CXX_OBJECTS) $(ASM_OBJECTS)

# VPATH for source file search
VPATH = $(SRC_DIR)
VPATH += $(SYSTEM_DIR)
VPATH += $(VTASKS_DIR)
VPATH += $(LIBS_DIR)/CUart
VPATH += $(LIBS_DIR)/CDebug
VPATH += $(LIBS_DIR)/CLoRa
VPATH += $(LIBS_DIR)/rf_protocol
VPATH += $(LIBS_DIR)/crypto
VPATH += $(LIBS_DIR)/settings
VPATH += $(LIBS_DIR)/drivers/i2c
VPATH += $(LIBS_DIR)/drivers/htu21d
VPATH += $(LIBS_DIR)/drivers/dotstar
VPATH += $(LIBS_DIR)/drivers/buzzer
VPATH += $(LIBS_DIR)/drivers/ip5306
VPATH += $(LIBS_DIR)/drivers/relay
VPATH += $(LIBS_DIR)/services/led_diagnostic
VPATH += $(DRIVERS_DIR)/SX1262
VPATH += $(DRIVERS_DIR)/STM32WLxx_HAL/Src
VPATH += $(STARTUP_DIR)
VPATH += $(FREERTOS_DIR)
VPATH += $(FREERTOS_PORT)

# Output files
ELF = $(BUILD_DIR)/$(PROJECT).elf
HEX = $(BUILD_DIR)/$(PROJECT).hex
BIN = $(BUILD_DIR)/$(PROJECT).bin

# Memory sizes for STM32WLE5JC
ROM_SIZE = 262144
RAM_SIZE = 65536

# Default target
all: $(BUILD_DIR) $(ELF) $(HEX) $(BIN)
	@echo ========================================
	@echo "Build complete!"
	@echo "Device: STM32WLE5JC (Wio-E5)"
	@echo ========================================
	@$(SIZE) $(ELF)
	@echo
	@echo Memory Usage:
	@echo ----------------------------------------
	@$(SIZE) $(ELF) | tail -n 1 | awk '{text=$$1; data=$$2; bss=$$3; romUsed=text+data; ramUsed=data+bss; printf "ROM: %7d / %7d bytes (%5.2f%% used)\n", romUsed, $(ROM_SIZE), (romUsed*100.0)/$(ROM_SIZE); printf "RAM: %7d / %7d bytes (%5.2f%% used)\n", ramUsed, $(RAM_SIZE), (ramUsed*100.0)/$(RAM_SIZE);}'
	@echo ========================================

# Create build directory
$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# Compile C sources
$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	@echo CC: $(notdir $<)
	@$(CC) $(CFLAGS) -c $< -o $@

# Compile C++ sources
$(BUILD_DIR)/%.o: %.cpp | $(BUILD_DIR)
	@echo CXX: $(notdir $<)
	@$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile ASM sources
$(BUILD_DIR)/%.o: %.s | $(BUILD_DIR)
	@echo AS: $(notdir $<)
	@$(AS) $(ASFLAGS) -c $< -o $@

# Link
$(ELF): $(OBJECTS)
	@echo LD: $@
	@$(LD) $(OBJECTS) $(LDFLAGS) -o $@

# Create HEX
$(HEX): $(ELF)
	@echo HEX: $@
	@$(OBJCOPY) -O ihex $< $@

# Create BIN
$(BIN): $(ELF)
	@echo BIN: $@
	@$(OBJCOPY) -O binary $< $@

# Clean
clean:
	@rm -rf $(BUILD_DIR)
	@echo Clean complete!

# Flash with J-Link
flash: $(HEX)
	@echo ========================================
	@echo Flashing STM32WLE5JC via J-Link
	@echo ========================================
	@echo "device STM32WLE5JC" > $(BUILD_DIR)/flash.jlink
	@echo "si SWD" >> $(BUILD_DIR)/flash.jlink
	@echo "speed 4000" >> $(BUILD_DIR)/flash.jlink
	@echo "connect" >> $(BUILD_DIR)/flash.jlink
	@echo "r" >> $(BUILD_DIR)/flash.jlink
	@echo "h" >> $(BUILD_DIR)/flash.jlink
	@echo "loadfile $(HEX)" >> $(BUILD_DIR)/flash.jlink
	@echo "r" >> $(BUILD_DIR)/flash.jlink
	@echo "g" >> $(BUILD_DIR)/flash.jlink
	@echo "qc" >> $(BUILD_DIR)/flash.jlink
	$(JLINK_EXE) -CommandFile $(BUILD_DIR)/flash.jlink
	@echo ========================================
	@echo Flash complete!
	@echo ========================================

# Flash with ST-Link (using STM32CubeProgrammer CLI)
SWD_FREQ ?= 4000

flash-stlink: $(HEX)
	@echo ========================================
	@echo Flashing STM32WLE5JC via ST-Link @ $(SWD_FREQ) kHz
	@echo ========================================
	$(STLINK_CLI) -c port=SWD freq=$(SWD_FREQ) reset=HWrst -w $(HEX) -rst
	@echo ========================================
	@echo Flash complete!
	@echo ========================================

# Flash with ST-Link at low speed - for connection problems
flash-stlink-slow: $(HEX)
	@echo ========================================
	@echo "Flashing STM32WLE5JC via ST-Link @ 480 kHz [SLOW MODE]"
	@echo ========================================
	$(STLINK_CLI) -c port=SWD freq=480 mode=UR reset=HWrst -w $(HEX) -rst
	@echo ========================================
	@echo Flash complete!
	@echo ========================================

# Flash with J-Link at low speed - for connection problems
flash-jlink-slow: $(HEX)
	@echo ========================================
	@echo "Flashing STM32WLE5JC via J-Link @ 1000 kHz [SLOW MODE]"
	@echo ========================================
	@echo "device STM32WLE5JC" > $(BUILD_DIR)/flash.jlink
	@echo "si SWD" >> $(BUILD_DIR)/flash.jlink
	@echo "speed 1000" >> $(BUILD_DIR)/flash.jlink
	@echo "connect" >> $(BUILD_DIR)/flash.jlink
	@echo "r" >> $(BUILD_DIR)/flash.jlink
	@echo "h" >> $(BUILD_DIR)/flash.jlink
	@echo "loadfile $(HEX)" >> $(BUILD_DIR)/flash.jlink
	@echo "r" >> $(BUILD_DIR)/flash.jlink
	@echo "g" >> $(BUILD_DIR)/flash.jlink
	@echo "qc" >> $(BUILD_DIR)/flash.jlink
	$(JLINK_EXE) -CommandFile $(BUILD_DIR)/flash.jlink
	@echo ========================================
	@echo Flash complete!
	@echo ========================================

# Rebuild
rebuild: clean all

# Show config
config:
	@echo ========================================
	@echo Configuration:
	@echo "  Device: STM32WLE5JC"
	@echo "  Core: Cortex-M4 (no FPU)"
	@echo "  Flash: 256KB"
	@echo "  RAM: 64KB"
	@echo "  C Compiler: $(CC)"
	@echo "  C++ Compiler: $(CXX)"
	@echo "  C++ Standard: c++17"
	@echo ========================================

.PHONY: all clean flash flash-jlink-slow flash-stlink flash-stlink-slow rebuild config
