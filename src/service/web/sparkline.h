#pragma once
#include <Arduino.h>

// ─────────────────────────────────────────────
//  Sparkline ring buffer
//  Push interval × SPARKLINE_POINTS = window
//  e.g. 120s × 180 = 6 hours
// ─────────────────────────────────────────────
#define SPARKLINE_POINTS 180

struct SparkBuffer {
    float*    data  = nullptr;
    uint16_t* head  = nullptr;
    uint16_t* count = nullptr;

    void push(float v) {
        if (!data || !head || !count) return;
        data[*head] = v;
        *head = (*head + 1) % SPARKLINE_POINTS;
        if (*count < SPARKLINE_POINTS) (*count)++;
    }

    uint16_t ordered(float* out, uint16_t maxLen) const {
        if (!data || !head || !count) return 0;
        uint16_t n = (*count < maxLen) ? *count : maxLen;
        for (uint16_t i = 0; i < n; i++) {
            uint16_t idx = (*head - n + i + SPARKLINE_POINTS) % SPARKLINE_POINTS;
            out[i] = data[idx];
        }
        return n;
    }
};

// Add to sparkline.h:
void sparkInit();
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

void sparkSaveToNVS();
void sparkLoadFromNVS();
void sparkClearNVS();