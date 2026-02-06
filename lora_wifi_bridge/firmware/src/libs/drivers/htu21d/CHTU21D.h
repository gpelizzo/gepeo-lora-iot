/**
 * @file CHTU21D.h
 * @brief HTU21D Temperature and Humidity sensor driver for RP2350
 *
 * Temperature and humidity sensor (no pressure).
 * Uses CI2C for I2C communication.
 */

#ifndef CHTU21D_H
#define CHTU21D_H

#include <stdint.h>
#include <stddef.h>

// Forward declaration
class CI2C;

//==============================================================================
// HTU21D Command Codes
//==============================================================================

#define HTU21D_CMD_TEMP_HOLD        0xE3    ///< Trigger Temperature Measurement (Hold Master)
#define HTU21D_CMD_HUM_HOLD         0xE5    ///< Trigger Humidity Measurement (Hold Master)
#define HTU21D_CMD_TEMP_NOHOLD      0xF3    ///< Trigger Temperature Measurement (No Hold Master)
#define HTU21D_CMD_HUM_NOHOLD       0xF5    ///< Trigger Humidity Measurement (No Hold Master)
#define HTU21D_CMD_WRITE_USER_REG   0xE6    ///< Write User Register
#define HTU21D_CMD_READ_USER_REG    0xE7    ///< Read User Register
#define HTU21D_CMD_SOFT_RESET       0xFE    ///< Soft Reset

//==============================================================================
// HTU21D User Register Bits
//==============================================================================

#define HTU21D_USER_REG_RESOLUTION_MASK     0x81    ///< Resolution bits (bit 7 and bit 0)
#define HTU21D_USER_REG_RES_12_14           0x00    ///< RH 12-bit, Temp 14-bit
#define HTU21D_USER_REG_RES_8_12            0x01    ///< RH 8-bit, Temp 12-bit
#define HTU21D_USER_REG_RES_10_13           0x80    ///< RH 10-bit, Temp 13-bit
#define HTU21D_USER_REG_RES_11_11           0x81    ///< RH 11-bit, Temp 11-bit
#define HTU21D_USER_REG_HEATER_EN           0x04    ///< On-chip heater enable
#define HTU21D_USER_REG_DISABLE_OTP         0x02    ///< Disable OTP reload

//==============================================================================
// CHTU21D Class
//==============================================================================

class CHTU21D {
public:
    /**
     * @brief Measurement data structure
     */
    struct Measurements {
        float temperature;  ///< Temperature in degrees Celsius
        float humidity;     ///< Relative humidity in %
        float pressure;     ///< Always 0.0f (not supported by HTU21D)
    };

    /**
     * @brief Sensor settings structure
     */
    struct Settings {
        uint8_t resolution;     ///< Resolution setting (HTU21D_USER_REG_RES_*)
        bool heater_enabled;    ///< Enable on-chip heater
    };

    /**
     * @brief Constructor
     * @param pI2c Pointer to initialized I2C instance
     * @param i2cAddr I2C address (default 0x40)
     */
    CHTU21D(CI2C* pI2c, uint8_t i2cAddr);

    /**
     * @brief Initialize HTU21D
     * @return true if successful
     */
    bool init();

    /**
     * @brief Check if initialized
     */
    bool isInitialized() const { return m_initialized; }

    /**
     * @brief Soft reset the sensor
     */
    bool reset();

    /**
     * @brief Configure sensor settings
     */
    bool configure(const Settings* pSettings);

    /**
     * @brief Read all measurements (temperature and humidity)
     */
    bool readAll(Measurements* pData);

    /**
     * @brief Read temperature only
     */
    bool readTemperature(float* pTemperature);

    /**
     * @brief Read humidity only
     */
    bool readHumidity(float* pHumidity);

    /**
     * @brief Read user register
     */
    bool readUserRegister(uint8_t* pValue);

    /**
     * @brief Get default settings
     */
    static void getDefaultSettings(Settings* pSettings);

private:
    CI2C* m_pI2c;
    uint8_t m_i2cAddr;
    bool m_initialized;

    bool sendCommand(uint8_t cmd);
    bool readMeasurement(uint8_t cmd, uint16_t* pRawValue);
    bool verifyCrc(uint8_t msb, uint8_t lsb, uint8_t crc);

    float convertTemperature(uint16_t rawT);
    float convertHumidity(uint16_t rawH);
};

#endif // CHTU21D_H
