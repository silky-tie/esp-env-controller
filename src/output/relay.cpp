#include "relay.h"
#include "config/pins.h"
#include "config/timings.h"
#include "service/mqtt.h"
#include "service/events.h"
#include <Arduino.h>

static uint32_t s_relayOnAt = 0;

void setupRelay() {
    pinMode(PIN_RELAY_WATER, OUTPUT);
    digitalWrite(PIN_RELAY_WATER, LOW);   // relay off on boot
    relayMode = RELAY_OFF;
    Serial.println("[Relay] OK");
}

void relayOn(const char* reason) {
    if (relayIsOn()) return;  // already on

    digitalWrite(PIN_RELAY_WATER, HIGH);
    relayMode  = RELAY_MANUAL_ON;
    s_relayOnAt = millis();

    mqttPublishEvent(EVT_RELAY_ON, reason);
    publishAllStates();
}

void relayOff(const char* reason) {
    if (!relayIsOn()) return;  // already off

    digitalWrite(PIN_RELAY_WATER, LOW);
    relayMode = RELAY_OFF;

    mqttPublishEvent(EVT_RELAY_OFF, reason);
    publishAllStates();
}

void loopRelay() {
    // Safety cutoff — never let relay stay on longer than configured max
    if (relayIsOn() && (millis() - s_relayOnAt >= RELAY_MAX_ON_MS)) {
        relayOff("safety_cutoff");
        mqttPublishEvent(EVT_RELAY_SAFETY_CUTOFF, nullptr);
    }
}

bool relayIsOn() {
    return relayMode != RELAY_OFF;
}

const char* relayStateStr() {
    return relayIsOn() ? "ON" : "OFF";
}