#include "webpage.h"
#include "htmlTemplate.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "config/nodeConfig.h"
#include "health/greenhouseHealth.h"
#include "sensors/sensor_BH1750.h"
#include "sensors/sensor_flow.h"
#include "output/relay.h"
#include "output/wateringQueue.h"
#include "service/web/sparkline.h"
#include "service/dailyStats.h"
#include "service/task/taskManager.h"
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

// ── Task summary — top 2 by priority for dashboard card ───────
static const char* taskDotClass(TaskState s) {
    switch (s) {
        case TaskState::DUE:      return "dot-due";
        case TaskState::OVERDUE:  return "dot-overdue";
        case TaskState::CRITICAL: return "dot-critical";
        default:                  return "dot-pending";
    }
}

static String taskWhenStr(int32_t days) {
    if (days < 0)  return String(-days) + "d overdue";
    if (days == 0) return "today";
    return "in " + String(days) + "d";
}

static String buildTaskSummary() {
    // Collect enabled tasks, sort by state desc then days asc
    uint8_t order[CFG_MAX_TASKS];
    uint8_t count = 0;
    for (uint8_t i = 0; i < appCfg.taskCount && i < CFG_MAX_TASKS; i++) {
        if (appCfg.tasks[i].enabled) order[count++] = i;
    }
    for (uint8_t a = 0; a < count; a++) {
        for (uint8_t b = a + 1; b < count; b++) {
            TaskStatus sa = taskGetStatus(order[a]);
            TaskStatus sb = taskGetStatus(order[b]);
            bool swap = ((uint8_t)sb.state > (uint8_t)sa.state) ||
                        ((uint8_t)sb.state == (uint8_t)sa.state &&
                         sb.daysUntilDue < sa.daysUntilDue);
            if (swap) { uint8_t t = order[a]; order[a] = order[b]; order[b] = t; }
        }
    }

    if (!count) return "<p style='font-size:.82rem;color:var(--text-dim)'>No tasks configured</p>";

    String html;
    uint8_t shown = min(count, (uint8_t)2);
    for (uint8_t n = 0; n < shown; n++) {
        uint8_t    i  = order[n];
        TaskStatus st = taskGetStatus(i);
        html += "<div class='task-row'>"
                "<span class='task-state-dot " + String(taskDotClass(st.state)) + "'></span>"
                "<span class='task-name'>" + String(appCfg.tasks[i].name) + "</span>"
                "<span class='task-when'>" + taskWhenStr(st.daysUntilDue) + "</span>"
                "</div>";
    }
    if (count > 2) {
        html += "<p style='font-size:.72rem;color:var(--text-dim);margin-top:.5rem'>"
                + String(count - 2) + " more — <a href='/tasks' style='color:var(--text-dim)'>view all</a></p>";
    }
    return html;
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

        String soilCol = "";
        if (appCfg.zones[i].role ==ZoneRole::WATER && appCfg.zones[i].soilEnabled) {
            String soilVal = isnan(t_soilMoisture[i]) ? "-" : (String((int)t_soilMoisture[i]) + "%");
            soilCol = "<div style='font-family:var(--mono);font-size:.85rem;color:var(--text-dim);"
              "flex:1;text-align:center'>"
              "<span style='font-size:.65rem;display:block;text-transform:uppercase;"
              "letter-spacing:.08em;margin-bottom:.2rem'>Soil</span>"
              "<span id='soil-z" + zi + "' style='color:var(--text)'>" + soilVal + "</span>"
              "</div>";
        } else if (appCfg.zones[i].role == ZoneRole::MIST) {
            String humVal = isnan(t_humidity) ? "—" : (String((int)t_humidity) + "%");
            soilCol = "<div style='font-family:var(--mono);font-size:.85rem;color:var(--text-dim);"
              "flex:1;text-align:center'>"
              "<span style='font-size:.65rem;display:block;text-transform:uppercase;"
              "letter-spacing:.08em;margin-bottom:.2rem'>Humidity</span>"
              "<span id='mist-hum-" + zi + "' style='color:var(--text)'>" + humVal + "</span>"
              "</div>";
        } else {
            // GENERIC or water zone with no soil sensor — empty spacer keeps layout aligned
            soilCol = "<div style='flex:1'></div>";
        }

        html += "<div style='display:flex;align-items:center;justify-content:space-between;"
                "padding:.6rem 0;border-bottom:1px solid var(--border);gap:1rem'>"
                "<div style='min-width:120px'>"
                "<div style='font-family:var(--mono);font-size:.7rem;color:var(--text-dim);"
                "text-transform:uppercase;letter-spacing:.08em'>" + name + "</div>"
                "<div class='relay-status relay-" + state + "' id='relay-" + zi + "'>" + state + "</div>"
                "</div>"
                + soilCol +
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
    html.replace("%TASK_SUMMARY%", buildTaskSummary());

    html.replace("%FLOW_LPM%",       fmtFloat(flowGetLPM(), 2));
    html.replace("%WATER_DAILY_L%",  fmtFloat(flowGetDailyLitres(), 2));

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

    if (zone >= CFG_MAX_ZONES) { req->send(400, "text/plain", "bad zone"); return; }

    if (state == "ON") {
        // Route through queue for WATER zones — ensures mutual exclusion
        // MIST zones go direct (mist controller owns them, but allow manual override)
        if (appCfg.zones[zone].role == ZoneRole::WATER) {
            uint32_t durMs = appCfg.zones[zone].waterDurationSec > 0
                           ? appCfg.zones[zone].waterDurationSec * 1000UL
                           : 120000UL;   // 2min fallback
            wateringQueueAdd(zone, durMs, false, "web_manual");
        } else {
            relaySetOn(zone, "web_manual");
        }
    } else if (state == "OFF") {
        wateringQueueCancelZone(zone);
        relaySetOff(zone, "web_manual");
    }

    req->send(200, "text/plain", relayStateStrByZone(zone));
}

    // ── Adds safety pause ───────────────────────────────────────────────
static void handleRelayPausePost(AsyncWebServerRequest* req) {
    relayPauseWateringMistDefault();
    req->send(200, "application/json", "{\"ok\":true}");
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
    json += "\"soil\":"      + (isnan(t_soilMoisture[0]) ? String("null") : String(t_soilMoisture[0], 0)) + ",";
    json += "\"relay\":"     + relays + ",";
    json += "\"relay_pause_active\":" + String(relayPauseActive() ? "true" : "false") + ",";
    json += "\"relay_pause_remaining_s\":" + String(relayPauseRemainingMs() / 1000UL) + ",";

    json += "\"health\":\""  + String(ghHealthStr(greenhouseHealth)) + "\",";

    json += "\"env_state\":\"" + String(envStateStr(envGetState())) + "\",";

    json += "\"flow_lpm\":" + String(flowGetLPM(), 2) + ",";
    json += "\"water_daily_l\":" + String(flowGetDailyLitres(), 2) + ",";    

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
        json += "{\"active\":" + String(soilFaults[i].active ? "true":"false") + 
            ",\"flow\":" + String(relayFlowFault(i) ? "true":"false");
        if (soilFaults[i].active && soilFaults[i].detail)
        json += ",\"detail\":\"" + String(soilFaults[i].detail) + "\"";
        json += ",\"zone\":" + String(i) + "}";
        }
        json += "],";
    json += "\"leak\":{\"active\":" + String(relayLeakFault() ? "true" : "false") + "}";
    json += "},";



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

static void handleConfigDump(AsyncWebServerRequest* req){
    auto b = [](bool v)         -> String { return v ? "true" : "false"; };
    auto ro = [](ZoneRole r)    -> const char* {
        switch (r) {
            case ZoneRole::WATER:   return "water";
            case ZoneRole::MIST:    return "mist";
            case ZoneRole::GENERIC: return "generic";
            default:                return "unknown";
        }
    };

    String j = "{\n";

    // ── Identity ──────────────────────────────────────────────
    j += "  \"device\":\"" + String(appCfg.hostname) + "\",\n";

    // ── Connectivity ──────────────────────────────────────────
    j += "  \"wifi_ssid\":\"" + String(appCfg.wifiSSID) + "\",\n";
    j += "  \"mqtt_host\":\"" + String(appCfg.mqttHost) + "\",\n";
    j += "  \"mqtt_port\":" + String(appCfg.mqttPort) + ",\n";
    j += "  \"mqtt_enabled\":" + b(appCfg.mqttEnabled) + ",\n";

    // ── Thresholds ────────────────────────────────────────────
    j += "  \"temp_min_c\":"      + String(appCfg.minTempC, 1)          + ",\n";
    j += "  \"temp_max_c\":"      + String(appCfg.tempMax, 1)           + ",\n";
    j += "  \"temp_night_min_c\":" + String(appCfg.tempNightMin, 1)     + ",\n";
    j += "  \"humidity_min\":"    + String(appCfg.humidityMin, 0)       + ",\n";
    j += "  \"humidity_max\":"    + String(appCfg.humidityMax, 0)       + ",\n";
    j += "  \"soil_min_pct\":"    + String(appCfg.minSoilMoisturePct,0) + ",\n";

    // ── Mist timing ───────────────────────────────────────────
    j += "  \"mist_burst_on_s\":"      + String(appCfg.mistBurstOnSec)       + ",\n";
    j += "  \"mist_cooldown_min\":"    + String(appCfg.mistBurstCooldownMin)  + ",\n";
    j += "  \"mist_daily_cap_min\":"   + String(appCfg.mistDailyCapMin)       + ",\n";
    j += "  \"relay_pause_minutes\":"  + String(appCfg.entryPauseMinutes) + ",\n";

    // ── External sensor ───────────────────────────────────────
    j += "  \"ext_temp_enabled\":" + b(appCfg.extTempEnabled) + ",\n";
    j += "  \"ext_temp_label\":\"" + String(appCfg.extTempLabel) + "\",\n";

    // - Flow Sensor -
    j += "  \"flow_sensor_pin\":" + String(appCfg.flowPin) + ",\n";
    j += "  \"flowPulsesPerLitre\":\"" + String(appCfg.flowPulsesPerLitre) + "\",\n";
    j += "  \"flow_faults_enabled\":" + b(appCfg.flowFaultsEnabled) + ",\n";

    // ── Display ───────────────────────────────────────────────
    j += "  \"spark_enabled\":"   + b(appCfg.sparkEnabled) + ",\n";

    // ── Zones ─────────────────────────────────────────────────
    j += "  \"zone_count\":"      + String(appCfg.zoneCount) + ",\n";
    j += "  \"zones\":[\n";
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        const ZoneConfig& z = appCfg.zones[i];
        j += "    {\n";
        j += "      \"id\":"            + String(i)                  + ",\n";
        j += "      \"name\":\""        + String(z.name)             + "\",\n";
        j += "      \"role\":\""        + String(ro(z.role))         + "\",\n";
        j += "      \"relay_enabled\":" + b(z.relayEnabled)          + ",\n";
        j += "      \"relay_pin\":"     + String(z.relayPin)         + ",\n";
        j += "      \"soil_enabled\":"  + b(z.soilEnabled)           + ",\n";
        j += "      \"soil_pin\":"      + String(z.soilPin)          + ",\n";
        j += "      \"soil_adc_dry\":"  + String(z.soilAdcDry)       + ",\n";
        j += "      \"soil_adc_wet\":"  + String(z.soilAdcWet)       + "\n";
        j += "    }";
        if (i < CFG_MAX_ZONES - 1) j += ",";
        j += "\n";
    }
    j += "  ]\n";
    j += "}";

    AsyncWebServerResponse* r = req->beginResponse(200, "application/json", j);
    r->addHeader("Cache-Control", "no-cache");
    req->send(r);
}

void setupWebHandlers(AsyncWebServer& server) {
    server.on("/",      HTTP_GET,  handleDashboard);
    server.on("/relay", HTTP_POST, handleRelayPost);
    server.on("/spark", HTTP_GET, handleSparkJson);
    server.on("/data",  HTTP_GET,  handleDataJson);
    server.on("/stats", HTTP_GET,  handleDailyStats);
    server.on("/config", HTTP_GET, handleConfigDump);
    server.on("/entry-pause", HTTP_POST, handleRelayPausePost);
    server.on("/spark/clear", HTTP_POST, [](AsyncWebServerRequest* req) {
        sparkClearNVS();
        req->send(200, "text/plain", "Spark NVS cleared");
});
}