#include "TouchSensor.h"
#include "GlobalState.h"

// ============================================
// TOUCH SENSOR
// ============================================

bool checkTouchSensor() {
    bool currentReading = digitalRead(TOUCH_PIN);
    
    // Debouncing logic
    if (currentReading != lastTouchState) {
        touchDebounceStart = millis();
        touchStable = false;
        lastTouchState = currentReading;
    } else if (!touchStable && (millis() - touchDebounceStart >= TOUCH_DEBOUNCE_TIME)) {
        touchStable = true;
        if (currentReading == HIGH) {
            DEBUG_PRINTLN("[TOUCH] Touch sensor activated!");
            return true;
        }
    }
    
    return false;
}