#include "sensor_flow.h"
#include "config/pins.h"

static volatile uint32_t s_pulseCount = 0;

void IRAM_ATTR flowISR() {
    s_pulseCount++;
}

static uint32_t s_lastPulseSnapshot = 0;
static uint32_t s_lastUpdateMs = 0;
static float s_lpm = 0.0f;
static float s_totalLitres = 0.0f;
static float s_dailyLitres = 0.0f;

void flowSetup() {
    pinMode(PIN_FLOW_METRE, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_FLOW_METRE), flowISR, RISING);
    Serial.println("[Flow] Meter on pin " + String(PIN_FLOW_METRE));
}

void flowUpdate() {
    const uint32_t WINDOW_MS = 1000;
    uint32_t now = millis();

    if (now - s_lastUpdateMs < WINDOW_MS) return;

    noInterrupts();  // ensure atomic read of pulse count and snapshot
    uint32_t pulses = s_pulseCount;
    interrupts();

    uint32_t delta = pulses - s_lastPulseSnapshot;
    float elapsedMS = now - s_lastUpdateMs;

    // Convert pulses to litres
    float pulsesPerSec = delta / (elapsedMS / 1000.0f);
    s_lpm = pulsesPerSec / ((FLOW_PULSES_PER_LITRE) / 60.0f);

    float litresThisWindow = delta / FLOW_PULSES_PER_LITRE;
    s_totalLitres += litresThisWindow;
    s_dailyLitres += litresThisWindow;

    s_lastPulseSnapshot = pulses;
    s_lastUpdateMs = now;
}

float flowGetLPM() {return s_lpm;}
float flowGetTotalLitres() {return s_totalLitres;}
float flowGetDailyLitres() {return s_dailyLitres;}
void flowResetDaily() {s_dailyLitres = 0.0f;}