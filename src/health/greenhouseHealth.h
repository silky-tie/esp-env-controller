#pragma once
#include "appGlobals.h"

// ── GreenhouseHealth ──────────────────────────────────────────
//  Aggregates individual PersistentFaults → single GreenhouseHealth enum.
//  Rules:
//    SYSTEM_ERROR  — WiFi or MQTT down
//    GH_ERROR      — any ERROR-level fault active
//    GH_WARNING    — any WARNING-level fault active
//    GH_OK         — nothing wrong
//
//  Severity assignment for each fault is done here.
//  Add new faults to evaluateGreenhouseHealth() as you add sensors.

GreenhouseHealth evaluateGreenhouseHealth();

// String helpers for MQTT/webpage
const char* ghHealthStr(GreenhouseHealth h);