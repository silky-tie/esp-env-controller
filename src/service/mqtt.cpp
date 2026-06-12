#include "mqtt.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "config/timings.h"
#include "output/relay.h"
#include "output/wateringQueue.h"
#include "sensors/sensor_flow.h"
#include "service/task/taskManager.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebSerial.h>

// ── Rate limiting ─────────────────────────────────────────────
static uint32_t lastPublishMs = 0;
static float  s_lastPublishedLPM = 0;
static uint32_t s_lastFlowPublish = 0;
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

void mqttPublishFlow() {
    StaticJsonDocument<256> doc;
    float lpm = flowGetLPM();
    uint32_t now = millis();

    bool flowActive = lpm > 0.05f; // water moving
    bool flowChanged = abs(lpm - s_lastPublishedLPM) > 0.1f;
    bool intervalDue = (now - s_lastFlowPublish) >= MQTT_PUBLISH_INTERVAL_MS; 

    uint32_t rate = flowActive ? 10000 : MQTT_PUBLISH_INTERVAL_MS; // 10s when active, otherwise default interval

    if ((flowChanged || intervalDue) && (now - s_lastFlowPublish > rate)) {
        doc["flow_lpm"] = lpm;
        doc["flow_daily_l"] = t_flowDailyLitres;
        s_lastPublishedLPM = lpm;

        char buf[256];
        serializeJson(doc, buf, sizeof(buf));
        mqttClient.publish(TOPIC_FLOW, buf, false);

        s_lastFlowPublish = now;
    }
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

// ── Water schedule command handler ───────────────────────────
//  Expected payload (from HA):
//  { "zone": 0, "duration_s": 180, "check_soil": true, "source": "ha_schedule" }
//  or to cancel:
//  { "zone": 0, "cancel": true }
//  or to cancel all:
//  { "cancel_all": true }

static void handleWaterCmd(const String& msg) {
    StaticJsonDocument<128> doc;
    DeserializationError err = deserializeJson(doc, msg);
    if (err) {
        WebSerial.println("[MQTT] water cmd: bad JSON");
        return;
    }

    // Cancel all
    if (doc["cancel_all"] | false) {
        wateringQueueCancelAll();
        WebSerial.println("[MQTT] water: cancel_all");
        return;
    }

    uint8_t zone = doc["zone"] | 255;
    if (zone >= CFG_MAX_ZONES) {
        WebSerial.println("[MQTT] water cmd: invalid zone");
        return;
    }

    // Cancel specific zone
    if (doc["cancel"] | false) {
        wateringQueueCancelZone(zone);
        WebSerial.printf("[MQTT] water: cancel zone %d\n", zone);
        return;
    }

    // Enqueue watering job
    uint32_t durS     = doc["duration_s"] | 60;
    bool     chkSoil  = doc["check_soil"] | false;
    const char* src   = doc["source"] | "ha_schedule";

    uint32_t durMs = constrain((uint32_t)durS * 1000UL, 1000UL, RELAY_MAX_ON_MS);

    bool ok = wateringQueueAdd(zone, durMs, chkSoil, src);
    WebSerial.printf("[MQTT] water: zone=%d dur=%lus soil_check=%d queued=%d\n",
                     zone, durS, chkSoil, ok);
}

// ── Subscribe callback ────────────────────────────────────────
void mqttCallback(char* topic, byte* payload, unsigned int length) {
    String msg;
    msg.reserve(length);
    for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
    msg.trim();

    if (strcmp(topic, TOPIC_CMD_WATER) == 0) {
        handleWaterCmd(msg);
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
    mqttClient.subscribe(TOPIC_CMD_WATER);
    mqttClient.subscribe(TOPIC_CMD_TASK_DONE);
    WebSerial.println("[MQTT] Subscribed to relay + water + task cmds");
}

// ── Setup ─────────────────────────────────────────────────────
void setupMQTT() {
    mqttClient.setServer(appCfg.mqttHost, appCfg.mqttPort);
    mqttClient.setBufferSize(384);
    mqttClient.setCallback(mqttCallback);
}