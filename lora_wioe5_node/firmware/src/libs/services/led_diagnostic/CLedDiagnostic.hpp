/**
 * @file    CLedDiagnostic.hpp
 * @brief   LED Diagnostic Service - Non-blocking pattern engine
 * @note    Adapted from LORA_WIFI_Bridge for STM32 single LED
 *
 * Features:
 * - Priority-based pattern system
 * - Predefined error patterns (Morse-like codes)
 * - Single LED GPIO support
 * - Non-blocking polling via update()
 *
 * Usage:
 * 1. Create instance with GPIO port and pin
 * 2. Call update() frequently (every 10ms recommended)
 * 3. Use setPattern() to start a pattern
 */

#ifndef CLED_DIAGNOSTIC_HPP
#define CLED_DIAGNOSTIC_HPP

#include <cstdint>
#include "stm32wlxx_hal.h"

/*===========================================================================*/
/*                          LED Color (for pattern compatibility)            */
/*===========================================================================*/

struct LedColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;

    /* Predefined colors - converted to ON/OFF for single LED */
    static const LedColor OFF;
    static const LedColor RED;
    static const LedColor GREEN;
    static const LedColor BLUE;
    static const LedColor YELLOW;
    static const LedColor CYAN;
    static const LedColor MAGENTA;
    static const LedColor WHITE;
    static const LedColor ORANGE;
};

/*===========================================================================*/
/*                          Pattern Structures                               */
/*===========================================================================*/

/**
 * @brief Single step in a pattern
 */
struct LedFlashStep {
    LedColor color;         /* Color for this flash (ON if any > 0) */
    uint16_t on_time_ms;    /* LED ON duration */
    uint16_t off_time_ms;   /* LED OFF duration (pause after) */
};

/**
 * @brief Complete pattern definition
 */
struct LedPattern {
    const LedFlashStep* pSteps; /* Array of flash steps */
    uint8_t stepCount;          /* Number of steps */
    uint8_t repeatCount;        /* Repeat count (0 = infinite) */
    uint16_t cyclePauseMs;      /* Pause between cycles */
};

/*===========================================================================*/
/*                          Priority Levels                                  */
/*===========================================================================*/

#define LED_PRIORITY_CRITICAL   255
#define LED_PRIORITY_HIGH       192
#define LED_PRIORITY_NORMAL     128
#define LED_PRIORITY_LOW        64
#define LED_PRIORITY_BACKGROUND 32

/*===========================================================================*/
/*                          Predefined Patterns                              */
/*===========================================================================*/

/* Critical (RED) */
extern const LedPattern PATTERN_OOM;            /* Fast blink */
extern const LedPattern PATTERN_HARDWARE_FAIL;  /* Very fast blink */

/* High Priority */
extern const LedPattern PATTERN_RF_ERROR;       /* Morse R (.-.) */
extern const LedPattern PATTERN_CRYPTO_ERROR;   /* Morse O (---) */

/* Normal */
extern const LedPattern PATTERN_CONFIG_ERROR;   /* 2 quick flashes */
extern const LedPattern PATTERN_TIMEOUT;        /* Slow flash */

/* Low Priority (Status) */
extern const LedPattern PATTERN_HEARTBEAT;      /* Double pulse */
extern const LedPattern PATTERN_ACTIVITY;       /* Quick flash */
extern const LedPattern PATTERN_IDLE;           /* LED off */

/* Special */
extern const LedPattern PATTERN_BOOT;           /* Flash sequence */
extern const LedPattern PATTERN_SETTINGS;       /* Fast blink (10 Hz) */

/*===========================================================================*/
/*                          CLedDiagnostic Class                             */
/*===========================================================================*/

class CLedDiagnostic {
public:
    /**
     * @brief Constructor for single LED (GPIO pin)
     * @param pPort GPIO port (e.g., GPIOB)
     * @param pin GPIO pin (e.g., GPIO_PIN_5)
     */
    CLedDiagnostic(GPIO_TypeDef* pPort, uint16_t pin);

    /**
     * @brief Update state machine (call frequently)
     * @note Non-blocking, returns immediately
     */
    void update();

    /**
     * @brief Start a pattern
     * @param pPattern Pattern to execute
     * @param priority Priority level (higher can interrupt lower)
     * @param durationMs Max duration (0 = infinite)
     * @return true if pattern started (priority >= current)
     */
    bool setPattern(const LedPattern* pPattern,
                    uint8_t priority = LED_PRIORITY_NORMAL,
                    uint32_t durationMs = 0);

    /**
     * @brief Stop current pattern
     */
    void stopPattern();

    /**
     * @brief Check if pattern is active
     */
    bool isActive() const;

    /**
     * @brief Get current pattern
     */
    const LedPattern* getCurrentPattern() const;

private:
    /* State machine states */
    enum class State {
        IDLE,
        LED_ON,
        LED_OFF,
        CYCLE_PAUSE
    };

    /* Hardware */
    GPIO_TypeDef* m_pPort;
    uint16_t m_pin;

    /* Pattern state */
    const LedPattern* m_pCurrentPattern;
    uint8_t m_currentStep;
    uint8_t m_currentRepeat;
    uint8_t m_currentPriority;
    State m_state;

    /* Timing */
    uint32_t m_stateStartMs;
    uint32_t m_patternStartMs;
    uint32_t m_durationMs;

    /* Internal methods */
    void setColor(const LedColor& color);
    void ledOn(const LedColor& color);
    void ledOff();
    void advanceStep();
};

#endif /* CLED_DIAGNOSTIC_HPP */
