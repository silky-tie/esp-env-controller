// mistController.cpp
#include "mistController.h"
#include "health/envController.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "output/relay.h"
#include "output/wateringQueue.h"

// Burst config - modifiable
uint32_t burstOnMs      = appCfg.mistBurstOnSec * 1000UL;
uint32_t burstCooldownMs = appCfg.mistBurstCooldownMin * 60000UL;
uint32_t maxDailyMistMs  = appCfg.mistDailyCapMin * 60000UL;

static uint32_t s_lastBurstAt    = 0;
static uint32_t s_dailyMistMs    = 0;
static bool     s_burstActive    = false;
static uint32_t s_burstStartedAt = 0;

void mistControllerUpdate() {
    uint32_t burstOnMs      = appCfg.mistBurstOnSec * 1000UL;
    uint32_t burstCooldownMs = appCfg.mistBurstCooldownMin * 60000UL;
    uint32_t maxDailyMistMs  = appCfg.mistDailyCapMin * 60000UL;
    GHEnvState state = envGetState();
    uint32_t   now   = millis();

    // Read config live so settings changes take effect without reboot
    uint32_t burstOnMs       = appCfg.mistBurstOnSec * 1000UL;
    uint32_t burstCooldownMs = appCfg.mistBurstCooldownMin * 60000UL;
    uint32_t maxDailyMistMs  = appCfg.mistDailyCapMin * 60000UL;

    // ── Interlock: never mist while scheduled watering is running ──
    if (wateringQueueIsActive()) {
        if (s_burstActive) {
            for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
                if (appCfg.zones[i].role == ZoneRole::MIST)
                    relaySetOff(i, "watering_interlock");
            }
            s_burstActive = false;
            s_lastBurstAt = now;
            Serial.println("[Mist] Paused — watering in progress");
        }
        return;
    }
    bool shouldMist = (state == GHEnvState::STRESS_HEAT || state == GHEnvState::STRESS_DRY);

    // Daily cap
    if (s_dailyMistMs >= maxDailyMistMs) shouldMist = false;

    // Hard gates — never mist if:
    if (!isnan(t_humidity) && t_humidity > appCfg.humidityMax) shouldMist = false;
    if (!isnan(t_airTemp)  && t_airTemp  < appCfg.mistTempLow) shouldMist = false; 

    // ── Active burst management ───────────────────────────────
    if (s_burstActive) {
        s_dailyMistMs += (now - s_burstStartedAt);  // accumulate
        s_burstStartedAt = now;                      // reset for next tick

        bool burstTimeout = (now - s_lastBurstAt >= burstOnMs);
        bool conditionCleared = !shouldMist;

        if (burstTimeout || conditionCleared) {
            // End burst
            for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
                if (appCfg.zones[i].role == ZoneRole::MIST)
                    relaySetOff(i, "burst_end");
            }
            s_burstActive = false;
            s_lastBurstAt = now;
            Serial.printf("[Mist] Burst ended (%s)\n",
                burstTimeout ? "timeout" : "condition_cleared");
        }
        return;
    }

    // ── Start new burst? ─────────────────────────────────────
    if (shouldMist && (now - s_lastBurstAt >= burstCooldownMs)) {
        for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
            if (appCfg.zones[i].role == ZoneRole::MIST && appCfg.zones[i].relayEnabled)
                relaySetOn(i, "mist_burst");
        }
        s_burstActive    = true;
        s_burstStartedAt = now;
        s_lastBurstAt    = now;
        Serial.printf("[Mist] Burst started (daily total: %lus)\n",
            s_dailyMistMs / 1000);
    }
}

void mistControllerDailyReset() {
    s_dailyMistMs = 0;
    Serial.println("[Mist] Daily misting total reset");
}