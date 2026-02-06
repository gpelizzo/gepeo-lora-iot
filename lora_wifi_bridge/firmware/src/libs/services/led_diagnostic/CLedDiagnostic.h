/**
 * @file CLedDiagnostic.h
 * @brief LED Diagnostic Service - Non-blocking pattern engine
 *
 * Features:
 * - Priority-based pattern system
 * - Predefined error patterns (Morse-like codes)
 * - Supports single LED (GPIO) and RGB (CDotStar)
 * - Non-blocking polling via update()
 * - No FreeRTOS dependency - uses CTimeout
 *
 * Usage:
 * 1. Create instance with LED pin or CDotStar pointer
 * 2. Call update() frequently from main loop
 * 3. Use setPattern() to start a pattern
 */

#ifndef CLED_DIAGNOSTIC_H
#define CLED_DIAGNOSTIC_H

#include <stdint.h>

// Forward declaration
class CDotStar;

//==============================================================================
// LED Color (RGB)
//==============================================================================

struct LedColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;

    // Predefined colors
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

//==============================================================================
// Pattern Structures
//==============================================================================

/**
 * @brief Single step in a pattern
 */
struct LedFlashStep {
    LedColor color;         // Color for this flash
    uint16_t on_time_ms;    // LED ON duration
    uint16_t off_time_ms;   // LED OFF duration (pause after)
};

/**
 * @brief Complete pattern definition
 */
struct LedPattern {
    const LedFlashStep* pSteps; // Array of flash steps
    uint8_t stepCount;          // Number of steps
    uint8_t repeatCount;        // Repeat count (0 = infinite)
    uint16_t cyclePauseMs;      // Pause between cycles
};

//==============================================================================
// Priority Levels
//==============================================================================

#define LED_PRIORITY_CRITICAL   255
#define LED_PRIORITY_HIGH       192
#define LED_PRIORITY_NORMAL     128
#define LED_PRIORITY_LOW        64
#define LED_PRIORITY_BACKGROUND 32

//==============================================================================
// Predefined Patterns (extern declarations)
//==============================================================================

// Critical (RED)
extern const LedPattern PATTERN_OOM;            // Fast red blink
extern const LedPattern PATTERN_HARDWARE_FAIL;  // Very fast red blink

// High Priority
extern const LedPattern PATTERN_RF_ERROR;       // Morse R (.-.) red
extern const LedPattern PATTERN_WIFI_ERROR;     // Morse W (.--) orange
extern const LedPattern PATTERN_CRYPTO_ERROR;   // Morse O (---) yellow

// WiFi Status (Gateway)
extern const LedPattern PATTERN_WIFI_CONNECTING;    // Double blink blue
extern const LedPattern PATTERN_WIFI_AUTH;          // Triple blink cyan
extern const LedPattern PATTERN_WIFI_OK;            // Slow green pulse

// Normal
extern const LedPattern PATTERN_CONFIG_ERROR;   // 2 orange flashes
extern const LedPattern PATTERN_TIMEOUT;        // Slow yellow flash

// Low Priority (Status)
extern const LedPattern PATTERN_HEARTBEAT;      // Double green pulse
extern const LedPattern PATTERN_ACTIVITY;       // Quick green flash
extern const LedPattern PATTERN_IDLE;           // LED off

// Special
extern const LedPattern PATTERN_BOOT;           // White flash
extern const LedPattern PATTERN_SETTINGS;       // Fast green blink

//==============================================================================
// CLedDiagnostic Class
//==============================================================================

class CLedDiagnostic {
public:
    /**
     * @brief Constructor for single LED (GPIO pin)
     * @param ledPin GPIO pin number
     */
    explicit CLedDiagnostic(uint8_t ledPin);

    /**
     * @brief Constructor for RGB LED (CDotStar)
     * @param pDotStar Pointer to CDotStar instance
     * @param brightness DotStar brightness (0-31)
     */
    CLedDiagnostic(CDotStar* pDotStar, uint8_t brightness = 15);

    /**
     * @brief Update state machine (call frequently from main loop)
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
    // State machine states
    enum class State {
        IDLE,
        LED_ON,
        LED_OFF,
        CYCLE_PAUSE
    };

    // Hardware type
    enum class HwType {
        SINGLE_LED,
        DOTSTAR_RGB
    };

    // Hardware
    HwType m_hwType;
    uint8_t m_ledPin;
    CDotStar* m_pDotStar;
    uint8_t m_brightness;

    // Pattern state
    const LedPattern* m_pCurrentPattern;
    uint8_t m_currentStep;
    uint8_t m_currentRepeat;
    uint8_t m_currentPriority;
    State m_state;

    // Timing
    uint32_t m_stateStartMs;
    uint32_t m_patternStartMs;
    uint32_t m_durationMs;

    // Internal methods
    void setColor(const LedColor& color);
    void ledOn(const LedColor& color);
    void ledOff();
    void advanceStep();
};

#endif // CLED_DIAGNOSTIC_H
