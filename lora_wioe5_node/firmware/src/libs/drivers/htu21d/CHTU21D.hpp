/**
 * @file    CHTU21D.hpp
 * @brief   HTU21D Temperature and Humidity sensor driver
 */

#ifndef CHTU21D_HPP
#define CHTU21D_HPP

#include <cstdint>

/* Forward declaration */
class CI2C;

/*===========================================================================*/
/*                          HTU21D Constants                                 */
/*===========================================================================*/

/* HTU21D_SENSOR_ADDRESS defined in define.h */

/* Commands */
#define HTU21D_CMD_TRIG_TEMP_HOLD   0xE3    /* Trigger temperature, hold master */
#define HTU21D_CMD_TRIG_HUM_HOLD    0xE5    /* Trigger humidity, hold master */
#define HTU21D_CMD_TRIG_TEMP_NOHOLD 0xF3    /* Trigger temperature, no hold */
#define HTU21D_CMD_TRIG_HUM_NOHOLD  0xF5    /* Trigger humidity, no hold */
#define HTU21D_CMD_WRITE_USER_REG   0xE6    /* Write user register */
#define HTU21D_CMD_READ_USER_REG    0xE7    /* Read user register */
#define HTU21D_CMD_SOFT_RESET       0xFE    /* Soft reset */

/* Timing */
#define HTU21D_RESET_DELAY_MS       15
#define HTU21D_TEMP_MEASURE_MS      50      /* Max measurement time */
#define HTU21D_HUM_MEASURE_MS       16      /* Max measurement time */

/* User register bits */
#define HTU21D_RES_12_14            0x00    /* RH 12bit, Temp 14bit (default) */
#define HTU21D_RES_8_12             0x01    /* RH 8bit, Temp 12bit */
#define HTU21D_RES_10_13            0x80    /* RH 10bit, Temp 13bit */
#define HTU21D_RES_11_11            0x81    /* RH 11bit, Temp 11bit */
#define HTU21D_HEATER_ENABLE        0x04    /* On-chip heater enable */

/*===========================================================================*/
/*                          CHTU21D Class                                    */
/*===========================================================================*/

class CHTU21D {
public:
    /**
     * @brief Measurement data structure
     */
    struct Measurements {
        float temperature;  /* Temperature in degrees Celsius */
        float humidity;     /* Relative humidity in % */
    };

    /**
     * @brief Constructor
     * @param pI2c Pointer to initialized I2C instance
     */
    explicit CHTU21D(CI2C* pI2c);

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
     * @brief Read temperature
     * @param pTemp Output: temperature in Celsius
     * @return true if successful
     */
    bool readTemperature(float* pTemp);

    /**
     * @brief Read humidity
     * @param pHum Output: relative humidity in %
     * @return true if successful
     */
    bool readHumidity(float* pHum);

    /**
     * @brief Read all measurements
     * @param pData Output: temperature and humidity
     * @return true if successful
     */
    bool readAll(Measurements* pData);

    /**
     * @brief Set resolution
     * @param resolution HTU21D_RES_xxx constant
     */
    bool setResolution(uint8_t resolution);

private:
    CI2C*   m_pI2c;
    bool    m_initialized;

    bool sendCommand(uint8_t cmd);
    bool readMeasurement(uint8_t cmd, uint16_t* pRawValue, uint8_t delayMs);
    bool checkCrc(uint16_t value, uint8_t crc);
};

#endif /* CHTU21D_HPP */
