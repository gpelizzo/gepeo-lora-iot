/**
 * @file CDotStar.cpp
 * @brief DotStar (APA102) RGB LED driver implementation
 */

#include "CDotStar.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"

CDotStar::CDotStar(uint8_t pinClk, uint8_t pinData)
    : m_pinClk(pinClk)
    , m_pinData(pinData)
    , m_valid(false)
    , m_red(0)
    , m_green(0)
    , m_blue(0)
    , m_brightness(31)
{
    // Initialize CLK pin
    gpio_init(m_pinClk);
    gpio_set_dir(m_pinClk, GPIO_OUT);
    gpio_put(m_pinClk, 0);

    // Initialize DATA pin
    gpio_init(m_pinData);
    gpio_set_dir(m_pinData, GPIO_OUT);
    gpio_put(m_pinData, 0);

    // Turn off LED
    off();

    m_valid = true;
}

bool CDotStar::isValid() const {
    return m_valid;
}

void CDotStar::setColor(uint8_t r, uint8_t g, uint8_t b) {
    m_red = r;
    m_green = g;
    m_blue = b;
}

void CDotStar::setBrightness(uint8_t brightness) {
    m_brightness = (brightness > 31) ? 31 : brightness;
}

void CDotStar::setRGB(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness) {
    setColor(r, g, b);
    setBrightness(brightness);
}

void CDotStar::setPreset(Color color, uint8_t brightness) {
    uint32_t rgb = static_cast<uint32_t>(color);
    m_red = (rgb >> 16) & 0xFF;
    m_green = (rgb >> 8) & 0xFF;
    m_blue = rgb & 0xFF;
    setBrightness(brightness);
}

void CDotStar::setColorHSV(uint16_t hue, uint8_t sat, uint8_t val) {
    uint8_t r, g, b;
    hsvToRgb(hue, sat, val, &r, &g, &b);
    setColor(r, g, b);
}

void CDotStar::off() {
    m_red = 0;
    m_green = 0;
    m_blue = 0;
}

void CDotStar::show() {
    if (!m_valid) return;

    startFrame();
    ledFrame(m_red, m_green, m_blue, m_brightness);
    endFrame();
}

//==============================================================================
// APA102 Protocol
//==============================================================================

void CDotStar::startFrame() {
    // Start frame: 32 bits of 0
    writeByte(0x00);
    writeByte(0x00);
    writeByte(0x00);
    writeByte(0x00);
}

void CDotStar::endFrame() {
    // End frame: 32 bits of 1
    writeByte(0xFF);
    writeByte(0xFF);
    writeByte(0xFF);
    writeByte(0xFF);
}

void CDotStar::ledFrame(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness) {
    // LED frame format:
    // Byte 0: 111BBBBB (3 '1' bits + 5 brightness bits)
    // Byte 1: Blue
    // Byte 2: Green
    // Byte 3: Red
    uint8_t l_brightnessByte = 0xE0 | (brightness & 0x1F);

    writeByte(l_brightnessByte);
    writeByte(b);
    writeByte(g);
    writeByte(r);
}

void CDotStar::writeByte(uint8_t byte) {
    for (int8_t i = 7; i >= 0; i--) {
        writeBit(byte & (1 << i));
    }
}

void CDotStar::writeBit(bool bit) {
    // APA102 samples data on rising edge of clock
    clockLow();
    if (bit) {
        dataHigh();
    } else {
        dataLow();
    }
    clockHigh();
}

//==============================================================================
// GPIO Helpers
//==============================================================================

void CDotStar::clockHigh() {
    gpio_put(m_pinClk, 1);
}

void CDotStar::clockLow() {
    gpio_put(m_pinClk, 0);
}

void CDotStar::dataHigh() {
    gpio_put(m_pinData, 1);
}

void CDotStar::dataLow() {
    gpio_put(m_pinData, 0);
}

//==============================================================================
// HSV to RGB Conversion
//==============================================================================

void CDotStar::hsvToRgb(uint16_t hue, uint8_t sat, uint8_t val,
                         uint8_t* pR, uint8_t* pG, uint8_t* pB) {
    hue = hue % 360;

    if (sat == 0) {
        *pR = *pG = *pB = val;
        return;
    }

    uint8_t l_region = hue / 60;
    uint8_t l_remainder = (hue % 60) * 255 / 60;

    uint8_t l_p = (val * (255 - sat)) / 255;
    uint8_t l_q = (val * (255 - ((sat * l_remainder) / 255))) / 255;
    uint8_t l_t = (val * (255 - ((sat * (255 - l_remainder)) / 255))) / 255;

    switch (l_region) {
        case 0:
            *pR = val; *pG = l_t; *pB = l_p;
            break;
        case 1:
            *pR = l_q; *pG = val; *pB = l_p;
            break;
        case 2:
            *pR = l_p; *pG = val; *pB = l_t;
            break;
        case 3:
            *pR = l_p; *pG = l_q; *pB = val;
            break;
        case 4:
            *pR = l_t; *pG = l_p; *pB = val;
            break;
        default:
            *pR = val; *pG = l_p; *pB = l_q;
            break;
    }
}
