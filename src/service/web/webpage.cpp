#include "webpage.h"
#include "htmlTemplate.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "config/nodeConfig.h"
#include "health/greenhouseHealth.h"
#include "sensors/sensor_BH1750.h"
#include "output/relay.h"
#include "service/web/sparkline.h"
#include "service/dailyStats.h"
#include "health/envController.h"
#include "output/mistController.h"
#include <Arduino.h>
#include <WiFi.h>

static String fmtFloat(float v, int dp = 1) {
    return isnan(v) ? "—" : String(v, dp);
}

static String uptimeStr() {
    uint32_t s = millis() / 1000;
    uint32_t m = s / 60; s %= 60;
    uint32_t h = m / 60; m %= 60;
    return String(h) + "h " + String(m) + "m " + String(s) + "s";
}

// ── Build relay zone controls for dashboard ───────────────────
static String buildRelayZones() {
    String html;
    for (uint8_t i = 0; i < appCfg.zoneCount; i++) {
        if (!appCfg.zones[i].relayEnabled) continue;
        const char* state = relayStateStrByZone(i);
        String      zi    = String(i);
        String      name  = strlen(appCfg.zones[i].name) ? appCfg.zones[i].name : ("Zone " + String(i+1));
        // Soil reading for this zone
        String soilVal = "—";
        if (appCfg.zones[i].soilEnabled) {
            soilVal = isnan(t_soilMoisture[i]) ? "—" : (String((int)t_soilMoisture[i]) + "%");
        }
        html += "<div style='display:flex;align-items:center;justify-content:space-between;"
                "padding:.6rem 0;border-bottom:1px solid var(--border);gap:1rem'>"
                "<div style='min-width:120px'>"
                "<div style='font-family:var(--mono);font-size:.7rem;color:var(--text-dim);"
                "text-transform:uppercase;letter-spacing:.08em'>" + name + "</div>"
                "<div class='relay-status relay-" + state + "' id='relay-" + zi + "'>" + state + "</div>"
                "</div>"
                "<div style='font-family:var(--mono);font-size:.85rem;color:var(--text-dim);"
                "flex:1;text-align:center'>"
                "<span style='font-size:.65rem;display:block;text-transform:uppercase;"
                "letter-spacing:.08em;margin-bottom:.2rem'>Soil</span>"
                "<span id='soil-z" + zi + "' style='color:var(--text)'>" + soilVal + "</span>"
                "</div>"
                "<div style='display:flex;gap:.5rem'>"
                "<button class='btn btn-on' onclick=\"setRelay(" + zi + ",'ON')\">ON</button>"
                "<button class='btn btn-off' onclick=\"setRelay(" + zi + ",'OFF')\">OFF</button>"
                "</div></div>";
    }
    if (!html.length()) html = "<p style='font-size:.82rem;color:var(--text-dim)'>No relay zones configured</p>";
    return html;
}

// ── GET / ─────────────────────────────────────────────────────
static void handleDashboard(AsyncWebServerRequest* req) {
    String html = FPSTR(GREENHOUSE_HTML);

    html.replace("%DEVICE%",    DEVICE_NAME);
    html.replace("%FIRM%",      FW_VERSION);
    html.replace("%HARDWARE%",  HARDWARE_NAME);
    html.replace("%HEALTH%",    ghHealthStr(greenhouseHealth));
    html.replace("%ENV_STATE%", envStateStr(envGetState()));
    html.replace("%ENV_SUB%",   "");    // populated by JS via refreshData()
    html.replace("%LUX_ICON%",  "");    // populated by JS via refreshData()
    html.replace("%GRAFANA_URL%", String(appCfg.grafanaUrl));

    html.replace("%AIR_TEMP%",  fmtFloat(t_airTemp,  1));
    html.replace("%HUMIDITY%",  fmtFloat(t_humidity, 1));
    html.replace("%PRESSURE%",  fmtFloat(t_pressure, 1));
    html.replace("%EXT_TEMP%",  fmtFloat(t_extTemp,  1));
    html.replace("%EXT_LABEL%", String(appCfg.extTempLabel));
    html.replace("%EXT_ENABLED%", appCfg.extTempEnabled ? "block" : "none");
    html.replace("%LIGHT%", fmtFloat(t_lux, 0));
    html.replace("%LUX_LEVEL%", luxLevelStr((LuxLevel)t_luxLevel));
    html.replace("%TEMP_MIN%",  String(appCfg.minTempC, 1));
    html.replace("%TEMP_MAX%",  String(appCfg.maxTempC, 1));
    html.replace("%RELAY_ZONES%", buildRelayZones());

    bool wifiOK = WiFi.status() == WL_CONNECTED;
    // RSSI → 1-3 bar level
    int rssi = wifiOK ? WiFi.RSSI() : 0;
    int bars = !wifiOK ? 0 : (rssi >= -60 ? 3 : rssi >= -75 ? 2 : 1);
    html.replace("%WIFI_STATUS%", wifiOK ? WiFi.localIP().toString() : "Disconnected");
    html.replace("%WIFI_DOT%",    wifiOK ? "dot-green" : "dot-red");
    html.replace("%MQTT_STATUS%", mqttConnected ? "Connected" : "Disconnected");
    html.replace("%MQTT_DOT%",    mqttConnected ? "dot-green" : "dot-red");
    html.replace("%UPTIME%",      uptimeStr());
    html.replace("%RSSI_B1%", bars >= 1 ? "lit" : "");
    html.replace("%RSSI_B2%", bars >= 2 ? "lit" : "");
    html.replace("%RSSI_B3%", bars >= 3 ? "lit" : "");

    req->send(200, "text/html", html);
}

// ── POST /relay ───────────────────────────────────────────────
static void handleRelayPost(AsyncWebServerRequest* req) {
    uint8_t zone  = 0;
    String  state = "";
    if (req->hasParam("zone",  true)) zone  = req->getParam("zone",  true)->value().toInt();
    if (req->hasParam("state", true)) state = req->getParam("state", true)->value();
    if (state == "ON")  relaySetOn (zone, "web");
    if (state == "OFF") relaySetOff(zone, "web");
    req->send(200, "text/plain", relayStateStrByZone(zone));
}

// ── GET /data ─────────────────────────────────────────────────
static void handleDataJson(AsyncWebServerRequest* req) {
    // Build relay states array
    String relays = "[";
    for (uint8_t i = 0; i < appCfg.zoneCount; i++) {
        if (i) relays += ",";
        relays += "\"" + String(relayStateStrByZone(i)) + "\"";
    }
    relays += "]";

    String json = "{";
    json += "\"air_temp\":"  + (isnan(t_airTemp)      ? String("null") : String(t_airTemp, 1))  + ",";
    json += "\"humidity\":"  + (isnan(t_humidity)     ? String("null") : String(t_humidity, 1)) + ",";
    json += "\"pressure\":"  + (isnan(t_pressure)     ? String("null") : String(t_pressure, 1)) + ",";
    json += "\"ext_temp\":"  + (isnan(t_extTemp)      ? String("null") : String(t_extTemp, 1))  + ",";
    json += "\"lux\":"       + (isnan(t_lux)          ? String("null") : String(t_lux, 0))       + ",";
    json += "\"lux_level\":\"" + String(luxLevelStr((LuxLevel)t_luxLevel)) + "\",";
    json += "\"lux\":"         + (isnan(t_lux) ? String("null") : String(t_lux, 0)) + ",";
    json += "\"soil\":"      + (isnan(t_soilMoisture[0]) ? String("null") : String(t_soilMoisture[0], 0)) + ",";
    json += "\"relay\":"     + relays + ",";
    json += "\"health\":\""  + String(ghHealthStr(greenhouseHealth)) + "\",";

    json += "\"env_state\":\"" + String(envStateStr(envGetState())) + "\",";
    

    json += "\"faults\":{";
    json += "\"temp\":{\"active\":" + String(faultAirTemp.active ? "true":"false");
    if (faultAirTemp.active && faultAirTemp.detail)
    json += ",\"detail\":\"" + String(faultAirTemp.detail) + "\"";
    json += "},";
    json += "\"humidity\":{\"active\":" + String(faultHumidity.active ? "true":"false");
    if (faultHumidity.active && faultHumidity.detail)
    json += ",\"detail\":\"" + String(faultHumidity.detail) + "\"";
    json += "},";
    json += "\"soil\":[";
    for (uint8_t i = 0; i < appCfg.zoneCount && i < CFG_MAX_ZONES; i++) {
        if (i) json += ",";
        json += "{\"active\":" + String(soilFaults[i].active ? "true":"false");
        if (soilFaults[i].active && soilFaults[i].detail)
        json += ",\"detail\":\"" + String(soilFaults[i].detail) + "\"";
        json += ",\"zone\":" + String(i) + "}";
        }
    json += "]},";



    json += "\"uptime\":\""  + uptimeStr() + "\"" + ",";
    // handleDataJson() in webpage.cpp — add one field:
    json += "\"spark_en\":" + String(appCfg.sparkEnabled ? "true" : "false") + ",";

    // Per-zone soil array
    json += "\"soil_zones\":[";
    for (uint8_t i = 0; i < appCfg.zoneCount; i++) {
        if (i) json += ",";
        if (appCfg.zones[i].soilEnabled && !isnan(t_soilMoisture[i]))
    json += String((int)t_soilMoisture[i]);
        else
            json += "null";
    }
    json += "],";
    int rssiNow = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0;
    int barsNow = (WiFi.status() != WL_CONNECTED) ? 0 : (rssiNow >= -60 ? 3 : rssiNow >= -75 ? 2 : 1);
    json += "\"rssi_bars\":" + String(barsNow) + ",";
    
    struct tm ti;
    if (getLocalTime(&ti)) {
        char timeBuf[20];
        strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", &ti);
        json += "\"time\":\"" + String(timeBuf) + "\",";

        char dateBuf[14];
        strftime(dateBuf, sizeof(dateBuf), "%d %b %Y", &ti);
        json += "\"date\":\"" + String(dateBuf) + "\"";
    } else {
        json += "\"time\":\"--:--:--\",";
        json += "\"date\":\"No NTP\"";
    }

    json += "}";

    req->send(200, "application/json", json);
}

// ── GET /spark ────────────────────────────────────────────────
static void handleSparkJson(AsyncWebServerRequest* req) {
    auto appendBuf = [](String& j, const SparkBuffer& buf) {
        float tmp[SPARKLINE_POINTS];
        uint16_t n = buf.ordered(tmp, SPARKLINE_POINTS);
        j += "[";
        for (uint16_t i = 0; i < n; i++) {
            if (i) j += ",";
            j += isnan(tmp[i]) ? "null" : String(tmp[i], 1);
        }
        j += "]";
    };
 
    String json;
    json.reserve(SPARKLINE_POINTS * 6);
    json += "{";
    json += "\"temp\":";  appendBuf(json, sparkTemp);
    json += ",\"hum\":";  appendBuf(json, sparkHumidity);
    json += ",\"ext\":";  appendBuf(json, sparkExtTemp);
    json += ",\"lux\":";  appendBuf(json, sparkLux);
    json += ",\"pressure\":"; appendBuf(json, sparkPressure);
    json += ",\"soil\":{";
    bool first = true;
    for (uint8_t i = 0; i < appCfg.zoneCount && i < 4; i++) {
        if (!appCfg.zones[i].soilEnabled) continue;
        if (!first) json += ",";
        json += "\"" + String(i) + "\":";
        appendBuf(json, sparkSoil[i]);
        first = false;
    }
    json += "}}";
 
    AsyncWebServerResponse* r = req->beginResponse(200, "application/json", json);
    r->addHeader("Cache-Control", "no-cache");
    req->send(r);
}

static void handleDailyStats(AsyncWebServerRequest* req) {
    AsyncWebServerResponse* r = req->beginResponse(
        200, "application/json", dailyStatsLiveJson());  // ← live, not finalised
    r->addHeader("Cache-Control", "no-cache");
    req->send(r);
}

void setupWebHandlers(AsyncWebServer& server) {
    server.on("/",      HTTP_GET,  handleDashboard);
    server.on("/relay", HTTP_POST, handleRelayPost);
    server.on("/spark", HTTP_GET, handleSparkJson);
    server.on("/data",  HTTP_GET,  handleDataJson);
    server.on("/stats", HTTP_GET,  handleDailyStats);
}

