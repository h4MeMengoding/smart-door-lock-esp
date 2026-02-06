#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#include <Arduino.h>

// ============================================
// STATE MACHINE
// ============================================

void handleStateIdle();
void handleStateAuthCheck();
void handleStateUnlock();
void handleStateRegistrationMode();

#endif // STATE_MACHINE_H
