#pragma once
#include "appGlobals.h"

// ── Soil Moisture Sensor (Analog Capacitive) ──────────────────
//  Reads raw ADC on PIN_SOIL_MOISTURE, maps to 0–100% moisture.
//  Calibration constants below — adjust for your specific sensor.
//
//  STATUS: STUBBED — set ENABLE_SOIL true in main.cpp to activate.

constexpr uint8_t SOIL_AVG_SAMPLES = 8; // ~40s window at 5s poll rate

void setupSoil();
bool readSoil(SensorSlot& slot, uint8_t pin, int adcDry, int adcWet);

int  soilReadRaw(uint8_t pin);
 
bool validateSoilMoisture(float val);