/**
 * @file    CDotStar.hpp
 * @brief   DotStar (APA102) RGB LED driver for STM32
 *
 * Bit-bang SPI driver for APA102 DotStar LEDs.
 * Pins configurable via constructor.
 */

#ifndef CDOTSTAR_HPP
#define CDOTSTAR_HPP

#include "stm32wlxx_hal.h"
#include <cstdint>

/**
 * @brief DotStar (APA102) RGB LED driver
 *
 * Controls APA102 LEDs using bit-bang SPI protocol.
 * Supports single LED with configurable CLK and DATA pins.
 */
class CDotStar {
public:
    /**
     * @brief Predefined colors (RGB format: 0xRRGGBB)
     */
    enum class Color : uint32_t {
        OFF     = 0x000000,
        RED     = 0xFF0000,
        GREEN   = 0x00FF00,
        BLUE    = 0x0000FF,
        YELLOW  = 0xFFFF00,
        CYAN    = 0x00FFFF,
        MAGENTA = 0xFF00FF,
        WHITE   = 0xFFFFFF,
        ORANGE  = 0xFF8000,
        PURPLE  = 0x800080,
        PINK    = 0xFF69B4
    };

    /**
     * @brief Constructor
     * @param clkPort GPIO port for clock
     * @param clkPin GPIO pin for clock
     * @param dataPort GPIO port for data
     * @param dataPin GPIO pin for data
     */
    CDotStar(GPIO_TypeDef* clkPort, uint16_t clkPin,
             GPIO_TypeDef* dataPort, uint16_t dataPin);

    /**
     * @brief Initialize GPIO pins
     * @return true if successful
     */
    bool init();

    /**
     * @brief Check if driver initialized successfully
     * @return true if ready to use
     */
    bool isValid() const { return m_valid; }

    /**
     * @brief Set LED color (RGB)
     * @param r Red (0-255)
     * @param g Green (0-255)
     * @param b Blue (0-255)
     */
    void setColor(uint8_t r, uint8_t g, uint8_t b);

    /**
     * @brief Set LED brightness
     * @param brightness 0-31 (0=off, 31=max)
     */
    void setBrightness(uint8_t brightness);

    /**
     * @brief Set color and brightness
     * @param r Red (0-255)
     * @param g Green (0-255)
     * @param b Blue (0-255)
     * @param brightness 0-31
     */
    void setRGB(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);

    /**
     * @brief Set predefined color
     * @param color Color preset
     * @param brightness 0-31, default 31
     */
    void setPreset(Color color, uint8_t brightness = 31);

    /**
     * @brief Set color using HSV
     * @param hue 0-359 degrees
     * @param sat Saturation 0-255
     * @param val Value/brightness 0-255
     */
    void setColorHSV(uint16_t hue, uint8_t sat, uint8_t val);

    /**
     * @brief Turn off LED
     */
    void off();

    /**
     * @brief Apply current color/brightness to LED
     */
    void show();

private:
    GPIO_TypeDef* m_clkPort;
    uint16_t      m_clkPin;
    GPIO_TypeDef* m_dataPort;
    uint16_t      m_dataPin;
    bool          m_valid;
    uint8_t       m_red;
    uint8_t       m_green;
    uint8_t       m_blue;
    uint8_t       m_brightness;

    /* APA102 protocol */
    void startFrame();
    void endFrame();
    void ledFrame(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
    void writeByte(uint8_t byte);
    void writeBit(bool bit);

    /* GPIO helpers */
    void clockHigh();
    void clockLow();
    void dataHigh();
    void dataLow();

    /* HSV conversion */
    static void hsvToRgb(uint16_t hue, uint8_t sat, uint8_t val,
                         uint8_t* pR, uint8_t* pG, uint8_t* pB);
};

#endif /* CDOTSTAR_HPP */
