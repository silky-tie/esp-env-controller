#include "sensor_flow.h"
#include "config/pins.h"
#include "config/appConfig.h"
#include <Preferences.h>

static volatile uint32_t s_pulseCount = 0;

void IRAM_ATTR flowISR() {
    s_pulseCount++;
}

static uint32_t s_lastPulseSnapshot = 0;
static uint32_t s_lastUpdateMs = 0;
static float s_lpm = 0.0f;
static float s_totalLitres = 0.0f;
static float s_dailyLitres = 0.0f;

// Calibration
static float    s_pulsesPerLitre    = 450.0f;
static bool     s_calActive         = false;
static uint32_t s_calStartPulses    = 0;

void flowSetup(uint8_t pin, float pulsesPerLitre) {
    s_pulsesPerLitre = pulsesPerLitre;
    pinMode(pin, INPUT);
    attachInterrupt(digitalPinToInterrupt(pin), flowISR, RISING);
    Serial.println("[Flow] Meter on pin " + String(pin));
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
    s_lpm = pulsesPerSec / ((s_pulsesPerLitre) / 60.0f);

    float litresThisWindow = delta / s_pulsesPerLitre;
    s_totalLitres += litresThisWindow;
    s_dailyLitres += litresThisWindow;

    s_lastPulseSnapshot = pulses;
    s_lastUpdateMs = now;
}

float flowGetLPM() {return s_lpm;}
float flowGetTotalLitres() {return s_totalLitres;}
float flowGetDailyLitres() {return s_dailyLitres;}
void flowResetDaily() {s_dailyLitres = 0.0f;}
void flowResetTotals() {
    s_totalLitres = 0.0f;
    s_dailyLitres = 0.0f;
}
bool flowIsActive() {return s_lpm > 0.05f; }

void flowSaveToPrefs(Preferences& prefs) {
    prefs.putFloat("flow_tot_l", s_totalLitres);
    prefs.putFloat("flow_day_l", s_dailyLitres);
}

void flowLoadFromPrefs(Preferences& prefs) {
    s_totalLitres = prefs.getFloat("flow_tot_l", 0.0f);
    s_dailyLitres = prefs.getFloat("flow_day_l", 0.0f);
}

// Calibration
void flowCalStart() {
    noInterrupts();
    s_calStartPulses = s_pulseCount;
    interrupts();
    s_calActive = true;
    Serial.println("[Flow] cal started");
}

uint32_t flowCalPulseCount() {
    if (!s_calActive) return 0;
    noInterrupts();
    uint32_t p = s_pulseCount;
    interrupts();
    return p - s_calStartPulses;
}

float flowCalFinish(float knownLitres) {
    uint32_t counted = flowCalPulseCount();
    s_calActive = false;

    if (knownLitres <= 0 || counted < 10) {
        Serial.println("[Flow] Cal invalid - too few pulses or bad volume");
        return s_pulsesPerLitre; // unchanged
    }

    float ppl = counted / knownLitres;
    s_pulsesPerLitre = ppl;

    appCfg.flowPulsesPerLitre = ppl;
    cfgSave(appCfg);

    Serial.printf("[Flow] Cal complete: %d pulses / %.2fL = %.1f PPL\n",
                  counted, knownLitres, ppl);
    return ppl;
}