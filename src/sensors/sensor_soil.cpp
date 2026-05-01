#include "sensor_soil.h"
#include "config/appConfig.h"
#include <Arduino.h>
#include <string.h>

// ── Per-sensor rolling average ────────────────────────────────
//  Keyed by zone index extracted from slot.name ("soil_0", "soil_1"…)
//  Falls back to index 0 for any unrecognised name.

struct SoilAvg {
    float    buf[SOIL_AVG_SAMPLES];
    uint8_t  idx;
    uint8_t  count;
    bool     ready;
};

static SoilAvg s_avg[CFG_MAX_ZONES] = {};

static uint8_t zoneIdxFromSlot(const SensorSlot& slot) {
    // name format: "soil_N"
    if (slot.name[5] >= '0' && slot.name[5] <= '3')
        return slot.name[5] - '0';
    return 0;
}

static float pushAvg(SoilAvg& a, float raw) {
    a.buf[a.idx] = raw;
    a.idx        = (a.idx + 1) % SOIL_AVG_SAMPLES;
    if (a.count < SOIL_AVG_SAMPLES) a.count++;
    a.ready = (a.count >= 3);   // publish once we have at least 3 samples

    float sum = 0;
    for (uint8_t i = 0; i < a.count; i++) sum += a.buf[i];
    return sum / a.count;
}

// ─────────────────────────────────────────────────────────────

void setupSoil() {
    analogSetAttenuation(ADC_11db);
    memset(s_avg, 0, sizeof(s_avg));
    Serial.println("[Soil] OK");
}

int soilReadRaw(uint8_t pin) {
    pinMode(pin, INPUT);
    // Take 4 rapid samples and average for a stable calibration reading
    int32_t sum = 0;
    for (int i = 0; i < 4; i++) { sum += analogRead(pin); delay(5); }
    return sum / 4;
}

bool readSoil(SensorSlot& slot, uint8_t pin, int adcDry, int adcWet) {
    if (pin == 0) return false;
    pinMode(pin, INPUT);

    int raw = analogRead(pin);

    // Map: adcDry → 0%, adcWet → 100%  (higher ADC = drier for capacitive sensors)
    float pct = (float)(adcDry - raw) / (float)(adcDry - adcWet) * 100.0f;
    pct = constrain(pct, 0.0f, 100.0f);

    uint8_t zi  = zoneIdxFromSlot(slot);
    float   avg = pushAvg(s_avg[zi], pct);

    // Don't publish until we have enough samples to be meaningful
    if (!s_avg[zi].ready) {
        slot.value = avg;   // still update so health layer sees something
        return true;
    }

    slot.value = avg;
    return true;
}

bool validateSoilMoisture(float val) {
    return !isnan(val) && val >= 0.0f && val <= 100.0f;
}