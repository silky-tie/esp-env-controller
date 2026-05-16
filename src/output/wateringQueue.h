#pragma once
#include <stdint.h>
#include <stdbool.h>

// ── Watering Queue ────────────────────────────────────────────
//  Receives watering requests (from MQTT schedule or future
//  soil-triggered automation) and executes them one at a time.
//
//    - Only one relay on at a time across all zones
//    - Mist controller pauses while a job is running
//    - Soil check gating (optional per request)
//    - Completion/abort events published to MQTT
//    - Flow fault during job aborts it cleanly

constexpr uint8_t WQ_MAX_QUEUE = 4;   // max pending jobs

struct WateringJob {
    uint8_t  zoneIdx;
    uint32_t durationMs;
    bool     checkSoil;     // if true, skip if soil already above threshold
    bool     valid;         // slot occupied
    char     source[16];    // "schedule", "manual", "soil_auto" etc.
};

void wateringQueueInit();
void wateringQueueUpdate();   // call from loopNode() every loop

// Enqueue a job — returns false if queue full or zone invalid
bool wateringQueueAdd(uint8_t zoneIdx, uint32_t durationMs,
                      bool checkSoil, const char* source);

void wateringQueueCancelZone(uint8_t zoneIdx);  // cancel pending or active job for zone
void wateringQueueCancelAll();

bool wateringQueueIsActive();          // true if a job is currently running
uint8_t wateringQueueActiveZone();     // zone of currently running job, 255 if none