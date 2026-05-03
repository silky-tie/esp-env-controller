// ═══════════════════════════════════════════════════════════════
//  GreenGuard — main.cpp
//  Identity, shared globals, and boot-mode decision.
//  Configuration lives in nodeConfig.cpp.
//  Runtime settings live in NVS via config/appConfig.
// ═══════════════════════════════════════════════════════════════

const char* DEVICE_NAME   = "greenhouse-node01";
const char* FW_VERSION    = "ESP-botanic v1.1.0";
const char* HARDWARE_NAME = "ESP32 WROOM";

#include <Arduino.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include <ESPAsyncWebServer.h>
#include <ElegantOTA.h>
#include <WebSerial.h>

#include "appGlobals.h"
#include "config/appConfig.h"
#include "config/nodeConfig.h"
#include "service/web/setupPortal.h"

// ── Shared globals ────────────────────────────────────────────
WiFiClient       wifiClient;
PubSubClient     mqttClient(wifiClient);
bool             mqttConnected    = false;
GreenhouseHealth greenhouseHealth = GH_OK;
RelayMode        relayMode        = RELAY_OFF;
uint32_t         relayOnAt        = 0;
unsigned long    lastGoodWiFi     = 0;
unsigned long    lastGoodMQTT     = 0;
unsigned long    lastWiFiAttempt  = 0;
unsigned long    lastMqttAttempt  = 0;
float            t_airTemp        = NAN;
float            t_humidity       = NAN;
float            t_pressure       = NAN;
float            t_lux            = NAN;
float t_soilMoisture[CFG_MAX_ZONES] = { NAN, NAN, NAN, NAN };
float            t_extTemp        = NAN;
bool             debugEnabled     = false;

AsyncWebServer server(80);

void setup() {
    Serial.begin(115200);
    Serial.printf("\n[boot] %s — %s\n", DEVICE_NAME, FW_VERSION);

    cfgLoad(appCfg);

    if (!appCfg.configured) {
        // First boot (or after factory reset) — start setup portal
        Serial.println("[boot] Not configured — starting setup portal");
        startSetupPortal(server);
        return;
    }

    // Normal boot
    setupNode();
    WebSerial.begin(&server);
    ElegantOTA.begin(&server);
    server.begin();
    Serial.println("[boot] complete");
}

void loop() {
    if (setupPortalActive()) {
        loopSetupPortal();
        return;
    }

    ElegantOTA.loop();
    loopNode();
}

/* ── Changelog ──────────────────────────────────────────────────
v1.1.0  Updated firmware with improved sensor handling. Multi-zone relay/soil/DS18B20. External temp sensor.
        Soil moisture rolling average. Settings calibration UI.
v1.0.0  Initial greenhouse firmware.
*/