#include "soilAutoWater.h"
#include "wateringQueue.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "service/mqtt.h"
#include "service/events.h"
#include "relay.h"
#include <Arduino.h>
#include <math.h>

// ── Per-zone state ────────────────────────────────────────────
enum class AWState : uint8_t {
    IDLE,
    WATERING,   // job in queue or running
    SOAKING     // post-water cooldown
};

struct ZoneAutoWater {
    AWState  state;
    uint32_t soakStartedAt;   // millis() when soak window began
    uint32_t lastJobAt;       // millis() when last job was submitted
    uint8_t  autoCount;         //triggers current window
    uint32_t windowStartedAt;   // current windo began
};

static ZoneAutoWater s_zones[CFG_MAX_ZONES] = {};

// ── Condition checks ──────────────────────────────────────────
static bool conditionsMetForZone(uint8_t zi) {
    const ZoneConfig& z = appCfg.zones[zi];

    // Lux gate — only water if bright enough (daytime / not dark)
    if (z.minLuxToWater > 0 && !isnan(t_lux)) {
        if (t_lux < z.minLuxToWater) return false;
    }

    // Temperature gate — don't water in cold conditions
    if (z.minTempToWater > 0 && !isnan(t_airTemp)) {
        if (t_airTemp < z.minTempToWater) return false;
    }

    return true;
}

static bool soilIsDry(uint8_t zi) {
    float pct = t_soilMoisture[zi];
    if (isnan(pct)) return false;   // no reading = don't act
    return pct < appCfg.minSoilMoisturePct;
}

// ── Main update ───────────────────────────────────────────────
void soilAutoWaterUpdate() {
    uint32_t now = millis();

    for (uint8_t i = 0; i < appCfg.zoneCount && i < CFG_MAX_ZONES; i++) {
        const ZoneConfig& z = appCfg.zones[i];

        // Only process WATER zones with auto-water enabled and soil sensor
        if (!z.autoWaterEnabled) continue;
        if (z.role != ZoneRole::WATER) continue;
        if (!z.soilEnabled) continue;
        if (!z.relayEnabled) continue;

        ZoneAutoWater& aw = s_zones[i];

        switch (aw.state) {

        case AWState::IDLE:
            if (!conditionsMetForZone(i)) break;
            if (!soilIsDry(i)) break;

                // ── Rolling window count cap ──────────────────────────
        {
            uint32_t windowMs = (uint32_t)appCfg.autoWaterMaxPeriodHours * 3600000UL;
            if (now - aw.windowStartedAt >= windowMs) {
                // Window expired — reset count
                aw.autoCount       = 0;
                aw.windowStartedAt = now;
            }
            if (aw.autoCount >= appCfg.autoWaterMaxCount) {
                // Cap reached — log once per window, don't spam
                if (aw.autoCount == appCfg.autoWaterMaxCount) {
                    Serial.printf("[AW] Zone %d: auto cap reached (%d/%d in window)\n",
                                i, aw.autoCount, appCfg.autoWaterMaxCount);
                    mqttPublishEvent(EVT_WATERING_CAPPED, 
                                    ("zone=" + String(i)).c_str());
                    aw.autoCount++;   // increment past cap so we only log once
                }
                break;
            }
        }

            // Conditions met and soil dry — submit job
            {
                uint32_t durMs = z.waterDurationSec * 1000UL;
                bool queued = wateringQueueAdd(i, durMs, false, "soil_auto");
                if (queued) {
                    aw.state     = AWState::WATERING;
                    aw.lastJobAt = now;
                    Serial.printf("[AW] Zone %d: dry (%.0f%%) — watering %lus\n",
                                  i, t_soilMoisture[i], z.waterDurationSec);
                }
            }
            break;

        case AWState::WATERING:
            // Transition to SOAKING once the queue has finished this zone
            // We detect this by checking: not active in queue AND relay is off
            if (!wateringQueueIsActive() || wateringQueueActiveZone() != i) {
                if (!relayIsOnByZone(i)) {
                    aw.state        = AWState::SOAKING;
                    aw.soakStartedAt = now;
                    Serial.printf("[AW] Zone %d: watering done — soaking %umin\n",
                                  i, z.soakWindowMin);
                }
            }
            break;

        case AWState::SOAKING:
            {
                uint32_t soakMs = (uint32_t)z.soakWindowMin * 60000UL;
                if (now - aw.soakStartedAt >= soakMs) {
                    aw.state = AWState::IDLE;
                    Serial.printf("[AW] Zone %d: soak complete — resuming checks\n", i);
                }
            }
            break;
        }
    }
}

void soilAutoWaterDailyReset() {
    // Nothing to reset daily currently — soak windows carry across midnight
    // intentionally (don't want to re-water just because day rolled over)
}

const char* soilAutoWaterStateStr(uint8_t zi) {
    if (zi >= CFG_MAX_ZONES) return "unknown";
    switch (s_zones[zi].state) {
        case AWState::IDLE:     return "idle";
        case AWState::WATERING: return "watering";
        case AWState::SOAKING:  return "soaking";
        default:                return "unknown";
    }
}