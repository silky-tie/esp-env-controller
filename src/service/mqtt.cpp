#include "mqtt.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "config/timings.h"
#include "output/relay.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebSerial.h>

// ── Rate limiting ─────────────────────────────────────────────
static uint32_t lastPublishMs = 0;

bool mqttPublishDue() {
    if (!mqttClient.connected()) return false;
    if (millis() - lastPublishMs >= MQTT_PUBLISH_INTERVAL_MS) {
        lastPublishMs = millis();
        return true;
    }
    return false;
}

// ── Telemetry ─────────────────────────────────────────────────
void mqttPublishTelemetry() {
    if (!mqttPublishDue()) return;

    StaticJsonDocument<256> doc;
    // ArduinoJson serializes NAN as null automatically — no ternary needed
    doc["air_temp"]      = t_airTemp;
    doc["humidity"]      = t_humidity;
    doc["pressure"]      = t_pressure;
    doc["soil_moisture"] = t_soilMoisture;
    doc["uptime_s"]      = millis() / 1000;

    char buf[256];
    serializeJson(doc, buf, sizeof(buf));
    mqttClient.publish(TOPIC_TELEMETRY, buf, false);
}

// ── Events ────────────────────────────────────────────────────
void mqttPublishEvent(GHEventType evt, const char* detail) {
    StaticJsonDocument<128> doc;
    doc["event"]   = eventToString(evt);
    doc["time_ms"] = millis();
    if (detail) doc["detail"] = detail;

    char buf[128];
    serializeJson(doc, buf, sizeof(buf));

    mqttClient.publish(TOPIC_EVENTS, buf, false);

    // Mirror to WebSerial
    WebSerial.printf("[EVT] %s%s%s\n",
        eventToString(evt),
        detail ? " — " : "",
        detail ? detail : "");
}

// ── State publishing ──────────────────────────────────────────
void mqttPublishState(const char* topic, const char* value) {
    mqttClient.publish(topic, value, true);  // retained
}

void publishAllStates() {
    if (!mqttClient.connected()) return;
    for (size_t i = 0; i < statesCount; i++) {
        mqttPublishState(states[i].topic, states[i].getValue());
    }
}

// ── Relay command handler ─────────────────────────────────────
static void handleRelayCmd(const String& msg) {
    if (msg == "ON")  relayOn("mqtt");
    if (msg == "OFF") relayOff("mqtt");
}

// ── Subscribe callback ────────────────────────────────────────
void mqttCallback(char* topic, byte* payload, unsigned int length) {
    String msg;
    msg.reserve(length);
    for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
    msg.trim();

    if (strcmp(topic, TOPIC_CMD_RELAY) == 0) {
        handleRelayCmd(msg);
    }
    // Add more topic handlers here as expanding functionality (e.g. config updates)
}

void onMqttConnected() {
    mqttClient.subscribe(TOPIC_CMD_RELAY);
    WebSerial.println("[MQTT] Subscribed to relay cmd");
}

// ── Setup ─────────────────────────────────────────────────────
void setupMQTT() {
    mqttClient.setServer(appCfg.mqttHost, appCfg.mqttPort);
    mqttClient.setBufferSize(384);
    mqttClient.setCallback(mqttCallback);
}