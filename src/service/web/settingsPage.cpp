#include "settingsPage.h"
#include "config/appConfig.h"
#include <Arduino.h>

// ── Inline HTML — same design language as dashboard ───────────
static const char SETTINGS_HTML[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Settings — ESP-Botanic</title>
<style>
  :root {
    --bg:#0e1210; --surface:#161c18; --border:#2a3830;
    --green:#4ade80; --green-dim:#2d6b45; --text:#d4e4d8;
    --text-dim:#607868; --red:#f87171; --amber:#fbbf24;
    --mono:'Courier New',monospace; --radius:4px;
  }
  * { box-sizing:border-box; margin:0; padding:0; }
  body { background:var(--bg); color:var(--text); font-family:sans-serif;
         font-size:15px; min-height:100vh; padding-bottom:3rem; }
  header { border-bottom:1px solid var(--border); padding:1.2rem 1.5rem;
           display:flex; align-items:center; gap:1rem; }
  header h1 { font-family:var(--mono); font-size:0.95rem; color:var(--green);
              letter-spacing:0.08em; }
  a.back { font-family:var(--mono); font-size:0.75rem; color:var(--text-dim);
           text-decoration:none; margin-left:auto; }
  a.back:hover { color:var(--green); }
  .page { max-width:480px; margin:0 auto; padding:2rem 1.5rem; }
  h2 { font-size:1.1rem; margin-bottom:1.8rem; }
  h3 { font-size:0.8rem; font-family:var(--mono); letter-spacing:0.1em;
       color:var(--text-dim); text-transform:uppercase; margin:1.8rem 0 1rem;
       padding-bottom:0.5rem; border-bottom:1px solid var(--border); }
  .field { margin-bottom:1rem; }
  label { display:block; font-size:0.73rem; font-family:var(--mono);
          letter-spacing:0.08em; color:var(--text-dim); margin-bottom:0.4rem;
          text-transform:uppercase; }
  .range-row { display:grid; grid-template-columns:1fr 1fr; gap:0.75rem; }
  input[type=text],input[type=number],input[type=password] {
    width:100%; background:var(--surface); border:1px solid var(--border);
    color:var(--text); padding:0.6rem 0.8rem; border-radius:var(--radius);
    font-size:0.95rem; font-family:inherit; outline:none; }
  input:focus { border-color:var(--green-dim); }
  .zone-card { background:var(--surface); border:1px solid var(--border);
               border-radius:var(--radius); padding:1rem; margin-bottom:0.75rem; }
  .zone-header { display:flex; align-items:center; gap:0.75rem; margin-bottom:0.75rem; }
  .zone-num { font-family:var(--mono); font-size:0.7rem; color:var(--text-dim);
              background:var(--bg); border:1px solid var(--border);
              padding:0.2rem 0.5rem; border-radius:2px; }
  .toggle { position:relative; width:42px; height:24px; margin-left:auto; }
  .toggle input { opacity:0; width:0; height:0; }
  .slider { position:absolute; inset:0; background:var(--border);
            border-radius:24px; cursor:pointer; transition:background 0.2s; }
  .slider:before { content:''; position:absolute; width:18px; height:18px;
                   left:3px; bottom:3px; background:var(--text-dim);
                   border-radius:50%; transition:transform 0.2s; }
  input:checked + .slider { background:var(--green-dim); }
  input:checked + .slider:before { transform:translateX(18px); background:var(--green); }
  .danger-zone { border-color:#3a2020; }
  .danger-zone h3 { color:var(--red); border-color:#3a2020; }
  .btn-row { display:flex; gap:0.75rem; margin-top:2rem; }
  .btn-save { flex:1; background:var(--green-dim); color:var(--green);
              border:1px solid var(--green-dim); padding:0.75rem;
              border-radius:var(--radius); font-size:0.9rem; font-weight:600;
              font-family:var(--mono); letter-spacing:0.06em; cursor:pointer; }
  .btn-danger { background:transparent; border:1px solid #3a2020;
                color:var(--red); padding:0.75rem 1.2rem;
                border-radius:var(--radius); font-size:0.82rem;
                font-family:var(--mono); cursor:pointer; }
  #save-msg { display:none; margin-top:1rem; padding:0.75rem 1rem;
              background:#14391f; border:1px solid var(--green-dim);
              border-radius:var(--radius); color:var(--green);
              font-family:var(--mono); font-size:0.82rem; }
</style>
</head>
<body>
<header>
  <h1>&#9650; ESP-BOTANIC</h1>
  <a class="back" href="/">&#8592; Dashboard</a>
</header>
<div class="page">
  <h2>Settings</h2>

  <form id="settings-form" action="/settings/save" method="POST">

    <h3>Temperature</h3>
    <div class="range-row">
      <div class="field"><label>Min (°C)</label>
        <input type="number" name="min_temp" value="%MIN_TEMP%" step="0.5" min="-10" max="50"></div>
      <div class="field"><label>Max (°C)</label>
        <input type="number" name="max_temp" value="%MAX_TEMP%" step="0.5" min="-10" max="50"></div>
    </div>

    <h3>Humidity</h3>
    <div class="range-row">
      <div class="field"><label>Min (%)</label>
        <input type="number" name="min_hum" value="%MIN_HUM%" step="1" min="0" max="100"></div>
      <div class="field"><label>Max (%)</label>
        <input type="number" name="max_hum" value="%MAX_HUM%" step="1" min="0" max="100"></div>
    </div>

    <h3>Soil Moisture</h3>
    <div class="field" style="max-width:160px">
      <label>Min (%)</label>
      <input type="number" name="min_soil" value="%MIN_SOIL%" step="1" min="0" max="100">
    </div>

    <h3>MQTT Broker</h3>
    <div class="field"><label>Host / IP</label>
      <input type="text" name="mqtt_host" value="%MQTT_HOST%" maxlength="64"></div>
    <div class="field"><label>Port</label>
      <input type="number" name="mqtt_port" value="%MQTT_PORT%" min="1" max="65535"
             style="width:120px"></div>

    <h3>Watering Zones</h3>
    %ZONE_CARDS%

    <div class="btn-row">
      <button type="submit" class="btn-save">Save Settings</button>
    </div>
    <div id="save-msg">&#10003; Settings saved to device memory</div>

  </form>

  <h3 style="margin-top:2.5rem; color:var(--red); border-color:#3a2020">Factory Reset</h3>
  <p style="font-size:0.82rem; color:var(--text-dim); margin-bottom:1rem; line-height:1.5">
    Clears all saved settings including WiFi credentials.<br>
    Device will reboot into setup mode.
  </p>
  <form action="/settings/reset" method="POST"
        onsubmit="return confirm('Factory reset? This will erase all settings.')">
    <button type="submit" class="btn-danger">Factory Reset</button>
  </form>
</div>

<script>
  // AJAX save — no full page reload
  document.getElementById('settings-form').addEventListener('submit', function(e) {
    e.preventDefault();
    const data = new FormData(this);
    // Manually add unchecked checkboxes (they're omitted from FormData)
    document.querySelectorAll('input[type=checkbox]').forEach(cb => {
      if (!cb.checked) data.append(cb.name, 'off');
    });
    fetch('/settings/save', { method:'POST', body: new URLSearchParams(data) })
      .then(r => r.text())
      .then(() => {
        const msg = document.getElementById('save-msg');
        msg.style.display = 'block';
        setTimeout(() => msg.style.display = 'none', 3000);
      });
  });
</script>
</body>
</html>
)html";

// ── Helpers ───────────────────────────────────────────────────
static String buildSettingsZoneCards() {
    String html;
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        const ZoneConfig& z = appCfg.zones[i];
        String checked = (i < appCfg.zoneCount && z.enabled) ? "checked" : "";
        String name    = (i < appCfg.zoneCount) ? String(z.name) : "";

        html += "<div class='zone-card'>"
                "<div class='zone-header'>"
                "<span class='zone-num'>ZONE " + String(i + 1) + "</span>"
                "<label class='toggle'>"
                "<input type='checkbox' name='z" + String(i) + "_en' " + checked + ">"
                "<span class='slider'></span></label></div>"
                "<div class='field'><label>Zone name</label>"
                "<input type='text' name='z" + String(i) + "_name' value='" + name +
                "' maxlength='23' placeholder='e.g. Raised Bed " + String(i+1) + "'>"
                "</div></div>";
    }
    return html;
}

// ── Handlers ──────────────────────────────────────────────────
static void handleSettingsGet(AsyncWebServerRequest* req) {
    String html = FPSTR(SETTINGS_HTML);
    html.replace("%MIN_TEMP%",  String(appCfg.minTempC, 1));
    html.replace("%MAX_TEMP%",  String(appCfg.maxTempC, 1));
    html.replace("%MIN_HUM%",   String(appCfg.minHumidityPct, 0));
    html.replace("%MAX_HUM%",   String(appCfg.maxHumidityPct, 0));
    html.replace("%MIN_SOIL%",  String(appCfg.minSoilMoisturePct, 0));
    html.replace("%MQTT_HOST%", String(appCfg.mqttHost));
    html.replace("%MQTT_PORT%", String(appCfg.mqttPort));
    html.replace("%ZONE_CARDS%", buildSettingsZoneCards());
    req->send(200, "text/html", html);
}

static void handleSettingsSave(AsyncWebServerRequest* req) {
    auto getF = [&](const char* key, float fb) -> float {
        return req->hasParam(key, true) ?
               req->getParam(key, true)->value().toFloat() : fb;
    };

    appCfg.minTempC           = getF("min_temp",  appCfg.minTempC);
    appCfg.maxTempC           = getF("max_temp",  appCfg.maxTempC);
    appCfg.minHumidityPct     = getF("min_hum",   appCfg.minHumidityPct);
    appCfg.maxHumidityPct     = getF("max_hum",   appCfg.maxHumidityPct);
    appCfg.minSoilMoisturePct = getF("min_soil",  appCfg.minSoilMoisturePct);

    if (req->hasParam("mqtt_host", true))
        strlcpy(appCfg.mqttHost,
                req->getParam("mqtt_host", true)->value().c_str(),
                sizeof(appCfg.mqttHost));
    if (req->hasParam("mqtt_port", true))
        appCfg.mqttPort = (uint16_t)req->getParam("mqtt_port", true)->value().toInt();

    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        char nameKey[12], enKey[10];
        snprintf(nameKey, sizeof(nameKey), "z%d_name", i);
        snprintf(enKey,   sizeof(enKey),   "z%d_en",   i);
        if (req->hasParam(nameKey, true))
            strlcpy(appCfg.zones[i].name,
                    req->getParam(nameKey, true)->value().c_str(),
                    sizeof(appCfg.zones[i].name));
        // checkbox: present = checked (ON), absent or "off" = unchecked
        String enVal = req->hasParam(enKey, true) ?
                       req->getParam(enKey, true)->value() : "off";
        appCfg.zones[i].enabled = (enVal != "off");
    }

    cfgSave(appCfg);
    req->send(200, "text/plain", "saved");
}

static void handleFactoryReset(AsyncWebServerRequest* req) {
    req->send(200, "text/html",
        "<html><body style='background:#0e1210;color:#f87171;font-family:monospace;"
        "display:flex;align-items:center;justify-content:center;height:100vh;'>"
        "<div style='text-align:center'><div style='font-size:2rem'>&#9888;</div>"
        "<p>Resetting and rebooting...</p></div></body></html>");
    delay(1000);
    cfgErase();
    ESP.restart();
}

// ── Register ──────────────────────────────────────────────────
void setupSettingsHandler(AsyncWebServer& server) {
    server.on("/settings",       HTTP_GET,  handleSettingsGet);
    server.on("/settings/save",  HTTP_POST, handleSettingsSave);
    server.on("/settings/reset", HTTP_POST, handleFactoryReset);
}