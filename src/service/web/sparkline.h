#pragma once
#include <Arduino.h>

// ─────────────────────────────────────────────
//  Sparkline ring buffer
//  Push interval × SPARKLINE_POINTS = window
//  e.g. 120s × 180 = 6 hours
// ─────────────────────────────────────────────
#define SPARKLINE_POINTS 180

struct SparkBuffer {
    // Store in RTC memory so buffer survives OTA reboot / soft reset
    // Declared here as plain arrays; RTC_DATA_ATTR applied in sparkline.cpp
    float   data[SPARKLINE_POINTS];
    uint16_t head  = 0;
    uint16_t count = 0;

    void push(float v) {
        data[head] = v;                              // NAN is valid — means no reading
        head       = (head + 1) % SPARKLINE_POINTS;
        if (count < SPARKLINE_POINTS) count++;
    }

    // Write ordered values into out[] oldest→newest, returns count written
    uint16_t ordered(float* out, uint16_t maxLen) const {
        uint16_t n = count < maxLen ? count : maxLen;
        for (uint16_t i = 0; i < n; i++) {
            uint16_t idx = (head - n + i + SPARKLINE_POINTS) % SPARKLINE_POINTS;
            out[i] = data[idx];
        }
        return n;
    }
};

// ─── One buffer per telemetry value ──────────────────────────
extern SparkBuffer sparkTemp;
extern SparkBuffer sparkHumidity;
extern SparkBuffer sparkExtTemp;
extern SparkBuffer sparkSoil[4];   // one per zone
extern SparkBuffer sparkLux;
extern SparkBuffer sparkPressure;

// ─── Push interval gate ───────────────────────────────────────
// Call every syncTelemetry() — internally rate-limits to SPARK_PUSH_MS
void sparkPush(float airTemp, float humidity, float extTemp,
               float* soilArr, uint8_t soilCount, float lux, float pressure);