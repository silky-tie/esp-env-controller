#include "relay.h"
#include "config/timings.h"
#include "service/mqtt.h"
#include "service/events.h"
#include "sensors/sensor_flow.h"
#include <Arduino.h>

#if ENABLE_LCD
    #include "output/lcd.h"
#endif

static const uint32_t FLOW_CHECK_DELAY_MS = 10000;  // wait 10s after open before checking
static const float    FLOW_MIN_LPM        = 0.05f;
static bool           s_flowFault[CFG_MAX_ZONES]  = {};
static bool           leakFault = false;

struct RelayInstance {
    uint8_t  pin;
    bool     on;
    uint32_t onAt;
    bool     configured;
};

static RelayInstance s_relays[CFG_MAX_ZONES] = {};

void relaySetup(uint8_t zoneIdx, uint8_t pin) {
    if (zoneIdx >= CFG_MAX_ZONES || pin == 0) return;
    s_relays[zoneIdx] = { pin, false, 0, true };
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    Serial.printf("[Relay] Zone %d on pin %d OK\n", zoneIdx, pin);
}

void relaySetOn(uint8_t zoneIdx, const char* reason) {
    if (zoneIdx >= CFG_MAX_ZONES || !s_relays[zoneIdx].configured) return;
    if (s_relays[zoneIdx].on) return;
    digitalWrite(s_relays[zoneIdx].pin, HIGH);
    s_relays[zoneIdx].on   = true;
    s_relays[zoneIdx].onAt = millis();
    mqttPublishEvent(EVT_RELAY_ON, reason);
    publishAllStates();

    #if ENABLE_LCD
        lcdNotifyWateringStart(zoneIdx);
    #endif
}

void relaySetOff(uint8_t zoneIdx, const char* reason) {
    if (zoneIdx >= CFG_MAX_ZONES || !s_relays[zoneIdx].configured) return;
    if (!s_relays[zoneIdx].on) return;
    digitalWrite(s_relays[zoneIdx].pin, LOW);
    s_relays[zoneIdx].on = false;
    mqttPublishEvent(EVT_RELAY_OFF, reason);
    publishAllStates();

    #if ENABLE_LCD
        lcdNotifyWateringEnd(zoneIdx);
    #endif
}

bool allRelaysOff() {
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        if (s_relays[i].on) return false;
    }
    return true;
}

void relayLoopAll() {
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

        if (appCfg.flowEnabled &&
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

    if (appCfg.flowEnabled &&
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