#include "vtask_led.h"
#include "config.h"
#include "CLedDiagnostic.h"
#include "CDotStar.h"
#include <stdint.h>

// Static instances
static CLedDiagnostic* s_pLedDiag = nullptr;
static CDotStar* s_pDotStar = nullptr;

CLedDiagnostic* vTaskLED_GetInstance() {
    return s_pLedDiag;
}

void vTaskLED(void* pvParameters) {
    // Get settings mode flag from parameter
    bool l_settingsMode = (bool)(uintptr_t)pvParameters;

    // Create DotStar RGB LED instance
    static CDotStar dotStar(PIN_DOTSTAR_CLK, PIN_DOTSTAR_DATA);
    s_pDotStar = &dotStar;

    // Create LED diagnostic instance with DotStar
    static CLedDiagnostic ledDiag(&dotStar, LED_BRIGHTNESS);
    s_pLedDiag = &ledDiag;

    // Start pattern based on mode
    if (l_settingsMode) {
        // Settings mode: fast blink to indicate configuration needed
        ledDiag.setPattern(&PATTERN_SETTINGS, LED_PRIORITY_HIGH);
    } else {
        // Normal mode: heartbeat
        ledDiag.setPattern(&PATTERN_HEARTBEAT, LED_PRIORITY_LOW);
    }

    while (true) {
        ledDiag.update();

        // Re-apply background pattern when no pattern is active
        if (!ledDiag.isActive()) {
            if (l_settingsMode) {
                ledDiag.setPattern(&PATTERN_SETTINGS, LED_PRIORITY_HIGH);
            } else {
                ledDiag.setPattern(&PATTERN_HEARTBEAT, LED_PRIORITY_LOW);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(LED_UPDATE_INTERVAL_MS));
    }
}
