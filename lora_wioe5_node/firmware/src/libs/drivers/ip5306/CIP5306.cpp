/**
 * @file    CIP5306.cpp
 * @brief   IP5306 battery monitor driver implementation
 */

#include "CIP5306.hpp"
#include "define.h"
#include "CDebug.hpp"

#if IP5306_ENABLED

/*===========================================================================*/
/*                          Singleton Instance                               */
/*===========================================================================*/

CIP5306& CIP5306::getInstance()
{
    static CIP5306 instance;
    return instance;
}

/*===========================================================================*/
/*                          Public Methods                                   */
/*===========================================================================*/

bool CIP5306::init()
{
    if (m_initialized) {
        return true;
    }

    /* Enable GPIO clock */
    IP5306_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct{};

    /* Configure LED1 pin (PB13) as input - external pull-up present */
    GPIO_InitStruct.Pin = IP5306_LED1_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;  /* External pull-up */
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(IP5306_LED1_PORT, &GPIO_InitStruct);

    /* Configure LED2 pin (PB15) as input - external pull-up present */
    GPIO_InitStruct.Pin = IP5306_LED2_PIN;
    HAL_GPIO_Init(IP5306_LED2_PORT, &GPIO_InitStruct);

    m_initialized = true;
    m_state = BatteryState::UNKNOWN;
    m_led1History = 0;
    m_led2History = 0;
    m_sampleIndex = 0;
    m_pendingState = BatteryState::UNKNOWN;
    m_pendingCount = 0;

    return true;
}

void CIP5306::update()
{
    if (!m_initialized) {
        return;
    }

    /* Sample current LED states */
    bool led1On = readLed1();
    bool led2On = readLed2();

    /* Update history (shift left, add new sample as LSB) */
    m_led1History = (m_led1History << 1) | (led1On ? 1 : 0);
    m_led2History = (m_led2History << 1) | (led2On ? 1 : 0);

    m_sampleIndex++;

    /* Wait for enough samples before determining state */
    if (m_sampleIndex >= SAMPLE_COUNT) {
        detectState();
    }
}

const char* CIP5306::getStateString() const
{
    switch (m_state) {
        case BatteryState::CHARGING:    return "CHARGING";
        case BatteryState::CHARGED:     return "CHARGED";
        case BatteryState::DISCHARGING: return "DISCHARGING";
        case BatteryState::LOW_BATTERY: return "LOW_BATTERY";
        default:                        return "UNKNOWN";
    }
}

uint8_t CIP5306::getInstantBatteryLevel() const
{
    if (!m_initialized) {
        return 0;  /* Unknown -> assume critical */
    }

    bool led2On = readLed2();  /* D2 = >25% threshold */
    bool led1On = readLed1();  /* D1 = >3% threshold */

    if (led2On) {
        return 2;  /* RF_BATTERY_OK: >25% */
    } else if (led1On) {
        return 1;  /* RF_BATTERY_LOW: 3-25% */
    } else {
        return 0;  /* RF_BATTERY_CRITICAL: <3% */
    }
}

/*===========================================================================*/
/*                          Private Methods                                  */
/*===========================================================================*/

bool CIP5306::readLed1() const
{
    /* Active LOW: pin LOW = LED ON */
    return (HAL_GPIO_ReadPin(IP5306_LED1_PORT, IP5306_LED1_PIN) == GPIO_PIN_RESET);
}

bool CIP5306::readLed2() const
{
    /* Active LOW: pin LOW = LED ON */
    return (HAL_GPIO_ReadPin(IP5306_LED2_PORT, IP5306_LED2_PIN) == GPIO_PIN_RESET);
}

void CIP5306::detectState()
{
    /* Count ON samples in history (popcount) */
    uint8_t led1Count = 0;
    uint8_t led2Count = 0;
    uint8_t hist1 = m_led1History;
    uint8_t hist2 = m_led2History;

    for (int i = 0; i < 8; i++) {
        led1Count += (hist1 & 1);
        led2Count += (hist2 & 1);
        hist1 >>= 1;
        hist2 >>= 1;
    }

    /* Determine state based on LED patterns:
     *
     * IP5306 2-LED mode - relaxed thresholds for noisy signals:
     * Compare relative activity of LED1 vs LED2
     */

    BatteryState detectedState = m_state;  /* Default: keep current */

    /* LED1 dominant = charging side, LED2 dominant = discharging side */
    if (led1Count >= 7 && led2Count <= 2) {
        /* LED1 steady ON, LED2 off -> Fully charged */
        detectedState = BatteryState::CHARGED;
    } else if (led1Count <= 1 && led2Count >= 7) {
        /* LED1 off, LED2 steady ON -> Discharging */
        detectedState = BatteryState::DISCHARGING;
    } else if (led1Count <= 1 && led2Count >= 2) {
        /* LED1 off, LED2 active -> Low battery */
        detectedState = BatteryState::LOW_BATTERY;
    } else if (led1Count >= 2) {
        /* LED1 active (any amount) -> Charging or no battery */
        detectedState = BatteryState::CHARGING;
    }

    /* Hysteresis: require consistent detections before changing state */
    if (detectedState == m_state) {
        /* Already in this state - reset pending */
        m_pendingState = m_state;
        m_pendingCount = 0;
    } else if (detectedState == m_pendingState) {
        /* Same pending state - increment counter */
        m_pendingCount++;
        if (m_pendingCount >= HYSTERESIS_COUNT) {
            /* Stable new state - commit change */
            BatteryState prevState = m_state;
            m_state = detectedState;
            m_pendingCount = 0;

            /* Debug: print on state change */
            char stateChar = '?';
            switch (m_state) {
                case BatteryState::CHARGING:    stateChar = 'C'; break;
                case BatteryState::CHARGED:     stateChar = 'F'; break;
                case BatteryState::DISCHARGING: stateChar = 'D'; break;
                case BatteryState::LOW_BATTERY: stateChar = 'L'; break;
                default: break;
            }
            (void)prevState;
            DBG_PRINTF("IP5306: ->%c\r\n", stateChar);
        }
    } else {
        /* New pending state - start counting */
        m_pendingState = detectedState;
        m_pendingCount = 1;
    }
}

#endif /* IP5306_ENABLED */
