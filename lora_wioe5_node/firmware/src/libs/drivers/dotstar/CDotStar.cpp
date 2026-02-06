/**
 * @file    CDotStar.cpp
 * @brief   DotStar (APA102) RGB LED driver implementation for STM32
 */

#include "CDotStar.hpp"

/*===========================================================================*/
/*                          Constructor                                      */
/*===========================================================================*/

CDotStar::CDotStar(GPIO_TypeDef* clkPort, uint16_t clkPin,
                   GPIO_TypeDef* dataPort, uint16_t dataPin)
    : m_clkPort(clkPort)
    , m_clkPin(clkPin)
    , m_dataPort(dataPort)
    , m_dataPin(dataPin)
    , m_valid(false)
    , m_red(0)
    , m_green(0)
    , m_blue(0)
    , m_brightness(31)
{
}

/*===========================================================================*/
/*                          Public Methods                                   */
/*===========================================================================*/

bool CDotStar::init()
{
    if (m_clkPort == nullptr || m_dataPort == nullptr) {
        return false;
    }

    /* Enable GPIO clocks */
    if (m_clkPort == GPIOA || m_dataPort == GPIOA) {
        __HAL_RCC_GPIOA_CLK_ENABLE();
    }
    if (m_clkPort == GPIOB || m_dataPort == GPIOB) {
        __HAL_RCC_GPIOB_CLK_ENABLE();
    }

    GPIO_InitTypeDef GPIO_InitStruct{};

    /* Initialize CLK pin */
    GPIO_InitStruct.Pin = m_clkPin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(m_clkPort, &GPIO_InitStruct);
    HAL_GPIO_WritePin(m_clkPort, m_clkPin, GPIO_PIN_RESET);

    /* Initialize DATA pin */
    GPIO_InitStruct.Pin = m_dataPin;
    HAL_GPIO_Init(m_dataPort, &GPIO_InitStruct);
    HAL_GPIO_WritePin(m_dataPort, m_dataPin, GPIO_PIN_RESET);

    /* Turn off LED */
    off();
    show();

    m_valid = true;
    return true;
}

void CDotStar::setColor(uint8_t r, uint8_t g, uint8_t b)
{
    m_red = r;
    m_green = g;
    m_blue = b;
}

void CDotStar::setBrightness(uint8_t brightness)
{
    m_brightness = (brightness > 31) ? 31 : brightness;
}

void CDotStar::setRGB(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    setColor(r, g, b);
    setBrightness(brightness);
}

void CDotStar::setPreset(Color color, uint8_t brightness)
{
    uint32_t rgb = static_cast<uint32_t>(color);
    m_red = (rgb >> 16) & 0xFF;
    m_green = (rgb >> 8) & 0xFF;
    m_blue = rgb & 0xFF;
    setBrightness(brightness);
}

void CDotStar::setColorHSV(uint16_t hue, uint8_t sat, uint8_t val)
{
    uint8_t r, g, b;
    hsvToRgb(hue, sat, val, &r, &g, &b);
    setColor(r, g, b);
}

void CDotStar::off()
{
    m_red = 0;
    m_green = 0;
    m_blue = 0;
}

void CDotStar::show()
{
    if (!m_valid) return;

    startFrame();
    ledFrame(m_red, m_green, m_blue, m_brightness);
    endFrame();
}

/*===========================================================================*/
/*                          APA102 Protocol                                  */
/*===========================================================================*/

void CDotStar::startFrame()
{
    /* Start frame: 32 bits of 0 */
    writeByte(0x00);
    writeByte(0x00);
    writeByte(0x00);
    writeByte(0x00);
}

void CDotStar::endFrame()
{
    /* End frame: 32 bits of 1 */
    writeByte(0xFF);
    writeByte(0xFF);
    writeByte(0xFF);
    writeByte(0xFF);
}

void CDotStar::ledFrame(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    /* LED frame format:
     * Byte 0: 111BBBBB (3 '1' bits + 5 brightness bits)
     * Byte 1: Blue
     * Byte 2: Green
     * Byte 3: Red
     */
    uint8_t brightnessByte = 0xE0 | (brightness & 0x1F);

    writeByte(brightnessByte);
    writeByte(b);
    writeByte(g);
    writeByte(r);
}

void CDotStar::writeByte(uint8_t byte)
{
    for (int8_t i = 7; i >= 0; i--) {
        writeBit(byte & (1 << i));
    }
}

void CDotStar::writeBit(bool bit)
{
    /* APA102 samples data on rising edge of clock */
    clockLow();
    if (bit) {
        dataHigh();
    } else {
        dataLow();
    }
    clockHigh();
}

/*===========================================================================*/
/*                          GPIO Helpers                                     */
/*===========================================================================*/

void CDotStar::clockHigh()
{
    HAL_GPIO_WritePin(m_clkPort, m_clkPin, GPIO_PIN_SET);
}

void CDotStar::clockLow()
{
    HAL_GPIO_WritePin(m_clkPort, m_clkPin, GPIO_PIN_RESET);
}

void CDotStar::dataHigh()
{
    HAL_GPIO_WritePin(m_dataPort, m_dataPin, GPIO_PIN_SET);
}

void CDotStar::dataLow()
{
    HAL_GPIO_WritePin(m_dataPort, m_dataPin, GPIO_PIN_RESET);
}

/*===========================================================================*/
/*                          HSV to RGB Conversion                            */
/*===========================================================================*/

void CDotStar::hsvToRgb(uint16_t hue, uint8_t sat, uint8_t val,
                        uint8_t* pR, uint8_t* pG, uint8_t* pB)
{
    hue = hue % 360;

    if (sat == 0) {
        *pR = *pG = *pB = val;
        return;
    }

    uint8_t region = hue / 60;
    uint8_t remainder = (hue % 60) * 255 / 60;

    uint8_t p = (val * (255 - sat)) / 255;
    uint8_t q = (val * (255 - ((sat * remainder) / 255))) / 255;
    uint8_t t = (val * (255 - ((sat * (255 - remainder)) / 255))) / 255;

    switch (region) {
        case 0:
            *pR = val; *pG = t; *pB = p;
            break;
        case 1:
            *pR = q; *pG = val; *pB = p;
            break;
        case 2:
            *pR = p; *pG = val; *pB = t;
            break;
        case 3:
            *pR = p; *pG = q; *pB = val;
            break;
        case 4:
            *pR = t; *pG = p; *pB = val;
            break;
        default:
            *pR = val; *pG = p; *pB = q;
            break;
    }
}
