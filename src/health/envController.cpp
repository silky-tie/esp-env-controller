#include "envController.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "output/relay.h"
#include "service/mqtt.h"
#include <Arduino.h>



static GHEnvState s_state     = GHEnvState::NIGHT_IDLE;
static GHEnvState s_lastState = GHEnvState::NIGHT_IDLE;
static uint32_t   s_stateEnteredAt = 0;

// ── Hysteresis: state must be true for this long before transitioning
static const uint32_t CONFIRM_MS = 120000;  // 2 minutes
static GHEnvState     s_pending     = GHEnvState::NIGHT_IDLE;
static uint32_t       s_pendingSince = 0;

static GHEnvState evaluateDesiredState() {
    float temp = t_airTemp;
    float hum  = t_humidity;
    float lux  = t_lux;

    bool  isDay  = !isnan(lux) && lux > 50.0f;
    bool  isWarm = !isnan(temp) && temp > 20.0f;

    if (!isDay)                                     return GHEnvState::NIGHT_IDLE;
    if (!isnan(temp) && temp < appCfg.tempNightMin) return GHEnvState::STRESS_COLD;
    if (!isWarm)                                    return GHEnvState::MORNING_WARMUP;
    if (!isnan(hum) && hum > appCfg.humidityMax)   return GHEnvState::STRESS_HUMID;
    if (!isnan(temp) && temp > appCfg.tempMax)      return GHEnvState::STRESS_HEAT;
    if (!isnan(hum) && hum < appCfg.humidityMin)    return GHEnvState::STRESS_HEAT;
    return GHEnvState::OPTIMAL;
}

static void onEnterState(GHEnvState s) {
    Serial.printf("[Env] → %s\n", envStateStr(s));
    mqttPublishEvent(EVT_ENV_STATE_CHANGE, envStateStr(s));
    s_stateEnteredAt = millis();

    switch (s) {
        case GHEnvState::STRESS_HEAT:
            // Misting handled by mistController below
            break;
        case GHEnvState::STRESS_HUMID:
            // Stop all misting immediately — don't wait for mist controller
            for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
                if (appCfg.zones[i].role == ZoneRole::MIST)
                    relaySetOff(i, "humidity_high");
            }
            mqttPublishEvent(EVT_HUMIDITY_FAULT, "high");
            break;
        case GHEnvState::STRESS_COLD:
            mqttPublishEvent(EVT_TEMP_FAULT, "night_low");
            break;
        case GHEnvState::OPTIMAL:
            break;
        default:
            break;
    }
}

void envControllerUpdate() {
    GHEnvState desired = evaluateDesiredState();

    // Hysteresis gate — must want new state for CONFIRM_MS before switching
    if (desired != s_state) {
        if (desired != s_pending) {
            s_pending      = desired;
            s_pendingSince = millis();
        } else if (millis() - s_pendingSince >= CONFIRM_MS) {
            s_state  = desired;
            s_pending = desired;
            onEnterState(s_state);
        }
    } else {
        s_pending = s_state;  // reset pending if we returned to current state
    }
}

GHEnvState envGetState() { return s_state; }

const char* envStateStr(GHEnvState s) {
    switch (s) {
        case GHEnvState::NIGHT_IDLE:     return "night_idle";
        case GHEnvState::MORNING_WARMUP: return "morning_warmup";
        case GHEnvState::OPTIMAL:        return "optimal";
        case GHEnvState::STRESS_HEAT:    return "stress_heat";
        case GHEnvState::STRESS_HUMID:   return "stress_humid";
        case GHEnvState::STRESS_COLD:    return "stress_cold";
        default:                          return "unknown";
    }
}