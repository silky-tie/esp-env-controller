#include "mqtt.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "config/timings.h"
#include "output/relay.h"
#include "service/task/taskManager.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebSerial.h>

// ── Rate limiting ─────────────────────────────────────────────
static uint32_t lastPublishMs = 0;
static uint32_t lastRelayPublishMs = 0;

bool mqttPublishDue() {
    if (!mqttClient.connected()) return false;
    if (millis() - lastPublishMs >= MQTT_PUBLISH_INTERVAL_MS) {
        lastPublishMs = millis();
        return true;
    }
    return false;
}

bool mqttRelayPublishDue() {
    if (!mqttClient.connected()) return false;

    // Use fast interval if any relay is on, slow background otherwise
    bool anyOn = false;
    for (uint8_t i = 0; i < appCfg.zoneCount; i++) {
        if (relayIsOnByZone(i)) { anyOn = true; break; }
    }

    uint32_t interval = anyOn ? MQTT_RELAY_PUBLISH_INTERVAL_MS 
                               : MQTT_RELAY_BACKGROUND_INTERVAL_MS;

    if (millis() - lastRelayPublishMs >= interval) {
        lastRelayPublishMs = millis();
        return true;
    }
    return false;
}

// ── Telemetry ─────────────────────────────────────────────────
void mqttPublishTelemetry() {
    if (!mqttPublishDue()) return;

    // Size: base ~150 + ext_temp ~20 + 4 zones ~80 each = ~500 max
    StaticJsonDocument<512> doc;

    // ── Fixed sensors ──────────────────────────────────────────
    // ArduinoJson serialises NAN → null automatically
    doc["air_temp"]  = t_airTemp;
    doc["humidity"]  = t_humidity;
    doc["pressure"]  = t_pressure;
    doc["light_lux"] = t_lux;

    // ── External temp — only include key if enabled ────────────
    if (appCfg.extTempEnabled)
        doc["ext_temp"] = t_extTemp;   // still null if NAN, but key is present

    if (appCfg.extTempEnabled)
        doc["temp_diff"] = t_airTemp - t_extTemp;

    // ── Zones — only include enabled ones ─────────────────────
    JsonArray zones = doc.createNestedArray("zones");
    for (uint8_t i = 0; i < appCfg.zoneCount; i++) {
        const ZoneConfig& z = appCfg.zones[i];
        if (!z.soilEnabled && !z.relayEnabled) continue;  // skip fully unconfigured zones

        JsonObject zobj = zones.createNestedObject();
        zobj["id"]   = i;
        zobj["name"] = z.name;

        if (z.soilEnabled) {
            // soilSlots[i].value via t_soilMoisture alias for zone 0;
            // future: pass soilSlots array or extend globals for multi-zone
            zobj["soil"] = t_soilMoisture[i];
        }
        if (z.relayEnabled)
            zobj["relay"] = relayStateStrByZone(i);
    }

    doc["uptime_s"] = millis() / 1000;

    char buf[512];
    serializeJson(doc, buf, sizeof(buf));
    mqttClient.publish(TOPIC_TELEMETRY, buf, false);
}

void mqttPublishRelayStatus() {
    if (!mqttRelayPublishDue()) return;

    StaticJsonDocument<384> doc;

    // ── Zones — only include enabled ones ─────────────────────
    JsonArray zones = doc.createNestedArray("zones");
    for (uint8_t i = 0; i < appCfg.zoneCount; i++) {
        const ZoneConfig& z = appCfg.zones[i];
        if (!z.soilEnabled && !z.relayEnabled) continue;  // skip fully unconfigured zones

        JsonObject zobj = zones.createNestedObject();
        zobj["id"]   = i;
        zobj["name"] = z.name;

        if (z.relayEnabled)
            zobj["relay"] = relayStateStrByZone(i);
    }

    char buf[384];
    serializeJson(doc, buf, sizeof(buf));
    mqttClient.publish(TOPIC_STATE_RELAY, buf, true);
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

//── Daily stats publishing ──────────────────────────────────────────
void mqttPublishDaily(const char* topic, const char* value) {
    mqttClient.publish(topic, value, false);  // retained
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
    else if (strcmp(topic, TOPIC_CMD_TASK_DONE) == 0) {
        // Payload: task id string e.g. "feed_tomatoes"
        // or JSON: {"id":"feed_tomatoes"}
        String id = msg;
        if (msg.startsWith("{")) {
            StaticJsonDocument<64> doc;
            if (deserializeJson(doc, msg) == DeserializationError::Ok)
                id = doc["id"] | "";
        }
        if (id.length()) taskMarkDoneById(id.c_str(), 0);
    }
    // Add more topic handlers here as expanding functionality (e.g. config updates)

}

void onMqttConnected() {
    mqttClient.subscribe(TOPIC_CMD_RELAY);
    mqttClient.subscribe(TOPIC_CMD_TASK_DONE);
    WebSerial.println("[MQTT] Subscribed to relay + task cmds");
}

// ── Setup ─────────────────────────────────────────────────────
void setupMQTT() {
    mqttClient.setServer(appCfg.mqttHost, appCfg.mqttPort);
    mqttClient.setBufferSize(384);
    mqttClient.setCallback(mqttCallback);
}