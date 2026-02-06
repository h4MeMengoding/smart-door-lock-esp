#include "StateMachine.h"
#include "GlobalState.h"
#include "TouchSensor.h"
#include "RFIDReader.h"
#include "CardManager.h"
#include "BuzzerController.h"
#include "DoorController.h"

// ============================================
// STATE MACHINE
// ============================================

void handleStateIdle() {
    // Check touch sensor
    if (checkTouchSensor()) {
        DEBUG_PRINTLN("\n[STATE] Touch sensor pressed -> UNLOCK");
        playBuzzerPattern(PATTERN_TOUCH_EXIT);
        unlockDoor();
        currentState = STATE_UNLOCK;
        lastEvent = "Touch sensor exit";
        return;
    }
    
    // Check RFID
    byte uid[UID_MAX_SIZE];
    byte size;
    
    if (readCard(uid, &size)) {
        if (isNewCardScan(uid, size)) {
            lastCardUID = uidToString(uid, size);
            DEBUG_PRINTF("\n[STATE] Card detected: %s\n", lastCardUID.c_str());
            currentState = STATE_AUTH_CHECK;
            stateStartTime = millis();
        }
    }
}

void handleStateAuthCheck() {
    byte uid[UID_MAX_SIZE];
    byte size;
    
    // Copy last scanned card
    size = lastScannedSize;
    for (byte i = 0; i < size; i++) {
        uid[i] = lastScannedUID[i];
    }
    
    // Check if master card
    if (isMasterCard(uid, size)) {
        DEBUG_PRINTLN("[AUTH] Master card detected -> REGISTRATION_MODE");
        playBuzzerPattern(PATTERN_ENTER_REG_MODE);
        currentState = STATE_REGISTRATION_MODE;
        stateStartTime = millis();
        lastActivityTime = millis();
        lastEvent = "Master card - Registration mode";
        return;
    }
    
    // Check if registered user card
    if (isCardRegistered(uid, size)) {
        DEBUG_PRINTLN("[AUTH] Valid user card -> UNLOCK");
        playBuzzerPattern(PATTERN_VALID_CARD);
        unlockDoor();
        currentState = STATE_UNLOCK;
        lastEvent = "Valid card: " + lastCardUID;
        return;
    }
    
    // Invalid card
    DEBUG_PRINTLN("[AUTH] Invalid card -> IDLE");
    playBuzzerPattern(PATTERN_INVALID_CARD);
    currentState = STATE_IDLE;
    lastEvent = "Invalid card: " + lastCardUID;
}

void handleStateUnlock() {
    unsigned long elapsed = millis() - stateStartTime;
    
    if (elapsed >= UNLOCK_DURATION) {
        DEBUG_PRINTLN("[STATE] Unlock timeout -> IDLE");
        lockDoor();
        currentState = STATE_IDLE;
    }
}

void handleStateRegistrationMode() {
    // Check timeout
    if (millis() - lastActivityTime >= REGISTRATION_TIMEOUT) {
        DEBUG_PRINTLN("[STATE] Registration mode timeout -> IDLE");
        playBuzzerPattern(PATTERN_TIMEOUT_EXIT);
        currentState = STATE_IDLE;
        lastEvent = "Registration mode timeout";
        return;
    }
    
    // Check touch sensor for manual exit
    if (checkTouchSensor()) {
        DEBUG_PRINTLN("[STATE] Touch sensor pressed, exiting registration mode -> IDLE");
        playBuzzerPattern(PATTERN_EXIT_REG_MODE);
        currentState = STATE_IDLE;
        lastEvent = "Registration mode exited (touch)";
        return;
    }
    
    // Check for card tap
    byte uid[UID_MAX_SIZE];
    byte size;
    
    if (readCard(uid, &size)) {
        if (isNewCardScan(uid, size)) {
            lastActivityTime = millis();
            String cardStr = uidToString(uid, size);
            
            // Check if master card - exit registration mode
            if (isMasterCard(uid, size)) {
                DEBUG_PRINTLN("[REG] Master card tapped, exiting registration mode -> IDLE");
                playBuzzerPattern(PATTERN_EXIT_REG_MODE);
                currentState = STATE_IDLE;
                lastEvent = "Registration mode exited (master card)";
                return;
            }
            
            // Check if card already registered
            if (isCardRegistered(uid, size)) {
                // Remove card
                DEBUG_PRINTF("[REG] Removing card: %s\n", cardStr.c_str());
                if (removeCardFromNVS(uid, size)) {
                    playBuzzerPattern(PATTERN_REMOVE_SUCCESS);
                    lastEvent = "Card removed: " + cardStr;
                } else {
                    playBuzzerPattern(PATTERN_INVALID_CARD);
                    lastEvent = "Failed to remove card";
                }
            } else {
                // Add card
                DEBUG_PRINTF("[REG] Adding card: %s\n", cardStr.c_str());
                if (addCardToNVS(uid, size)) {
                    playBuzzerPattern(PATTERN_ADD_SUCCESS);
                    lastEvent = "Card added: " + cardStr;
                } else {
                    playBuzzerPattern(PATTERN_INVALID_CARD);
                    lastEvent = "Card storage full";
                }
            }
        }
    }
}
