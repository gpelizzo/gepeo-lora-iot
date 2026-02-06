/**
 * @file hal_ci2c.cpp
 * @brief CryptoAuthLib HAL implementation for CI2C
 *
 * Implements the Hardware Abstraction Layer required by CryptoAuthLib
 * using the CI2C driver class.
 *
 * Functions hal_iface_init, hal_check_wake, hal_iface_release are already
 * provided by atca_hal.c - we only implement the I2C-specific HAL here.
 */

#include "hal_ci2c.h"
#include "CI2C.h"
#include "CTimeout.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include <string.h>

// Static CI2C instance pointer
static CI2C* s_pI2c = nullptr;

// Static pin configuration
static uint8_t s_sdaPin = 0;
static uint8_t s_sclPin = 0;

//==============================================================================
// CI2C Instance Management
//==============================================================================

void hal_ci2c_set_instance(void* pI2c) {
    s_pI2c = static_cast<CI2C*>(pI2c);
}

void* hal_ci2c_get_instance(void) {
    return s_pI2c;
}

void hal_ci2c_set_pins(uint8_t sdaPin, uint8_t sclPin) {
    s_sdaPin = sdaPin;
    s_sclPin = sclPin;
}

//==============================================================================
// CryptoAuthLib HAL Implementation (I2C-specific functions only)
//==============================================================================

extern "C" {

/**
 * @brief Initialize the HAL
 */
ATCA_STATUS hal_i2c_init(ATCAIface iface, ATCAIfaceCfg* cfg) {
    (void)iface;
    (void)cfg;

    // CI2C is already initialized externally and passed via hal_ci2c_set_instance()
    if (s_pI2c == nullptr || !s_pI2c->bIsValid()) {
        return ATCA_COMM_FAIL;
    }

    return ATCA_SUCCESS;
}

/**
 * @brief Post-initialization (optional)
 */
ATCA_STATUS hal_i2c_post_init(ATCAIface iface) {
    (void)iface;
    return ATCA_SUCCESS;
}

/**
 * @brief Send data to device
 */
ATCA_STATUS hal_i2c_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) {
    if (s_pI2c == nullptr) {
        return ATCA_COMM_FAIL;
    }

    ATCAIfaceCfg* cfg = atgetifacecfg(iface);
    if (cfg == nullptr) {
        return ATCA_BAD_PARAM;
    }

    uint8_t l_addr = cfg->atcai2c.address >> 1;  // CryptoAuthLib uses 8-bit address

    // ATECC608 protocol: send word_address byte first, then data
    // Build complete message: [word_address] + [data]
    uint8_t l_buffer[256];
    l_buffer[0] = word_address;
    if (txlength > 0 && txdata != nullptr) {
        if (txlength > (int)(sizeof(l_buffer) - 1)) {
            return ATCA_INVALID_SIZE;
        }
        memcpy(&l_buffer[1], txdata, txlength);
    }

    int l_ret = s_pI2c->write(l_addr, l_buffer, txlength + 1, false, 100);
    if (l_ret != (txlength + 1)) {
        return ATCA_COMM_FAIL;
    }

    return ATCA_SUCCESS;
}

/**
 * @brief Receive data from device
 */
ATCA_STATUS hal_i2c_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) {
    (void)word_address;

    if (s_pI2c == nullptr || rxdata == nullptr || rxlength == nullptr) {
        return ATCA_COMM_FAIL;
    }

    ATCAIfaceCfg* cfg = atgetifacecfg(iface);
    if (cfg == nullptr) {
        return ATCA_BAD_PARAM;
    }

    uint8_t l_addr = cfg->atcai2c.address >> 1;  // CryptoAuthLib uses 8-bit address
    uint16_t l_readLen = *rxlength;

    int l_ret = s_pI2c->read(l_addr, rxdata, l_readLen, false, 100);
    if (l_ret < 0) {
        return ATCA_COMM_FAIL;
    }

    *rxlength = (uint16_t)l_ret;
    return ATCA_SUCCESS;
}

/**
 * @brief Control function for wake, idle, sleep
 */
ATCA_STATUS hal_i2c_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) {
    (void)param;
    (void)paramlen;

    if (s_pI2c == nullptr) {
        return ATCA_COMM_FAIL;
    }

    ATCAIfaceCfg* cfg = atgetifacecfg(iface);
    if (cfg == nullptr) {
        return ATCA_BAD_PARAM;
    }

    uint8_t l_addr = cfg->atcai2c.address >> 1;
    ATCA_STATUS l_status = ATCA_SUCCESS;

    switch (option) {
        case ATCA_HAL_CONTROL_WAKE: {
            // ATECC608 wake sequence:
            // 1. Hold SDA low for tWLO (60us min) - we use GPIO bit-bang
            // 2. Wait tWHI (1500us min) for device to wake
            // 3. Read wake response

            // Temporarily switch SDA to GPIO output and hold LOW
            gpio_set_function(s_sdaPin, GPIO_FUNC_SIO);
            gpio_set_dir(s_sdaPin, GPIO_OUT);
            gpio_put(s_sdaPin, 0);

            // Hold low for tWLO (60us min, use 100us for margin)
            CTimeout::delay_us(100);

            // Release SDA (back to I2C function)
            gpio_put(s_sdaPin, 1);
            gpio_set_function(s_sdaPin, GPIO_FUNC_I2C);

            // Wait tWHI (1500us min, use 2000us for margin)
            CTimeout::delay_us(2000);

            // Read wake response (4 bytes: 0x04, 0x11, 0x33, 0x43)
            uint8_t l_response[4] = {0};
            int l_ret = s_pI2c->read(l_addr, l_response, 4, false, 100);

            if (l_ret != 4) {
                l_status = ATCA_WAKE_FAILED;
            } else {
                // Check wake response signature
                const uint8_t l_expectedWake[4] = {0x04, 0x11, 0x33, 0x43};
                if (memcmp(l_response, l_expectedWake, 4) != 0) {
                    l_status = ATCA_WAKE_FAILED;
                }
            }
            break;
        }

        case ATCA_HAL_CONTROL_IDLE: {
            uint8_t l_idle = 0x02;  // Idle command
            s_pI2c->write(l_addr, &l_idle, 1, false, 10);
            break;
        }

        case ATCA_HAL_CONTROL_SLEEP: {
            uint8_t l_sleep = 0x01;  // Sleep command
            s_pI2c->write(l_addr, &l_sleep, 1, false, 10);
            break;
        }

        case 0x03:  // ATCA_HAL_CONTROL_SELECT
        case 0x04:  // ATCA_HAL_CONTROL_DESELECT
        case 0x05:  // ATCA_HAL_CONTROL_FLUSH
            // Not needed for I2C, just return success
            break;

        case 0x06: {  // ATCA_HAL_CONTROL_POWER
            // Power control - do wake sequence for I2C
            // ATECC608 needs SDA held low for tWLO (60us min), then wait tWHI (1500us min)

            // Switch SDA to GPIO output
            gpio_set_function(s_sdaPin, GPIO_FUNC_SIO);
            gpio_set_dir(s_sdaPin, GPIO_OUT);
            gpio_put(s_sdaPin, 0);

            // Hold SDA low for tWLO (60us min, use 150us)
            CTimeout::delay_us(150);

            // Release SDA high
            gpio_put(s_sdaPin, 1);

            // Switch back to I2C immediately
            gpio_set_function(s_sdaPin, GPIO_FUNC_I2C);

            // Wait tWHI (1500us min, use 3ms)
            CTimeout::delay_ms(3);

            // Try to read wake response
            uint8_t l_response[4] = {0};
            int l_ret = s_pI2c->read(l_addr, l_response, 4, false, 100);

            if (l_ret == 4) {
                const uint8_t l_expectedWake[4] = {0x04, 0x11, 0x33, 0x43};
                if (memcmp(l_response, l_expectedWake, 4) == 0) {
                    l_status = ATCA_SUCCESS;
                } else if (l_response[0] == 0x04) {
                    l_status = ATCA_SUCCESS;
                } else {
                    l_status = ATCA_WAKE_FAILED;
                }
            } else {
                l_status = ATCA_WAKE_FAILED;
            }
            break;
        }

        default:
            l_status = ATCA_BAD_PARAM;
            break;
    }

    return l_status;
}

/**
 * @brief Release HAL resources
 */
ATCA_STATUS hal_i2c_release(void* hal_data) {
    (void)hal_data;
    // CI2C is managed externally, nothing to release here
    return ATCA_SUCCESS;
}

//==============================================================================
// Delay functions required by CryptoAuthLib
//==============================================================================

void atca_delay_us(uint32_t delay) {
    CTimeout::delay_us(delay);
}

void atca_delay_ms(uint32_t delay) {
    CTimeout::delay_ms(delay);
}

void atca_delay_10us(uint32_t delay) {
    CTimeout::delay_us(delay * 10);
}

void hal_delay_us(uint32_t delay) {
    CTimeout::delay_us(delay);
}

void hal_delay_ms(uint32_t delay) {
    CTimeout::delay_ms(delay);
}

//==============================================================================
// Stubs for unused HALs (required by atca_hal.c tables)
//==============================================================================

// SPI stubs
ATCA_STATUS hal_spi_init(ATCAIface iface, ATCAIfaceCfg* cfg) { (void)iface; (void)cfg; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_spi_post_init(ATCAIface iface) { (void)iface; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_spi_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) { (void)iface; (void)word_address; (void)txdata; (void)txlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_spi_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) { (void)iface; (void)word_address; (void)rxdata; (void)rxlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_spi_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) { (void)iface; (void)option; (void)param; (void)paramlen; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_spi_release(void* hal_data) { (void)hal_data; return ATCA_UNIMPLEMENTED; }

// UART stubs
ATCA_STATUS hal_uart_init(ATCAIface iface, ATCAIfaceCfg* cfg) { (void)iface; (void)cfg; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_uart_post_init(ATCAIface iface) { (void)iface; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_uart_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) { (void)iface; (void)word_address; (void)txdata; (void)txlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_uart_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) { (void)iface; (void)word_address; (void)rxdata; (void)rxlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_uart_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) { (void)iface; (void)option; (void)param; (void)paramlen; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_uart_release(void* hal_data) { (void)hal_data; return ATCA_UNIMPLEMENTED; }

// SWI GPIO stubs
ATCA_STATUS hal_swi_gpio_init(ATCAIface iface, ATCAIfaceCfg* cfg) { (void)iface; (void)cfg; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_gpio_post_init(ATCAIface iface) { (void)iface; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_gpio_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) { (void)iface; (void)word_address; (void)txdata; (void)txlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_gpio_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) { (void)iface; (void)word_address; (void)rxdata; (void)rxlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_gpio_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) { (void)iface; (void)option; (void)param; (void)paramlen; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_gpio_release(void* hal_data) { (void)hal_data; return ATCA_UNIMPLEMENTED; }

// SWI UART stubs
ATCA_STATUS hal_swi_init(ATCAIface iface, ATCAIfaceCfg* cfg) { (void)iface; (void)cfg; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_post_init(ATCAIface iface) { (void)iface; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) { (void)iface; (void)word_address; (void)txdata; (void)txlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) { (void)iface; (void)word_address; (void)rxdata; (void)rxlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) { (void)iface; (void)option; (void)param; (void)paramlen; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_swi_release(void* hal_data) { (void)hal_data; return ATCA_UNIMPLEMENTED; }

// Kit stubs
ATCA_STATUS kit_init(ATCAIface iface, ATCAIfaceCfg* cfg) { (void)iface; (void)cfg; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS kit_post_init(ATCAIface iface) { (void)iface; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS kit_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) { (void)iface; (void)word_address; (void)txdata; (void)txlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS kit_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) { (void)iface; (void)word_address; (void)rxdata; (void)rxlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS kit_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) { (void)iface; (void)option; (void)param; (void)paramlen; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS kit_release(void* hal_data) { (void)hal_data; return ATCA_UNIMPLEMENTED; }

// HID stubs
ATCA_STATUS hal_kit_hid_init(ATCAIface iface, ATCAIfaceCfg* cfg) { (void)iface; (void)cfg; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_kit_hid_post_init(ATCAIface iface) { (void)iface; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_kit_hid_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) { (void)iface; (void)word_address; (void)txdata; (void)txlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_kit_hid_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) { (void)iface; (void)word_address; (void)rxdata; (void)rxlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_kit_hid_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) { (void)iface; (void)option; (void)param; (void)paramlen; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_kit_hid_release(void* hal_data) { (void)hal_data; return ATCA_UNIMPLEMENTED; }

// GPIO stubs
ATCA_STATUS hal_gpio_init(ATCAIface iface, ATCAIfaceCfg* cfg) { (void)iface; (void)cfg; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_gpio_post_init(ATCAIface iface) { (void)iface; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_gpio_send(ATCAIface iface, uint8_t word_address, uint8_t* txdata, int txlength) { (void)iface; (void)word_address; (void)txdata; (void)txlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_gpio_receive(ATCAIface iface, uint8_t word_address, uint8_t* rxdata, uint16_t* rxlength) { (void)iface; (void)word_address; (void)rxdata; (void)rxlength; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_gpio_control(ATCAIface iface, uint8_t option, void* param, size_t paramlen) { (void)iface; (void)option; (void)param; (void)paramlen; return ATCA_UNIMPLEMENTED; }
ATCA_STATUS hal_gpio_release(void* hal_data) { (void)hal_data; return ATCA_UNIMPLEMENTED; }

// Trace stub
ATCA_STATUS atca_trace_msg(ATCA_STATUS status, const char* msg) { (void)msg; return status; }

} // extern "C"
