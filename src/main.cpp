/*
 * ========================================
 * SMART DOOR LOCK SYSTEM
 * ========================================
 * ESP32-based door lock with RFID authentication
 * Touch sensor exit, master card management
 * WiFi monitoring
 * 
 * Hardware:
 * - ESP32 DevKit V1 (30-pin)
 * - MFRC522 RFID Reader
 * - Solenoid Lock 12V via Relay
 * - Touch Sensor TTP223B
 * - Active Buzzer
 * 
 * Author: Smart Door Lock Project
 * Date: February 2026
 * ========================================
 */

#include <Arduino.h>
#include <ArduinoOTA.h>
#include "config.h"
#include "GlobalState.h"
#include "CardManager.h"
#include "RFIDReader.h"
#include "BuzzerController.h"
#include "LEDController.h"
#include "DoorController.h"
#include "TouchSensor.h"
#include "WiFiManager.h"
#include "StateMachine.h"

// ============================================
// SETUP
// ============================================

void setup() {
    // Initialize serial
    Serial.begin(SERIAL_BAUD_RATE);
    delay(500);
    
    DEBUG_PRINTLN("\n\n========================================");
    DEBUG_PRINTLN("    SMART DOOR LOCK SYSTEM");
    DEBUG_PRINTLN("========================================\n");
    
    systemStartTime = millis();
    
    // Initialize pins
    DEBUG_PRINTLN("[INIT] Configuring GPIO pins...");
    pinMode(BUZZER_PIN, OUTPUT);
    pinMode(RELAY_PIN, OUTPUT);
    pinMode(LED_PIN, OUTPUT);
    pinMode(TOUCH_PIN, INPUT_PULLDOWN);
    
    digitalWrite(BUZZER_PIN, LOW);
    
    // Initialize relay to LOCKED state
    #if RELAY_INVERTED_LOGIC
        digitalWrite(RELAY_PIN, HIGH);  // HIGH = locked (inverted logic)
        DEBUG_PRINTLN("[INIT] Relay initialized: INVERTED logic (HIGH=locked)");
    #else
        digitalWrite(RELAY_PIN, LOW);   // LOW = locked (normal logic)
        DEBUG_PRINTLN("[INIT] Relay initialized: NORMAL logic (LOW=locked)");
    #endif
    
    digitalWrite(LED_PIN, LOW);
    
    DEBUG_PRINTLN("[INIT] GPIO pins configured");
    
    // Initialize NVS
    initNVS();
    loadCardsFromNVS();
    
    // Initialize RFID
    if (!initRFID()) {
        DEBUG_PRINTLN("[INIT] WARNING: Continuing without RFID");
        currentState = STATE_ERROR;
    }
    
    // Initialize WiFi
    setupWiFi();
    setupOTA();
    setupWebServer();
    
    // System ready
    DEBUG_PRINTLN("\n========================================");
    DEBUG_PRINTLN(" SYSTEM READY");
    DEBUG_PRINTLN("========================================");
    DEBUG_PRINTF("State: %s\n", "IDLE");
    DEBUG_PRINTF("Registered cards: %d/%d\n", userCardCount, MAX_USER_CARDS);
    DEBUG_PRINTF("WiFi: %s\n", wifiConnected ? "Connected" : "Offline");
    if (wifiConnected) {
        DEBUG_PRINTF("Dashboard: http://%s\n", WiFi.localIP().toString().c_str());
    }
    DEBUG_PRINTLN("========================================\n");
    
    currentState = STATE_IDLE;
    lastEvent = "System ready";
}

// ============================================
// MAIN LOOP
// ============================================

void loop() {
    // Handle OTA update (prioritas tertinggi)
    if (wifiConnected) {
        ArduinoOTA.handle();
    }
    
    // Jika OTA sedang berlangsung, skip semua logic lain
    if (otaInProgress) {
        return;
    }
    
    // Yield dulu untuk WiFi/AsyncWebServer background tasks
    yield();
    
    // Update non-blocking components
    updateBuzzer();
    if (currentState != STATE_UNLOCK) {
        updateLED();
    }
    
    // State machine
    switch (currentState) {
        case STATE_IDLE:
            handleStateIdle();
            break;
            
        case STATE_AUTH_CHECK:
            handleStateAuthCheck();
            break;
            
        case STATE_UNLOCK:
            handleStateUnlock();
            break;
            
        case STATE_REGISTRATION_MODE:
            handleStateRegistrationMode();
            break;
            
        case STATE_ERROR:
            // Stay in error state, manual reset required
            break;
    }
    
    // Delay kecil untuk prevent watchdog timeout + stabilkan loop
    delay(10);
}
