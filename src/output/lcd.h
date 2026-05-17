#pragma once
#include <Arduino.h>

// ── Lifecycle ─────────────────────────────────────────────────
bool lcdSetup();
void loopLCD();

// ── Called from relay or mist controller when watering starts/ends
void lcdNotifyWateringStart(uint8_t zone);
void lcdNotifyWateringEnd(uint8_t zone);