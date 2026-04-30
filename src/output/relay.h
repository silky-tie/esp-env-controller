#pragma once
#include "appGlobals.h"

// ── Relay / Solenoid ──────────────────────────────────────────
//  Phase 1: manual control only (web + MQTT command).
//  Phase 2: automation layer (time-based / soil-based) sits above this.
//
//  Safety: RELAY_MAX_ON_MS hard cutoff in timings.h.
//  If relay has been on longer than that, it cuts off and fires an event.

void setupRelay();
void relayOn (const char* reason = "manual");   // turns relay on
void relayOff(const char* reason = "manual");   // turns relay off
void loopRelay();   // call every loop() — enforces safety cutoff

bool        relayIsOn();
const char* relayStateStr();   // "ON" / "OFF" for MQTT