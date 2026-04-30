#include "webpage.h"
#include "htmlTemplate.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "health/greenhouseHealth.h"
#include "output/relay.h"
#include <Arduino.h>
#include <WiFi.h>

// ── Helpers ───────────────────────────────────────────────────
static String fmtFloat(float v, int dp = 1) {
    if (isnan(v)) return "—";
    return String(v, dp);
}

static String uptimeStr() {
    uint32_t s = millis() / 1000;
    uint32_t m = s / 60; s %= 60;
    uint32_t h = m / 60; m %= 60;
    return String(h) + "h " + String(m) + "m " + String(s) + "s";
}

// ── GET / — full dashboard ────────────────────────────────────
static void handleDashboard(AsyncWebServerRequest* req) {
    String html = FPSTR(GREENHOUSE_HTML);

    html.replace("%DEVICE%",    DEVICE_NAME);
    html.replace("%FIRM%",      FW_VERSION);
    html.replace("%HARDWARE%",  HARDWARE_NAME);

    const char* health = ghHealthStr(greenhouseHealth);
    html.replace("%HEALTH%",    health);

    html.replace("%AIR_TEMP%",  fmtFloat(t_airTemp,  1));
    html.replace("%HUMIDITY%",  fmtFloat(t_humidity, 1));
    html.replace("%PRESSURE%",  fmtFloat(t_pressure, 1));
    html.replace("%SOIL%",      fmtFloat(t_soilMoisture, 0));
    html.replace("%SOIL_STATUS%", isnan(t_soilMoisture) ? "sensor not enabled" : "");

    html.replace("%TEMP_MIN%",  String(appCfg.minTempC, 1));
    html.replace("%TEMP_MAX%",  String(appCfg.maxTempC, 1));

    html.replace("%RELAY_STATE%", relayStateStr());

    bool wifiOK = WiFi.status() == WL_CONNECTED;
    html.replace("%WIFI_STATUS%", wifiOK ? WiFi.localIP().toString() : "Disconnected");
    html.replace("%WIFI_DOT%",    wifiOK ? "dot-green" : "dot-red");

    html.replace("%MQTT_STATUS%", mqttConnected ? "Connected" : "Disconnected");
    html.replace("%MQTT_DOT%",    mqttConnected ? "dot-green" : "dot-red");

    html.replace("%UPTIME%",    uptimeStr());
    html.replace("%IP%",        wifiOK ? WiFi.localIP().toString() : "—");

    req->send(200, "text/html", html);
}

// ── POST /relay — manual relay control ───────────────────────
static void handleRelayPost(AsyncWebServerRequest* req) {
    if (req->hasParam("state", true)) {
        String state = req->getParam("state", true)->value();
        if (state == "ON")  relayOn("web");
        if (state == "OFF") relayOff("web");
    }
    req->send(200, "text/plain", relayStateStr());
}

// ── GET /data — JSON for live refresh ────────────────────────
static void handleDataJson(AsyncWebServerRequest* req) {
    String json = "{";
    json += "\"air_temp\":"  + (isnan(t_airTemp)      ? String("null") : String(t_airTemp, 1))      + ",";
    json += "\"humidity\":"  + (isnan(t_humidity)     ? String("null") : String(t_humidity, 1))     + ",";
    json += "\"pressure\":"  + (isnan(t_pressure)     ? String("null") : String(t_pressure, 1))     + ",";
    json += "\"soil\":"      + (isnan(t_soilMoisture) ? String("null") : String(t_soilMoisture, 0)) + ",";
    json += "\"relay\":\""   + String(relayStateStr()) + "\",";
    json += "\"health\":\""  + String(ghHealthStr(greenhouseHealth)) + "\",";
    json += "\"uptime\":\""  + uptimeStr() + "\"";
    json += "}";

    req->send(200, "application/json", json);
}

// ── Register all routes ───────────────────────────────────────
void setupWebHandlers(AsyncWebServer& server) {
    server.on("/",      HTTP_GET,  handleDashboard);
    server.on("/relay", HTTP_POST, handleRelayPost);
    server.on("/data",  HTTP_GET,  handleDataJson);
}