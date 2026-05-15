#pragma once
#include <Arduino.h>

#define FLOW_PULSES_PER_LITRE 450.0f

void flowSetup();
void flowUpdate();
float flowGetLPM();
float flowGetTotalLitres();
void flowResetTotal();
float flowGetDailyLitres();