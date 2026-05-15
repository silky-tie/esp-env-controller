#pragma once
#include <Arduino.h>

#define FLOW_PULSES_PER_LITRE 450.0f

void flowSetup(uint8_t pin, float pulsesPerLitre);
void flowUpdate();
float flowGetLPM();
float flowGetTotalLitres();
void flowResetTotal();
float flowGetDailyLitres();
bool flowIsActive();

// Calibration
void        flowCalStart();
uint32_t    flowCalPulseCount();
float       flowCalFinish(float knownLitres);