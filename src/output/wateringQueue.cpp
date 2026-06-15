#include "wateringQueue.h"
#include "relay.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "service/mqtt.h"
#include "service/events.h"
#include "sensors/sensor_flow.h"
#include "config/timings.h"
#include <Arduino.h>
#include <string.h>

// ── Queue storage ─────────────────────────────────────────────
static WateringJob s_queue[WQ_MAX_QUEUE] = {};
static uint8_t     s_qHead   = 0;   // next job to run
static uint8_t     s_qTail   = 0;   // next free slot
static uint8_t     s_qCount  = 0;

// ── Active job state ──────────────────────────────────────────
static bool     s_running       = false;
static uint8_t  s_activeZone    = 255;
static uint32_t s_jobStartedAt  = 0;
static uint32_t s_jobDurationMs = 0;
static char     s_jobSource[16] = {};

// ── Helpers ───────────────────────────────────────────────────
static float soilPctForZone(uint8_t zi) {
    // t_soilMoisture is the zone-0 alias; extend when multi-zone soil is wired
    if (zi == 0) return t_soilMoisture[0];
    return NAN;
}

static void publishJobEvent(GHEventType evt, uint8_t zone, const char* detail) {
    char buf[48];
    if (detail)
        snprintf(buf, sizeof(buf), "zone=%d %s", zone, detail);
    else
        snprintf(buf, sizeof(buf), "zone=%d", zone);
    mqttPublishEvent(evt, buf);
}

static void startNextJob() {
    if (s_qCount == 0) return;

    if (relayPauseActive()) {
        Serial.println("[WQ] Waiting — watering/mist pause active");
        return;
    }

    WateringJob& job = s_queue[s_qHead];

    // ── Safety: refuse if any relay already on ────────────────
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        if (relayIsOnByZone(i)) {
            // Leave job in queue, try again next tick
            Serial.printf("[WQ] Waiting — zone %d still on\n", i);
            return;
        }
    }

    // ── Soil check gate ───────────────────────────────────────
    if (job.checkSoil) {
        float pct = soilPctForZone(job.zoneIdx);
        if (!isnan(pct) && pct >= appCfg.minSoilMoisturePct) {
            Serial.printf("[WQ] Zone %d soil OK (%.0f%%) — skipping\n",
                          job.zoneIdx, pct);
            publishJobEvent(EVT_WATERING_SKIPPED, job.zoneIdx, "soil_ok");
            // Dequeue without running
            job.valid = false;
            s_qHead   = (s_qHead + 1) % WQ_MAX_QUEUE;
            s_qCount--;
            return;
        }
    }

    // ── Zone must be configured and relay-enabled ─────────────
    if (job.zoneIdx >= appCfg.zoneCount ||
        !appCfg.zones[job.zoneIdx].relayEnabled) {
        Serial.printf("[WQ] Zone %d not configured — discarding\n", job.zoneIdx);
        publishJobEvent(EVT_WATERING_ABORTED, job.zoneIdx, "not_configured");
        job.valid = false;
        s_qHead   = (s_qHead + 1) % WQ_MAX_QUEUE;
        s_qCount--;
        return;
    }

    // ── Start ─────────────────────────────────────────────────
    relaySetOn(job.zoneIdx, "schedule");
    s_running       = true;
    s_activeZone    = job.zoneIdx;
    s_jobStartedAt  = millis();
    s_jobDurationMs = job.durationMs;
    strlcpy(s_jobSource, job.source, sizeof(s_jobSource));

    publishJobEvent(EVT_WATERING_START, job.zoneIdx, s_jobSource);
    Serial.printf("[WQ] Started zone %d for %lus (%s)\n",
                  job.zoneIdx, job.durationMs / 1000, s_jobSource);

    job.valid = false;
    s_qHead   = (s_qHead + 1) % WQ_MAX_QUEUE;
    s_qCount--;
}

static void abortActive(const char* reason) {
    if (!s_running) return;
    relaySetOff(s_activeZone, reason);
    publishJobEvent(EVT_WATERING_ABORTED, s_activeZone, reason);
    Serial.printf("[WQ] Aborted zone %d: %s\n", s_activeZone, reason);
    s_running    = false;
    s_activeZone = 255;
}

// ── Public API ────────────────────────────────────────────────
void wateringQueueInit() {
    memset(s_queue, 0, sizeof(s_queue));
    s_running    = false;
    s_activeZone = 255;
    s_qHead = s_qTail = s_qCount = 0;
}

bool wateringQueueAdd(uint8_t zoneIdx, uint32_t durationMs,
                      bool checkSoil, const char* source) {
    if (s_qCount >= WQ_MAX_QUEUE) {
        Serial.println("[WQ] Queue full — discarding job");
        return false;
    }
    if (zoneIdx >= CFG_MAX_ZONES) return false;
    if (durationMs == 0 || durationMs > RELAY_MAX_ON_MS) {
        durationMs = constrain(durationMs, 1000UL, RELAY_MAX_ON_MS);
    }

    WateringJob& job = s_queue[s_qTail];
    job.zoneIdx    = zoneIdx;
    job.durationMs = durationMs;
    job.checkSoil  = checkSoil;
    job.valid      = true;
    strlcpy(job.source, source ? source : "unknown", sizeof(job.source));

    s_qTail = (s_qTail + 1) % WQ_MAX_QUEUE;
    s_qCount++;

    Serial.printf("[WQ] Enqueued zone %d for %lus (queue depth: %d)\n",
                  zoneIdx, durationMs / 1000, s_qCount);
    return true;
}

void wateringQueueCancelZone(uint8_t zoneIdx) {
    if (s_running && s_activeZone == zoneIdx) {
        abortActive("cancelled");
        return;
    }
    // Remove from pending queue
    for (uint8_t i = 0; i < WQ_MAX_QUEUE; i++) {
        if (s_queue[i].valid && s_queue[i].zoneIdx == zoneIdx) {
            s_queue[i].valid = false;
            // Don't adjust head/tail — just mark invalid, update will skip
            if (s_qCount > 0) s_qCount--;
        }
    }
}

void wateringQueueCancelAll() {
    abortActive("cancelled_all");
    memset(s_queue, 0, sizeof(s_queue));
    s_qHead = s_qTail = s_qCount = 0;
}

bool    wateringQueueIsActive()    { return s_running; }
uint8_t wateringQueueActiveZone()  { return s_activeZone; }

void wateringQueueUpdate() {
    uint32_t now = millis();

    if (s_running) {
        // ── Flow fault check — abort if no flow after 10s ─────
        if (appCfg.flowEnabled &&
            appCfg.flowFaultsEnabled &&
            (now - s_jobStartedAt) > 10000 &&
            !flowIsActive()) {
            abortActive("flow_fault");
            return;
        }

        // ── Duration complete ─────────────────────────────────
        if (now - s_jobStartedAt >= s_jobDurationMs) {
            relaySetOff(s_activeZone, "schedule_complete");
            publishJobEvent(EVT_WATERING_COMPLETE, s_activeZone, s_jobSource);
            Serial.printf("[WQ] Complete zone %d\n", s_activeZone);
            s_running    = false;
            s_activeZone = 255;

            // Small inter-job gap — don't immediately start next
            // (lets flow sensor settle, valves fully close)
            // Next call to update() will start next job naturally
        }
        return;
    }

    // ── Not running — try to start next job ───────────────────
    if (s_qCount > 0) {
        startNextJob();
    }
}