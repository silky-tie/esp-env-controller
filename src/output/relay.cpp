#include "relay.h"
#include "config/timings.h"
#include "service/mqtt.h"
#include "service/events.h"
#include <Arduino.h>

struct RelayInstance {
    uint8_t  pin;
    bool     on;
    uint32_t onAt;
    bool     configured;
};

static RelayInstance s_relays[CFG_MAX_ZONES] = {};
static constexpr uint8_t RELAY_ON_LEVEL  = LOW;
static constexpr uint8_t RELAY_OFF_LEVEL = HIGH;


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

void relayLoopAll() {
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        if (!s_relays[i].configured || !s_relays[i].on) continue;
        if (millis() - s_relays[i].onAt >= RELAY_MAX_ON_MS) {
            Serial.printf("[Relay] Zone %d safety cutoff\n", i);
            relaySetOff(i, "safety_cutoff");
            mqttPublishEvent(EVT_RELAY_SAFETY_CUTOFF, nullptr);
        }
    }
}

bool relayIsOnByZone(uint8_t zoneIdx) {
    if (zoneIdx >= CFG_MAX_ZONES) return false;
    return s_relays[zoneIdx].on;
}

const char* relayStateStrByZone(uint8_t zoneIdx) {
    return relayIsOnByZone(zoneIdx) ? "ON" : "OFF";
}