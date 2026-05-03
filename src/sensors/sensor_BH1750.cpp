#include "sensor_BH1750.h"
#include <Wire.h>
#include <BH1750.h>   // add "claws/BH1750" to platformio.ini lib_deps
#include <Arduino.h>

static BH1750 lightMeter;
static bool   bh1750OK = false;

void setupBH1750() {
    if (!lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE)) {
        Serial.println("[BH1750] NOT FOUND");
        bh1750OK = false;
        return;
    }
    bh1750OK = true;
    Serial.println("[BH1750] OK");
}

bool readBH1750(SensorSlot& slot) {
    if (!bh1750OK) return false;
    float lux = lightMeter.readLightLevel();
    if (lux < 0) return false;
    slot.value = lux;
    return true;
}

bool validateBH1750(float val) {
    return !isnan(val) && val >= 0.0f && val <= 100000.0f;
}