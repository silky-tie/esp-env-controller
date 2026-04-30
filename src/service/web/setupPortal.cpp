#include "setupPortal.h"
#include "setupPortalTemplate.h"
#include "config/appConfig.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <Arduino.h>

static const char* AP_SSID = "GreenGuard-Setup";
static const char* AP_PASS = "";
static const IPAddress AP_IP(192, 168, 4, 1);

static DNSServer dnsServer;
static bool      s_active    = false;
static bool      s_doReboot  = false;   // deferred reboot flag
static uint32_t  s_rebootAt  = 0;

// ── Helpers ───────────────────────────────────────────────────
static String buildZoneCards() {
    String html;
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        const ZoneConfig& z = appCfg.zones[i];
        String checked = (i < appCfg.zoneCount && z.enabled) ? "checked" : "";
        html += "<div class='zone-card'>"
                "<div class='zone-header'>"
                "<span class='zone-num'>ZONE " + String(i + 1) + "</span>"
                "<label class='toggle'>"
                "<input type='checkbox' name='z" + String(i) + "_en' " + checked + ">"
                "<span class='slider'></span></label></div>"
                "<div class='field'><label>Zone name</label>"
                "<input type='text' name='z" + String(i) + "_name' value='" +
                String((i < appCfg.zoneCount) ? z.name : "") +
                "' maxlength='23' placeholder='e.g. Raised Bed 1'></div>"
                "</div>";
    }
    return html;
}

// ── Route handlers ────────────────────────────────────────────

static void handleRoot(AsyncWebServerRequest* req) {
    String html = FPSTR(SETUP_PAGE_WIFI);
    html.replace("%HOSTNAME%",     appCfg.hostname);
    html.replace("%MQTT_HOST%",    appCfg.mqttHost);
    html.replace("%MQTT_PORT%",    String(appCfg.mqttPort));
    // No scan on load — user presses Scan button
    html.replace("%SCAN_OPTIONS%", "<option value=''>— press Scan —</option>");
    req->send(200, "text/html", html);
}

// Scan runs synchronously but is only called when user explicitly presses Scan.
// We use WiFi.scanNetworks() with the STA side; AP_STA mode makes this work.
static void handleScan(AsyncWebServerRequest* req) {
    // Disconnect STA briefly to ensure clean scan state
    WiFi.disconnect();
    delay(100);

    int n = WiFi.scanNetworks(false, true);  // false=blocking, true=show hidden

    String json = "[";
    for (int i = 0; i < n && i < 20; i++) {
        if (i) json += ",";
        String ssid = WiFi.SSID(i);
        ssid.replace("\\", "\\\\");
        ssid.replace("\"", "\\\"");
        json += "{\"ssid\":\"" + ssid +
                "\",\"rssi\":"  + String(WiFi.RSSI(i)) +
                ",\"secure\":"  + (WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") +
                "}";
    }
    json += "]";
    WiFi.scanDelete();

    req->send(200, "application/json", json);
}

static void handleSaveWifi(AsyncWebServerRequest* req) {
    // Manual entry takes priority over dropdown
    String ssid = "";
    if (req->hasParam("ssid_manual", true))
        ssid = req->getParam("ssid_manual", true)->value();
    if (ssid.isEmpty() && req->hasParam("ssid", true))
        ssid = req->getParam("ssid", true)->value();
    ssid.trim();

    if (ssid.isEmpty()) {
        req->send(400, "text/plain", "SSID required");
        return;
    }

    strlcpy(appCfg.wifiSSID, ssid.c_str(), sizeof(appCfg.wifiSSID));

    if (req->hasParam("password", true))
        strlcpy(appCfg.wifiPassword,
                req->getParam("password", true)->value().c_str(),
                sizeof(appCfg.wifiPassword));

    if (req->hasParam("hostname", true)) {
        String h = req->getParam("hostname", true)->value();
        h.trim(); h.toLowerCase();
        if (!h.isEmpty())
            strlcpy(appCfg.hostname, h.c_str(), sizeof(appCfg.hostname));
    }

    if (req->hasParam("mqtt_host", true))
        strlcpy(appCfg.mqttHost,
                req->getParam("mqtt_host", true)->value().c_str(),
                sizeof(appCfg.mqttHost));

    if (req->hasParam("mqtt_port", true))
        appCfg.mqttPort = (uint16_t)req->getParam("mqtt_port", true)->value().toInt();

    req->redirect("/settings");
}

static void handleSettings(AsyncWebServerRequest* req) {
    String html = FPSTR(SETUP_PAGE_SETTINGS);
    html.replace("%MIN_TEMP%", String(appCfg.minTempC, 1));
    html.replace("%MAX_TEMP%", String(appCfg.maxTempC, 1));
    html.replace("%MIN_HUM%",  String(appCfg.minHumidityPct, 0));
    html.replace("%MAX_HUM%",  String(appCfg.maxHumidityPct, 0));
    html.replace("%MIN_SOIL%", String(appCfg.minSoilMoisturePct, 0));
    html.replace("%ZONE_CARDS%", buildZoneCards());
    req->send(200, "text/html", html);
}

static void handleSaveSettings(AsyncWebServerRequest* req) {
    auto getF = [&](const char* key, float fb) -> float {
        return req->hasParam(key, true) ?
               req->getParam(key, true)->value().toFloat() : fb;
    };

    appCfg.minTempC           = getF("min_temp", appCfg.minTempC);
    appCfg.maxTempC           = getF("max_temp", appCfg.maxTempC);
    appCfg.minHumidityPct     = getF("min_hum",  appCfg.minHumidityPct);
    appCfg.maxHumidityPct     = getF("max_hum",  appCfg.maxHumidityPct);
    appCfg.minSoilMoisturePct = getF("min_soil", appCfg.minSoilMoisturePct);

    appCfg.zoneCount = CFG_MAX_ZONES;
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        char nameKey[12], enKey[10];
        snprintf(nameKey, sizeof(nameKey), "z%d_name", i);
        snprintf(enKey,   sizeof(enKey),   "z%d_en",   i);
        if (req->hasParam(nameKey, true))
            strlcpy(appCfg.zones[i].name,
                    req->getParam(nameKey, true)->value().c_str(),
                    sizeof(appCfg.zones[i].name));
        appCfg.zones[i].enabled = req->hasParam(enKey, true);
    }

    appCfg.configured = true;

    // Save BEFORE sending response — ensures NVS write completes
    cfgSave(appCfg);

    // Send the saved page, then reboot via loop() after a delay
    // Never call delay() or ESP.restart() inside an async handler
    String html = FPSTR(SETUP_PAGE_SAVED);
    html.replace("%HOSTNAME%", appCfg.hostname);
    req->send(200, "text/html", html);

    // Schedule reboot for 3s later — handled in loopSetupPortal()
    s_doReboot = true;
    s_rebootAt = millis() + 3000;
}

static void handleCaptive(AsyncWebServerRequest* req) {
    req->redirect("http://192.168.4.1/");
}

// ── Public API ────────────────────────────────────────────────
void startSetupPortal(AsyncWebServer& server) {
    Serial.println("[Setup] Starting AP: " + String(AP_SSID));

    // AP_STA mode: AP for clients to connect, STA side enables WiFi scanning
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect();  // ensure STA isn't connected to anything
    delay(200);

    WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
    WiFi.softAP(AP_SSID, AP_PASS);
    delay(500);  // let AP radio fully start

    dnsServer.start(53, "*", AP_IP);

    server.on("/",              HTTP_GET,  handleRoot);
    server.on("/scan",          HTTP_GET,  handleScan);
    server.on("/settings",      HTTP_GET,  handleSettings);
    server.on("/save-wifi",     HTTP_POST, handleSaveWifi);
    server.on("/save-settings", HTTP_POST, handleSaveSettings);
    server.onNotFound(handleCaptive);

    server.begin();
    s_active = true;

    Serial.printf("[Setup] Portal ready at http://%s\n", AP_IP.toString().c_str());
}

void loopSetupPortal() {
    if (!s_active) return;

    dnsServer.processNextRequest();

    // Deferred reboot — fires after response has been sent
    if (s_doReboot && millis() >= s_rebootAt) {
        Serial.println("[Setup] Rebooting...");
        ESP.restart();
    }
}

bool setupPortalActive() {
    return s_active;
}