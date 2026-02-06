#include "LEDController.h"
#include "GlobalState.h"

// ============================================
// LED CONTROLLER
// ============================================

void updateLED() {
    unsigned long interval;
    
    switch (currentState) {
        case STATE_IDLE:
            interval = LED_BLINK_IDLE;
            break;
        case STATE_REGISTRATION_MODE:
            interval = LED_BLINK_REG_MODE;
            break;
        case STATE_ERROR:
            interval = LED_BLINK_ERROR;
            break;
        case STATE_UNLOCK:
            // LED stays on during unlock
            return;
        default:
            return;
    }
    
    if (millis() - lastLedToggle >= interval) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState);
        lastLedToggle = millis();
    }
}
