#include "sensor_BME280.h"
#include "config/pins.h"
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME280.h>
#include <Adafruit_Sensor.h>
#include <WebSerial.h>

// ── Internal state ────────────────────────────────────────────
static Adafruit_BME280 bme;
static bool     bmeInitOK   = false;

// Last cached readings — refreshed each time the first slot polls
static float    cachedTemp     = NAN;
static float    cachedHumidity = NAN;
static float    cachedPressure = NAN;
static uint32_t lastBMEReadMs  = 0;

// ── Setup ─────────────────────────────────────────────────────
void setupBME280() {
    Wire.begin(PIN_BME280_SDA, PIN_BME280_SCL);

    if (!bme.begin(0x76) && !bme.begin(0x77)) {
        Serial.println("[BME280] NOT FOUND — check wiring/address");
        bmeInitOK = false;
        return;
    }

    //Temp diagnostic scan for debugging (comment out in production)
    WebSerial.printf("[I2C] BME280 init: %s\n", bmeInitOK ? "OK" : "FAILED");
        Wire.beginTransmission(0x76); WebSerial.printf("[I2C] 0x76: %d\n", Wire.endTransmission());
        Wire.beginTransmission(0x77); WebSerial.printf("[I2C] 0x77: %d\n", Wire.endTransmission());
        Wire.beginTransmission(0x23); WebSerial.printf("[I2C] 0x23: %d\n", Wire.endTransmission());
        Wire.beginTransmission(0x5C); WebSerial.printf("[I2C] 0x5C: %d\n", Wire.endTransmission());

    // Indoor/greenhouse mode: higher oversampling, filter for stability
    bme.setSampling(
        Adafruit_BME280::MODE_NORMAL,
        Adafruit_BME280::SAMPLING_X4,
        Adafruit_BME280::SAMPLING_X4,
        Adafruit_BME280::SAMPLING_X4,
        Adafruit_BME280::FILTER_X4,
        Adafruit_BME280::STANDBY_MS_500
    );

    bmeInitOK = true;
    Serial.println("[BME280] OK");
}

// ── Internal: read all three values at once ───────────────────
static bool bme_readAll() {
    if (!bmeInitOK) return false;

    float t = bme.readTemperature();
    float h = bme.readHumidity();
    float p = bme.readPressure() / 100.0f;  // Pa → hPa

    if (isnan(t) || isnan(h) || isnan(p)) return false;
    if (t < -40 || t > 85)   return false;  // BME280 absolute range
    if (h < 0   || h > 100)  return false;
    if (p < 800 || p > 1100) return false;

    cachedTemp     = t;
    cachedHumidity = h;
    cachedPressure = p;
    lastBMEReadMs  = millis();
    return true;
}

// ── Public readFns (slot-compatible) ─────────────────────────
//  readBME_Temp is the "primary" — it triggers the full read.
//  Humidity and Pressure slots are slaved to it (share the cache).
//  All three slots should have the same pollIntervalMs.

bool readBME_Temp(SensorSlot& slot) {
    if (!bme_readAll()) return false;
    slot.value = cachedTemp;
    return true;
}

bool readBME_Humidity(SensorSlot& slot) {
    // Just copy from cache — bme_readAll() was called by Temp slot
    // If cache is stale (>pollInterval * 2), do a fresh read
    if (millis() - lastBMEReadMs > slot.pollIntervalMs * 2) {
        if (!bme_readAll()) return false;
    }
    slot.value = cachedHumidity;
    return true;
}

bool readBME_Pressure(SensorSlot& slot) {
    if (millis() - lastBMEReadMs > slot.pollIntervalMs * 2) {
        if (!bme_readAll()) return false;
    }
    slot.value = cachedPressure;
    return true;
}

// ── Validation (used by HealthRules) ─────────────────────────
bool validateBMETemp(float val) {
    return !isnan(val) && val >= -15.0f && val <= 60.0f;
}

bool validateBMEHumidity(float val) {
    return !isnan(val) && val >= 0.0f && val <= 100.0f;
}

bool validateBMEPressure(float val) {
    return !isnan(val) && val >= 800.0f && val <= 1100.0f;
}