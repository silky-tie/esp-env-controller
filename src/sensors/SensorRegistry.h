#pragma once
#include "appGlobals.h"

// ── SensorRegistry ────────────────────────────────────────────
//
//  Owns the sensor poll loop. Nodeconfig.cpp provides sensorSlots[] array.
//  Each slot's readFn() is called at its own pollIntervalMs cadence.
//  readFn should:
//    - update slot.value
//    - set slot.ok = true/false
//    - return true on success
//
// ─────────────────────────────────────────────────────────────

void processSensors();
// Call this every loop(). Polls each slot at its configured interval.