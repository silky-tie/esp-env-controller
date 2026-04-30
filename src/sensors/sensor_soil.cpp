#include "sensor_soil.h"
#include "config/pins.h"
#include <Arduino.h>

void setupSoil() {
    pinMode(PIN_SOIL_MOISTURE, INPUT);
    Serial.println("[Soil] OK");
    analogSetAttenuation(ADC_11db);
}

bool readSoil(SensorSlot& slot) {
    int raw = analogRead(PIN_SOIL_MOISTURE);

    // Map ADC range to 0–100% (inverted: higher ADC = drier)
    float pct = map(raw, SOIL_ADC_DRY, SOIL_ADC_WET, 0, 100);
    pct = constrain(pct, 0.0f, 100.0f);

    slot.value = pct;
    return true;
}

bool validateSoilMoisture(float val) {
    return !isnan(val) && val >= 0.0f && val <= 100.0f;
}