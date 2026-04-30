#pragma once
#include "appGlobals.h"

void setupBME280();

// readFn compatible with SensorSlot — updates slot.value
// For BME280 3 values; three separate SensorSlots
// each with their own readFn that reads from the cached result.
//
// Pattern:
//   bme_readAll() called by the first slot's readFn, caches all 3 values
//   Other slots just copy from cache.

bool readBME_Temp    (SensorSlot& slot);  // °C
bool readBME_Humidity(SensorSlot& slot);  // %RH
bool readBME_Pressure(SensorSlot& slot);  // hPa

// Validate helpers (used by HealthRules)
bool validateBMETemp    (float val);
bool validateBMEHumidity(float val);
bool validateBMEPressure(float val);