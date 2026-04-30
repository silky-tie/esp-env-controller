#pragma once
#include "appGlobals.h"

// ── HealthMonitor ─────────────────────────────────────────────
//  Iterates healthRules[] each cycle.
//  For each rule:
//    - gates on slot->ok (skips rule if sensor is failed)
//    - applies hysteresis via PersistentFault
//    - fires EVT_x_FAULT / EVT_x_RECOVERED on edge transitions
//
//  Rules are defined in nodeConfig.cpp alongside the sensors they reference.

void processHealthRules();

// Utility: evaluate a single persistent fault.
// Returns true = OK (no active fault), false = fault active.
bool evaluatePersistentFault(PersistentFault& fault, bool rawOK, const char* detail);