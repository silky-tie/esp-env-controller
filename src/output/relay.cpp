#include "relay.h"
#include "config/timings.h"
#include "service/mqtt.h"
#include "service/events.h"
#include "sensors/sensor_flow.h"
#include <Arduino.h>

static const uint32_t FLOW_CHECK_DELAY_MS = 10000;  // wait 10s after open before checking
static const float    FLOW_MIN_LPM        = 0.05f;
static bool           s_flowFault[CFG_MAX_ZONES]  = {};
static bool           leakFault = false;
static uint32_t       s_pauseUntilMs = 0;

struct RelayInstance {
    uint8_t  pin;
    bool     on;
    uint32_t onAt;
    bool     configured;
};

static RelayInstance s_relays[CFG_MAX_ZONES] = {};
static constexpr uint8_t RELAY_ON_LEVEL  = LOW;
static constexpr uint8_t RELAY_OFF_LEVEL = HIGH;

static bool isWaterOrMistZone(uint8_t zoneIdx) {
    if (zoneIdx >= appCfg.zoneCount || zoneIdx >= CFG_MAX_ZONES) return false;
    return appCfg.zones[zoneIdx].role == ZoneRole::WATER ||
           appCfg.zones[zoneIdx].role == ZoneRole::MIST;
}

void relaySetup(uint8_t zoneIdx, uint8_t pin) {
    if (zoneIdx >= CFG_MAX_ZONES || pin == 0) return;
    s_relays[zoneIdx] = { pin, false, 0, true };
    digitalWrite(pin, RELAY_OFF_LEVEL);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, RELAY_OFF_LEVEL);
    Serial.printf("[Relay] Zone %d on pin %d OK\n", zoneIdx, pin);
}

void relaySetOn(uint8_t zoneIdx, const char* reason) {
    if (zoneIdx >= CFG_MAX_ZONES || !s_relays[zoneIdx].configured) return;
    if (s_relays[zoneIdx].on) return;

    if (relayPauseActive() && isWaterOrMistZone(zoneIdx)) {
        Serial.printf("[Relay] Zone %d ON blocked by watering/mist pause\n", zoneIdx);
        return;
    }

    digitalWrite(s_relays[zoneIdx].pin, RELAY_ON_LEVEL);
    s_relays[zoneIdx].on   = true;
    s_relays[zoneIdx].onAt = millis();
    mqttPublishEvent(EVT_RELAY_ON, reason);
    publishAllStates();
}

void relaySetOff(uint8_t zoneIdx, const char* reason) {
    if (zoneIdx >= CFG_MAX_ZONES || !s_relays[zoneIdx].configured) return;
    if (!s_relays[zoneIdx].on) return;
    digitalWrite(s_relays[zoneIdx].pin, RELAY_OFF_LEVEL);
    s_relays[zoneIdx].on = false;
    mqttPublishEvent(EVT_RELAY_OFF, reason);
    publishAllStates();
}

bool allRelaysOff() {
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        if (s_relays[i].on) return false;
    }
    return true;
}

static void clearFlowSafetyFaults() {
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        s_flowFault[i] = false;
    }
    leakFault = false;
}

void relayLoopAll() {
    bool flowSafetyEnabled = appCfg.flowEnabled && appCfg.flowFaultsEnabled;

    if (!flowSafetyEnabled) {
        clearFlowSafetyFaults();
    }

    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        if (!s_relays[i].configured || !s_relays[i].on) {
            if (s_flowFault[i]) {
                s_flowFault[i] = false;
                mqttPublishEvent(EVT_FLOW_RECOVERED,
                    ("zone=" + String(i)).c_str());
            }
            continue;
        }

        if (millis() - s_relays[i].onAt >= RELAY_MAX_ON_MS) {
            Serial.printf("[Relay] Zone %d safety cutoff\n", i);
            relaySetOff(i, "safety_cutoff");
            mqttPublishEvent(EVT_RELAY_SAFETY_CUTOFF, nullptr);
        }

        if (flowSafetyEnabled &&
            millis() - s_relays[i].onAt >= FLOW_CHECK_DELAY_MS) {
                bool flowing = flowGetLPM() > FLOW_MIN_LPM;

                if (!flowing && !s_flowFault[i]) {
                    s_flowFault[i] = true;
                    char detail[24];
                    snprintf(detail, sizeof(detail), "zone=%d lpm=0.00", i);
                    mqttPublishEvent(EVT_FLOW_FAULT, detail);

                    //close relay due to error
                    relaySetOff(i, "flow_fault");
                    Serial.printf("[Relay] Zone %d flow fault - closed\n", i);
                    continue;
                } else if (flowing && s_flowFault[i]) {
                    s_flowFault[i] = false;
                    mqttPublishEvent(EVT_FLOW_RECOVERED,
                    ("zone=" + String(i)).c_str());
                }
            }
    }

    if (flowSafetyEnabled &&
            allRelaysOff()) {
                float lpm = flowGetLPM();
                bool flowing = lpm > FLOW_MIN_LPM;
                if (flowing && !leakFault) {
                    leakFault = true;
                    char detail[24];
                    snprintf(detail, sizeof(detail), "lpm=%.2f", lpm);
                    mqttPublishEvent(EVT_LEAK_FAULT, detail);
                    Serial.printf("[Relay] LEAK detected — %.2f LPM with all relays off\n", lpm);
                } else if (!flowing && leakFault) {
                    leakFault = false;
                    mqttPublishEvent(EVT_LEAK_RECOVERED, nullptr);
                }
            } else {
                leakFault = false;
            }
}

bool relayIsOnByZone(uint8_t zoneIdx) {
    if (zoneIdx >= CFG_MAX_ZONES) return false;
    return s_relays[zoneIdx].on;
}

const char* relayStateStrByZone(uint8_t zoneIdx) {
    return relayIsOnByZone(zoneIdx) ? "ON" : "OFF";
}

bool relayLeakFault()               { return leakFault; }
bool relayFlowFault(uint8_t zoneIdx){ return zoneIdx < CFG_MAX_ZONES && s_flowFault[zoneIdx]; }

void relayPauseWateringMistDefault() {
    uint32_t mins = appCfg.entryPauseMinutes;
    if (mins < 1) mins = 15;
    if (mins > 240) mins = 240;

    relayPauseWateringMist(mins * 60UL * 1000UL);
}

void relayPauseWateringMist(uint32_t durationMs) {
    s_pauseUntilMs = millis() + durationMs;
    mqttPublishEvent(EVT_RELAY_OFF, "watering_mist_pause");
    publishAllStates();
}

bool relayPauseActive() {
    return (int32_t)(s_pauseUntilMs - millis()) > 0;
}

uint32_t relayPauseRemainingMs() {
    if (!relayPauseActive()) return 0;
    return s_pauseUntilMs - millis();
}
