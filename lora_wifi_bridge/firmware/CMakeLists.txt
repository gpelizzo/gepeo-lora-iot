# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
# Board type
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Use pre-installed picotool to avoid building from source
set(picotool_DIR "${USERHOME}/.pico-sdk/picotool/2.2.0-a4/picotool")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

# FreeRTOS Kernel
set(FREERTOS_KERNEL_PATH ${CMAKE_CURRENT_LIST_DIR}/lib/FreeRTOS-Kernel)
include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/Community-Supported-Ports/GCC/RP2350_ARM_NTZ/FreeRTOS_Kernel_import.cmake)

# CryptoAuthLib (optional - only if submodule present)
set(CRYPTOAUTHLIB_PATH ${CMAKE_CURRENT_LIST_DIR}/lib/cryptoauthlib)
if(EXISTS ${CRYPTOAUTHLIB_PATH})
    set(ATCA_HAL_I2C ON CACHE BOOL "Enable I2C HAL")
    set(ATCA_ATECC608_SUPPORT ON CACHE BOOL "Enable ATECC608 support")
    set(ATCA_BUILD_SHARED_LIBS OFF CACHE BOOL "Build as static library")
endif()

project(lora_wifi_bridge C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable
add_executable(lora_wifi_bridge
        src/main.cpp
        src/vtasks/vtask_rf.cpp
        src/vtasks/vtask_led.cpp
        src/vtasks/vtask_settings.cpp
        src/vtasks/vtask_cdc.cpp
        src/vtasks/vtask_htu21d.cpp
        src/vtasks/vtask_net.cpp
        src/libs/utils/timeout/CTimeout.cpp
        src/libs/utils/debug/CDebug.cpp
        src/libs/drivers/spi/CSPI.cpp
        src/libs/drivers/i2c/CI2C.cpp
        src/libs/drivers/sx1262/sx1262_hal.cpp
        src/libs/drivers/sx1262/CSX1262.cpp
        src/libs/crypto/CCryptoSoftware.cpp
        src/libs/crypto/aes.c
        src/libs/crypto/CCryptoAtecc608.cpp
        src/libs/rf_protocol/rf_protocol.cpp
        src/libs/drivers/eeprom/CEeprom.cpp
        src/libs/drivers/cdc/CCdc.cpp
        src/libs/drivers/dotstar/CDotStar.cpp
        src/libs/drivers/htu21d/CHTU21D.cpp
        src/libs/drivers/uart_rx/CUartRx.cpp
        src/libs/drivers/at_parser/CAtParser.cpp
        src/libs/drivers/esp32/CESP32.cpp
        src/libs/services/led_diagnostic/CLedDiagnostic.cpp
        src/libs/services/http_client/CHttpClient.cpp
        src/libs/services/api_payload/CApiPayload.cpp
        src/libs/storage/settings/CAppSettings.cpp
)

pico_set_program_name(lora_wifi_bridge "lora_wifi_bridge")
pico_set_program_version(lora_wifi_bridge "0.1")

# Stdio: UART + USB (USB provides TinyUSB descriptors, but we use tud_cdc_* directly)
pico_enable_stdio_uart(lora_wifi_bridge 1)
pico_enable_stdio_usb(lora_wifi_bridge 1)


# Add the standard library to the build
target_link_libraries(lora_wifi_bridge
        pico_stdlib)

# Add the standard include files to the build
target_include_directories(lora_wifi_bridge PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/src
        ${CMAKE_CURRENT_LIST_DIR}/src/vtasks
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/utils/timeout
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/utils/debug
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/spi
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/i2c
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/sx1262
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/rf
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/cdc
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/eeprom
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/dotstar
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/htu21d
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/uart_rx
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/at_parser
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/esp32
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/drivers/atecc608
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/storage/settings
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/crypto
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/rf_protocol
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/services/led_diagnostic
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/services/http_client
        ${CMAKE_CURRENT_LIST_DIR}/src/libs/services/api_payload
        ${PICO_SDK_PATH}/lib/tinyusb/hw
)

# Add any user requested libraries
target_link_libraries(lora_wifi_bridge
        hardware_spi
        hardware_i2c
        hardware_uart
        hardware_dma
        hardware_timer
        hardware_clocks
        hardware_watchdog
        FreeRTOS-Kernel
        FreeRTOS-Kernel-Heap4
        pico_async_context_freertos
        )

pico_add_extra_outputs(lora_wifi_bridge)

# =============================================================================
# CryptoAuthLib integration (only if submodule is present)
# =============================================================================
if(EXISTS ${CRYPTOAUTHLIB_PATH}/lib)
    # Add CryptoAuthLib sources (minimal set for ATECC608)
    file(GLOB_RECURSE CRYPTOAUTHLIB_SOURCES
        "${CRYPTOAUTHLIB_PATH}/lib/atca_basic.c"
        "${CRYPTOAUTHLIB_PATH}/lib/atca_device.c"
        "${CRYPTOAUTHLIB_PATH}/lib/atca_iface.c"
        "${CRYPTOAUTHLIB_PATH}/lib/atca_execution.c"
        "${CRYPTOAUTHLIB_PATH}/lib/atca_helpers.c"
        "${CRYPTOAUTHLIB_PATH}/lib/hal/atca_hal.c"
        "${CRYPTOAUTHLIB_PATH}/lib/calib/*.c"
        "${CRYPTOAUTHLIB_PATH}/lib/crypto/atca_crypto_sw_sha2.c"
        "${CRYPTOAUTHLIB_PATH}/lib/host/*.c"
    )

    # Add ATECC608 driver and HAL
    target_sources(lora_wifi_bridge PRIVATE
        ${CRYPTOAUTHLIB_SOURCES}
        src/libs/drivers/atecc608/CATECC608.cpp
        src/libs/drivers/atecc608/hal_ci2c.cpp
    )

    # Add CryptoAuthLib includes
    target_include_directories(lora_wifi_bridge PRIVATE
        ${CRYPTOAUTHLIB_PATH}/lib
        ${CRYPTOAUTHLIB_PATH}/lib/calib
        ${CRYPTOAUTHLIB_PATH}/lib/crypto
        ${CRYPTOAUTHLIB_PATH}/lib/host
        ${CRYPTOAUTHLIB_PATH}/lib/hal
    )

    # Define to enable ATECC608 support
    target_compile_definitions(lora_wifi_bridge PRIVATE
        ATCA_HAL_I2C
        ATCA_ATECC608_SUPPORT
    )

    message(STATUS "CryptoAuthLib: Enabled (ATECC608 support)")
else()
    message(STATUS "CryptoAuthLib: Not found (ATECC608 disabled)")
endif()

# Custom targets for flashing
set(JLINK_PATH "C:/Program Files/SEGGER/JLink_V874a/JLink.exe")

# Generate flash.jlink - set scratch[0]=0 to trigger watchdog reset
file(WRITE ${CMAKE_BINARY_DIR}/flash.jlink
"r
h
loadfile ${CMAKE_BINARY_DIR}/lora_wifi_bridge.hex
r
h
w4 0x400D800C 0
g
q
")

add_custom_target(flash
    COMMAND "${JLINK_PATH}" -device RP2350_M33_0 -if SWD -speed 4000 -autoconnect 1 -CommandFile ${CMAKE_BINARY_DIR}/flash.jlink
    DEPENDS lora_wifi_bridge
    COMMENT "Flashing via J-Link..."
)

add_custom_target(upload
    COMMAND ${CMAKE_SOURCE_DIR}/scripts/upload.bat ${CMAKE_BINARY_DIR}/lora_wifi_bridge.uf2
    DEPENDS lora_wifi_bridge
    COMMENT "Uploading UF2 to Pico (BOOTSEL mode)..."
)
