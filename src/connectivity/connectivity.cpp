#include <WiFi.h>
#include <WebSerial.h>
#include <ESPAsyncWebServer.h>
#include <PubSubClient.h>
#include <time.h>

#include "connectivity/connectivity.h"
#include "config/appConfig.h"
#include "config/timings.h"
#include "service/mqtt.h"
#include "appGlobals.h"

// ── WiFi ──────────────────────────────────────────────────────
void initWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(appCfg.hostname);
    WiFi.begin(appCfg.wifiSSID, appCfg.wifiPassword);
    lastWiFiAttempt = millis();
    Serial.printf("[WiFi] Connecting to '%s'...\n", appCfg.wifiSSID);
}
 
// ── Main connectivity loop ────────────────────────────────────
void checkConnectivity() {
    uint32_t now = millis();
 
    // ── WiFi ──────────────────────────────────────────────────
    if (WiFi.status() == WL_CONNECTED) {
        lastGoodWiFi = now;

        // ── Time ──────────────────────────────────────────────────

        static bool s_timeSynced = false;
        if (!s_timeSynced)
        {
        configTime(0, 0, "pool.ntp.org");    
        setenv("TZ", "GMT0BST,M3.5.0/1,M10.5.0", 1);
        tzset();
        s_timeSynced = true;
        }        
        
    } else {
        if (now - lastWiFiAttempt >= WIFI_RECONNECT_INTERVAL_MS) {
            lastWiFiAttempt = now;
            Serial.println("[WiFi] Retrying...");
            WiFi.disconnect();
            WiFi.begin(appCfg.wifiSSID, appCfg.wifiPassword);
        }
 
        if (lastGoodWiFi > 0 && now - lastGoodWiFi > WIFI_REBOOT_TIMEOUT_MS) {
            WebSerial.println("[WiFi] Timeout — rebooting");
            ESP.restart();
        }
 
        return;
    }
 
    // ── MQTT ──────────────────────────────────────────────────
    if (!appCfg.mqttEnabled) return;
 
    if (mqttClient.connected()) {
        lastGoodMQTT = now;
        mqttClient.loop();
        mqttConnected = true;
        return;
    }
 
    mqttConnected = false;
 
    if (now - lastMqttAttempt >= MQTT_RECONNECT_INTERVAL_MS) {
        lastMqttAttempt = now;
        Serial.print("[MQTT] Connecting... ");
 
        if (mqttClient.connect(appCfg.hostname)) {
            lastGoodMQTT = now;
            mqttConnected = true;
            Serial.println("OK");
            WebSerial.println("[MQTT] Connected");
            publishAllStates();
            onMqttConnected();
        } else {
            Serial.printf("failed rc=%d\n", mqttClient.state());
        }
    }
}

// ── Time ─────────────────────────────────────────
void setupTime() {
    setenv("TZ", "GMT0BST,M3.5.0/1,M10.5.0", 1);
    tzset();
    Serial.println("[Time] TZ configured");
}
