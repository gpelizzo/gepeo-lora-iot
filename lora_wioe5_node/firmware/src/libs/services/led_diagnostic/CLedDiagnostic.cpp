/**
 * @file    CLedDiagnostic.cpp
 * @brief   LED Diagnostic Service implementation for STM32
 */

#include "CLedDiagnostic.hpp"

/*===========================================================================*/
/*                          Static Color Definitions                         */
/*===========================================================================*/

const LedColor LedColor::OFF     = {0, 0, 0};
const LedColor LedColor::RED     = {255, 0, 0};
const LedColor LedColor::GREEN   = {0, 255, 0};
const LedColor LedColor::BLUE    = {0, 0, 255};
const LedColor LedColor::YELLOW  = {255, 255, 0};
const LedColor LedColor::CYAN    = {0, 255, 255};
const LedColor LedColor::MAGENTA = {255, 0, 255};
const LedColor LedColor::WHITE   = {255, 255, 255};
const LedColor LedColor::ORANGE  = {255, 128, 0};

/*===========================================================================*/
/*                          Pattern Definitions                              */
/*===========================================================================*/

/* PATTERN_OOM: Fast blink (critical) */
static const LedFlashStep s_oomSteps[] = {
    { LedColor::RED, 100, 100 }
};
const LedPattern PATTERN_OOM = {
    s_oomSteps, 1, 0, 0
};

/* PATTERN_HARDWARE_FAIL: Very fast blink */
static const LedFlashStep s_hwFailSteps[] = {
    { LedColor::RED, 50, 50 }
};
const LedPattern PATTERN_HARDWARE_FAIL = {
    s_hwFailSteps, 1, 0, 0
};

/* PATTERN_RF_ERROR: Morse R (.-.) */
static const LedFlashStep s_rfSteps[] = {
    { LedColor::RED, 200, 200 },    /* Dot */
    { LedColor::RED, 600, 200 },    /* Dash */
    { LedColor::RED, 200, 1500 }    /* Dot + pause */
};
const LedPattern PATTERN_RF_ERROR = {
    s_rfSteps, 3, 0, 0
};

/* PATTERN_CRYPTO_ERROR: Morse O (---) */
static const LedFlashStep s_cryptoSteps[] = {
    { LedColor::YELLOW, 600, 200 },
    { LedColor::YELLOW, 600, 200 },
    { LedColor::YELLOW, 600, 1500 }
};
const LedPattern PATTERN_CRYPTO_ERROR = {
    s_cryptoSteps, 3, 0, 0
};

/* PATTERN_CONFIG_ERROR: 2 quick flashes */
static const LedFlashStep s_configSteps[] = {
    { LedColor::ORANGE, 150, 150 },
    { LedColor::ORANGE, 150, 2000 }
};
const LedPattern PATTERN_CONFIG_ERROR = {
    s_configSteps, 2, 0, 0
};

/* PATTERN_TIMEOUT: Slow flash */
static const LedFlashStep s_timeoutSteps[] = {
    { LedColor::YELLOW, 500, 2000 }
};
const LedPattern PATTERN_TIMEOUT = {
    s_timeoutSteps, 1, 0, 0
};

/* PATTERN_HEARTBEAT: Single flash every 10 seconds */
static const LedFlashStep s_heartbeatSteps[] = {
    { LedColor::GREEN, 100, 9900 }
};
const LedPattern PATTERN_HEARTBEAT = {
    s_heartbeatSteps, 1, 0, 0
};

/* PATTERN_ACTIVITY: Quick flash */
static const LedFlashStep s_activitySteps[] = {
    { LedColor::GREEN, 50, 3000 }
};
const LedPattern PATTERN_ACTIVITY = {
    s_activitySteps, 1, 0, 0
};

/* PATTERN_IDLE: LED off */
static const LedFlashStep s_idleSteps[] = {
    { LedColor::OFF, 1000, 0 }
};
const LedPattern PATTERN_IDLE = {
    s_idleSteps, 1, 1, 0
};

/* PATTERN_BOOT: Flash sequence */
static const LedFlashStep s_bootSteps[] = {
    { LedColor::WHITE, 200, 200 },
    { LedColor::WHITE, 200, 200 }
};
const LedPattern PATTERN_BOOT = {
    s_bootSteps, 2, 2, 0
};

/* PATTERN_SETTINGS: Fast blink (10 Hz) */
static const LedFlashStep s_settingsSteps[] = {
    { LedColor::GREEN, 50, 50 }
};
const LedPattern PATTERN_SETTINGS = {
    s_settingsSteps, 1, 0, 0
};

/*===========================================================================*/
/*                          CLedDiagnostic Implementation                    */
/*===========================================================================*/

CLedDiagnostic::CLedDiagnostic(GPIO_TypeDef* pPort, uint16_t pin)
    : m_pPort(pPort)
    , m_pin(pin)
    , m_pCurrentPattern(nullptr)
    , m_currentStep(0)
    , m_currentRepeat(0)
    , m_currentPriority(0)
    , m_state(State::IDLE)
    , m_stateStartMs(0)
    , m_patternStartMs(0)
    , m_durationMs(0)
{
    /* GPIO assumed already initialized in main */
    HAL_GPIO_WritePin(m_pPort, m_pin, GPIO_PIN_RESET);
}

void CLedDiagnostic::update()
{
    if (m_state == State::IDLE || m_pCurrentPattern == nullptr) {
        return;
    }

    uint32_t l_now = HAL_GetTick();
    uint32_t l_elapsed = l_now - m_stateStartMs;

    /* Check pattern duration */
    if (m_durationMs > 0) {
        uint32_t l_patternElapsed = l_now - m_patternStartMs;
        if (l_patternElapsed >= m_durationMs) {
            stopPattern();
            return;
        }
    }

    const LedFlashStep& l_step = m_pCurrentPattern->pSteps[m_currentStep];

    switch (m_state) {
        case State::LED_ON:
            if (l_elapsed >= l_step.on_time_ms) {
                ledOff();
                m_state = State::LED_OFF;
                m_stateStartMs = l_now;
            }
            break;

        case State::LED_OFF:
            if (l_elapsed >= l_step.off_time_ms) {
                advanceStep();
            }
            break;

        case State::CYCLE_PAUSE:
            if (l_elapsed >= m_pCurrentPattern->cyclePauseMs) {
                /* Start new cycle */
                m_currentStep = 0;
                ledOn(m_pCurrentPattern->pSteps[0].color);
                m_state = State::LED_ON;
                m_stateStartMs = l_now;
            }
            break;

        default:
            break;
    }
}

bool CLedDiagnostic::setPattern(const LedPattern* pPattern,
                                 uint8_t priority,
                                 uint32_t durationMs)
{
    if (pPattern == nullptr) {
        return false;
    }

    /* Check priority */
    if (m_state != State::IDLE && priority < m_currentPriority) {
        return false;  /* Lower priority, ignore */
    }

    /* Start new pattern */
    m_pCurrentPattern = pPattern;
    m_currentPriority = priority;
    m_currentStep = 0;
    m_currentRepeat = 0;
    m_durationMs = durationMs;

    uint32_t l_now = HAL_GetTick();
    m_patternStartMs = l_now;
    m_stateStartMs = l_now;

    /* Start first step */
    if (pPattern->stepCount > 0) {
        ledOn(pPattern->pSteps[0].color);
        m_state = State::LED_ON;
    }

    return true;
}

void CLedDiagnostic::stopPattern()
{
    ledOff();
    m_state = State::IDLE;
    m_pCurrentPattern = nullptr;
    m_currentPriority = 0;
}

bool CLedDiagnostic::isActive() const
{
    return (m_state != State::IDLE);
}

const LedPattern* CLedDiagnostic::getCurrentPattern() const
{
    return m_pCurrentPattern;
}

void CLedDiagnostic::setColor(const LedColor& color)
{
    /* Single LED: ON if any color component > 0 */
    bool l_on = (color.r > 0) || (color.g > 0) || (color.b > 0);
    HAL_GPIO_WritePin(m_pPort, m_pin, l_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void CLedDiagnostic::ledOn(const LedColor& color)
{
    setColor(color);
}

void CLedDiagnostic::ledOff()
{
    setColor(LedColor::OFF);
}

void CLedDiagnostic::advanceStep()
{
    m_currentStep++;

    /* Check if cycle complete */
    if (m_currentStep >= m_pCurrentPattern->stepCount) {
        m_currentStep = 0;
        m_currentRepeat++;

        /* Check if all repeats done */
        if (m_pCurrentPattern->repeatCount > 0 &&
            m_currentRepeat >= m_pCurrentPattern->repeatCount) {
            /* Pattern complete */
            stopPattern();
            return;
        }

        /* Check for cycle pause */
        if (m_pCurrentPattern->cyclePauseMs > 0) {
            m_state = State::CYCLE_PAUSE;
            m_stateStartMs = HAL_GetTick();
            return;
        }
    }

    /* Start next step */
    uint32_t l_now = HAL_GetTick();
    ledOn(m_pCurrentPattern->pSteps[m_currentStep].color);
    m_state = State::LED_ON;
    m_stateStartMs = l_now;
}
