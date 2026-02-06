/**
 * @file CLedDiagnostic.cpp
 * @brief LED Diagnostic Service implementation
 */

#include "CLedDiagnostic.h"
#include "CTimeout.h"
#include "CDotStar.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"

//==============================================================================
// Static Color Definitions
//==============================================================================

const LedColor LedColor::OFF     = {0, 0, 0};
const LedColor LedColor::RED     = {255, 0, 0};
const LedColor LedColor::GREEN   = {0, 255, 0};
const LedColor LedColor::BLUE    = {0, 0, 255};
const LedColor LedColor::YELLOW  = {255, 255, 0};
const LedColor LedColor::CYAN    = {0, 255, 255};
const LedColor LedColor::MAGENTA = {255, 0, 255};
const LedColor LedColor::WHITE   = {255, 255, 255};
const LedColor LedColor::ORANGE  = {255, 128, 0};

//==============================================================================
// Pattern Definitions
//==============================================================================

// PATTERN_OOM: Fast red blink (critical)
static const LedFlashStep s_oomSteps[] = {
    { LedColor::RED, 100, 100 }
};
const LedPattern PATTERN_OOM = {
    s_oomSteps, 1, 0, 0
};

// PATTERN_HARDWARE_FAIL: Very fast red blink
static const LedFlashStep s_hwFailSteps[] = {
    { LedColor::RED, 50, 50 }
};
const LedPattern PATTERN_HARDWARE_FAIL = {
    s_hwFailSteps, 1, 0, 0
};

// PATTERN_RF_ERROR: Morse R (.-.) in red
static const LedFlashStep s_rfSteps[] = {
    { LedColor::RED, 200, 200 },    // Dot
    { LedColor::RED, 600, 200 },    // Dash
    { LedColor::RED, 200, 1500 }    // Dot + pause
};
const LedPattern PATTERN_RF_ERROR = {
    s_rfSteps, 3, 0, 0
};

// PATTERN_WIFI_ERROR: Morse W (.--) in orange
static const LedFlashStep s_wifiSteps[] = {
    { LedColor::ORANGE, 200, 200 },    // Dot
    { LedColor::ORANGE, 600, 200 },    // Dash
    { LedColor::ORANGE, 600, 1500 }    // Dash + pause
};
const LedPattern PATTERN_WIFI_ERROR = {
    s_wifiSteps, 3, 0, 0
};

// PATTERN_CRYPTO_ERROR: Morse O (---) in yellow
static const LedFlashStep s_cryptoSteps[] = {
    { LedColor::YELLOW, 600, 200 },
    { LedColor::YELLOW, 600, 200 },
    { LedColor::YELLOW, 600, 1500 }
};
const LedPattern PATTERN_CRYPTO_ERROR = {
    s_cryptoSteps, 3, 0, 0
};

// PATTERN_WIFI_CONNECTING: Double blink (connecting to WiFi)
static const LedFlashStep s_wifiConnectingSteps[] = {
    { LedColor::BLUE, 150, 150 },
    { LedColor::BLUE, 150, 800 }
};
const LedPattern PATTERN_WIFI_CONNECTING = {
    s_wifiConnectingSteps, 2, 0, 0
};

// PATTERN_WIFI_AUTH: Triple blink (authenticating with API)
static const LedFlashStep s_wifiAuthSteps[] = {
    { LedColor::CYAN, 100, 100 },
    { LedColor::CYAN, 100, 100 },
    { LedColor::CYAN, 100, 800 }
};
const LedPattern PATTERN_WIFI_AUTH = {
    s_wifiAuthSteps, 3, 0, 0
};

// PATTERN_WIFI_OK: 3 green pulses then stop (let heartbeat take over)
static const LedFlashStep s_wifiOkSteps[] = {
    { LedColor::GREEN, 200, 800 }
};
const LedPattern PATTERN_WIFI_OK = {
    s_wifiOkSteps, 1, 3, 0  // 3 repeats = ~3 seconds confirmation
};

// PATTERN_CONFIG_ERROR: 2 quick orange flashes
static const LedFlashStep s_configSteps[] = {
    { LedColor::ORANGE, 150, 150 },
    { LedColor::ORANGE, 150, 2000 }
};
const LedPattern PATTERN_CONFIG_ERROR = {
    s_configSteps, 2, 0, 0
};

// PATTERN_TIMEOUT: Slow yellow flash
static const LedFlashStep s_timeoutSteps[] = {
    { LedColor::YELLOW, 500, 2000 }
};
const LedPattern PATTERN_TIMEOUT = {
    s_timeoutSteps, 1, 0, 0
};

// PATTERN_HEARTBEAT: Single green flash every 10 seconds
static const LedFlashStep s_heartbeatSteps[] = {
    { LedColor::GREEN, 100, 9900 }
};
const LedPattern PATTERN_HEARTBEAT = {
    s_heartbeatSteps, 1, 0, 0
};

// PATTERN_ACTIVITY: Quick green flash
static const LedFlashStep s_activitySteps[] = {
    { LedColor::GREEN, 50, 3000 }
};
const LedPattern PATTERN_ACTIVITY = {
    s_activitySteps, 1, 0, 0
};

// PATTERN_IDLE: LED off
static const LedFlashStep s_idleSteps[] = {
    { LedColor::OFF, 1000, 0 }
};
const LedPattern PATTERN_IDLE = {
    s_idleSteps, 1, 1, 0
};

// PATTERN_BOOT: White flash
static const LedFlashStep s_bootSteps[] = {
    { LedColor::WHITE, 200, 300 },
    { LedColor::WHITE, 200, 300 }
};
const LedPattern PATTERN_BOOT = {
    s_bootSteps, 2, 2, 0
};

// PATTERN_SETTINGS: Fast green blink (10 Hz)
static const LedFlashStep s_settingsSteps[] = {
    { LedColor::GREEN, 50, 50 }
};
const LedPattern PATTERN_SETTINGS = {
    s_settingsSteps, 1, 0, 0
};

//==============================================================================
// CLedDiagnostic Implementation
//==============================================================================

CLedDiagnostic::CLedDiagnostic(uint8_t ledPin)
    : m_hwType(HwType::SINGLE_LED)
    , m_ledPin(ledPin)
    , m_pDotStar(nullptr)
    , m_brightness(31)
    , m_pCurrentPattern(nullptr)
    , m_currentStep(0)
    , m_currentRepeat(0)
    , m_currentPriority(0)
    , m_state(State::IDLE)
    , m_stateStartMs(0)
    , m_patternStartMs(0)
    , m_durationMs(0)
{
    // Initialize GPIO
    gpio_init(m_ledPin);
    gpio_set_dir(m_ledPin, GPIO_OUT);
    gpio_put(m_ledPin, 0);
}

CLedDiagnostic::CLedDiagnostic(CDotStar* pDotStar, uint8_t brightness)
    : m_hwType(HwType::DOTSTAR_RGB)
    , m_ledPin(0)
    , m_pDotStar(pDotStar)
    , m_brightness(brightness)
    , m_pCurrentPattern(nullptr)
    , m_currentStep(0)
    , m_currentRepeat(0)
    , m_currentPriority(0)
    , m_state(State::IDLE)
    , m_stateStartMs(0)
    , m_patternStartMs(0)
    , m_durationMs(0)
{
}

void CLedDiagnostic::update() {
    if (m_state == State::IDLE || m_pCurrentPattern == nullptr) {
        return;
    }

    uint32_t l_now = CTimeout::getMillis();
    uint32_t l_elapsed = l_now - m_stateStartMs;

    // Check pattern duration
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
                // Start new cycle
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
                                 uint32_t durationMs) {
    if (pPattern == nullptr) {
        return false;
    }

    // Check priority
    if (m_state != State::IDLE && priority < m_currentPriority) {
        return false;  // Lower priority, ignore
    }

    // Start new pattern
    m_pCurrentPattern = pPattern;
    m_currentPriority = priority;
    m_currentStep = 0;
    m_currentRepeat = 0;
    m_durationMs = durationMs;

    uint32_t l_now = CTimeout::getMillis();
    m_patternStartMs = l_now;
    m_stateStartMs = l_now;

    // Start first step
    if (pPattern->stepCount > 0) {
        ledOn(pPattern->pSteps[0].color);
        m_state = State::LED_ON;
    }

    return true;
}

void CLedDiagnostic::stopPattern() {
    ledOff();
    m_state = State::IDLE;
    m_pCurrentPattern = nullptr;
    m_currentPriority = 0;
}

bool CLedDiagnostic::isActive() const {
    return (m_state != State::IDLE);
}

const LedPattern* CLedDiagnostic::getCurrentPattern() const {
    return m_pCurrentPattern;
}

void CLedDiagnostic::setColor(const LedColor& color) {
    if (m_hwType == HwType::SINGLE_LED) {
        // Single LED: ON if any component > 0
        bool l_on = (color.r > 0) || (color.g > 0) || (color.b > 0);
        gpio_put(m_ledPin, l_on ? 1 : 0);
    } else if (m_hwType == HwType::DOTSTAR_RGB && m_pDotStar != nullptr) {
        m_pDotStar->setRGB(color.r, color.g, color.b, m_brightness);
        m_pDotStar->show();
    }
}

void CLedDiagnostic::ledOn(const LedColor& color) {
    setColor(color);
}

void CLedDiagnostic::ledOff() {
    setColor(LedColor::OFF);
}

void CLedDiagnostic::advanceStep() {
    m_currentStep++;

    // Check if cycle complete
    if (m_currentStep >= m_pCurrentPattern->stepCount) {
        m_currentStep = 0;
        m_currentRepeat++;

        // Check if all repeats done
        if (m_pCurrentPattern->repeatCount > 0 &&
            m_currentRepeat >= m_pCurrentPattern->repeatCount) {
            // Pattern complete
            stopPattern();
            return;
        }

        // Check for cycle pause
        if (m_pCurrentPattern->cyclePauseMs > 0) {
            m_state = State::CYCLE_PAUSE;
            m_stateStartMs = CTimeout::getMillis();
            return;
        }
    }

    // Start next step
    uint32_t l_now = CTimeout::getMillis();
    ledOn(m_pCurrentPattern->pSteps[m_currentStep].color);
    m_state = State::LED_ON;
    m_stateStartMs = l_now;
}
