#pragma once
#include "appGlobals.h"

// ── Soil Moisture Sensor (Analog Capacitive) ──────────────────
//  Reads raw ADC on PIN_SOIL_MOISTURE, maps to 0–100% moisture.
//  Calibration constants below — adjust for your specific sensor.
//
//  STATUS: STUBBED — set ENABLE_SOIL true in main.cpp to activate.

void setupSoil();
bool readSoil(SensorSlot& slot);       // returns moisture 0.0–100.0
bool validateSoilMoisture(float val);

// ── Calibration ───────────────────────────────────────────────
//  Read ADC when sensor is DRY (in air)   → set SOIL_ADC_DRY
//  Read ADC when sensor is WET (in water) → set SOIL_ADC_WET
constexpr int SOIL_ADC_DRY = 2800;  // ~dry air reading
constexpr int SOIL_ADC_WET = 1900;  // ~submerged reading