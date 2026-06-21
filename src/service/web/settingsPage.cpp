#include "settingsPage.h"
#include "config/appConfig.h"
#include "sensors/sensor_DS18B20.h"
#include "sensors/sensor_soil.h"
#include "sensors/sensor_flow.h"
#include "service/reboot.h"
#include "service/dailyStats.h"
#include "service/web/sparkline.h"
#include "service/auth/auth.h"
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>

// ═══════════════════════════════════════════════════════════════
//  HTML
// ═══════════════════════════════════════════════════════════════
static const char SETTINGS_HTML[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Settings — ESP-Botanic</title>
<style>
  :root {
    --bg:#0e1210;--surface:#161c18;--surface2:#1e2822;--border:#2a3830;
    --green:#4ade80;--green-dim:#2d6b45;--text:#d4e4d8;--text-dim:#607868;
    --red:#f87171;--amber:#fbbf24;--mono:'Courier New',monospace;--r:4px;
  }
  *{box-sizing:border-box;margin:0;padding:0;}
  body{background:var(--bg);color:var(--text);font-family:sans-serif;font-size:15px;padding-bottom:4rem;}
  header{border-bottom:1px solid var(--border);padding:1.2rem 1.5rem;display:flex;align-items:center;gap:1rem;}
  header h1{font-family:var(--mono);font-size:.95rem;color:var(--green);letter-spacing:.08em;}
  a.back{font-family:var(--mono);font-size:.75rem;color:var(--text-dim);text-decoration:none;margin-left:auto;}
  a.back:hover{color:var(--green);}
  a.settings-link{font-family:var(--mono);font-size:.72rem;color:var(--text-dim);
                  text-decoration:none;margin-left:.75rem;padding:.25rem .75rem;
                  border:1px solid var(--border);border-radius:2px;}
  a.settings-link:hover{color:var(--green);border-color:var(--green-dim);}
  .page{max-width:520px;margin:0 auto;padding:2rem 1.5rem;}
  h2{font-size:1.1rem;margin-bottom:1.8rem;}
  h3{font-size:.78rem;font-family:var(--mono);letter-spacing:.1em;color:var(--text-dim);
     text-transform:uppercase;margin:2rem 0 1rem;padding-bottom:.5rem;border-bottom:1px solid var(--border);}
  .field{margin-bottom:1rem;}
  label{display:block;font-size:.72rem;font-family:var(--mono);letter-spacing:.08em;
        color:var(--text-dim);margin-bottom:.4rem;text-transform:uppercase;}
  input[type=text],input[type=number]{
    width:100%;background:var(--surface);border:1px solid var(--border);
    color:var(--text);padding:.6rem .8rem;border-radius:var(--r);
    font-size:.95rem;font-family:inherit;outline:none;}
  input:focus{border-color:var(--green-dim);}
  .row2{display:grid;grid-template-columns:1fr 1fr;gap:.75rem;}
  /* ── Toggle ── */
  .tog{position:relative;width:42px;height:24px;flex-shrink:0;}
  .tog input{opacity:0;width:0;height:0;}
  .slider{position:absolute;inset:0;background:var(--border);border-radius:24px;cursor:pointer;transition:background .2s;}
  .slider:before{content:'';position:absolute;width:18px;height:18px;left:3px;bottom:3px;
                 background:var(--text-dim);border-radius:50%;transition:transform .2s;}
  input:checked+.slider{background:var(--green-dim);}
  input:checked+.slider:before{transform:translateX(18px);background:var(--green);}
  /* ── Zone card ── */
  .zcard{background:var(--surface);border:1px solid var(--border);border-radius:var(--r);
         padding:1.1rem;margin-bottom:.75rem;}
  .zhead{display:flex;align-items:center;gap:.75rem;margin-bottom:1rem;}
  .zbadge{font-family:var(--mono);font-size:.68rem;color:var(--text-dim);
          background:var(--bg);border:1px solid var(--border);padding:.2rem .5rem;border-radius:2px;}
  .subsection{background:var(--bg);border:1px solid var(--border);border-radius:var(--r);
              padding:.85rem;margin-top:.85rem;}
  .subhead{display:flex;align-items:center;gap:.6rem;margin-bottom:.75rem;}
  .sublabel{font-family:var(--mono);font-size:.68rem;color:var(--text-dim);text-transform:uppercase;
            letter-spacing:.08em;flex:1;}
  /* ── Buttons ── */
  .btn{font-family:var(--mono);font-size:.78rem;font-weight:600;letter-spacing:.08em;
       padding:.5rem 1rem;border-radius:var(--r);cursor:pointer;border:1px solid;transition:background .15s;}
  .btn-green{background:var(--green-dim);color:var(--green);border-color:var(--green-dim);}
  .btn-green:hover{background:#1e4d2e;}
  .btn-outline{background:transparent;color:var(--text-dim);border-color:var(--border);}
  .btn-outline:hover{border-color:var(--green-dim);color:var(--green);}
  .btn-red{background:transparent;color:var(--red);border-color:#3a2020;}
  .btn-amber{background:transparent;color:var(--amber);border-color:#3a2000;}
  .btn-sm{padding:.35rem .75rem;font-size:.72rem;}
  .btn-row{display:flex;gap:.75rem;margin-top:1.5rem;flex-wrap:wrap;}
  /* ── DS18 scan ── */
  .ds18-found{margin-top:.5rem;}
  .ds18-item{display:flex;align-items:center;gap:.6rem;padding:.4rem 0;
             border-bottom:1px solid var(--border);font-family:var(--mono);font-size:.78rem;}
  .ds18-addr{flex:1;color:var(--green);}
  /* ── Cal display ── */
  .cal-row{display:flex;align-items:center;gap:.75rem;margin-top:.6rem;}
  .cal-val{font-family:var(--mono);font-size:.82rem;background:var(--surface2);
           border:1px solid var(--border);padding:.3rem .65rem;border-radius:var(--r);
           min-width:64px;text-align:center;}
  .cal-label{font-size:.72rem;color:var(--text-dim);}
  /* ── Feedback ── */
  #save-msg{display:none;margin-top:1rem;padding:.75rem 1rem;background:#14391f;
            border:1px solid var(--green-dim);border-radius:var(--r);
            color:var(--green);font-family:var(--mono);font-size:.82rem;}
  .spinner{display:none;font-family:var(--mono);font-size:.75rem;color:var(--text-dim);}
</style>
</head>
<body>
<header>
  <h1>&#9650; ESP-BOTANIC</h1>
  <a href="/update" target="_blank" class="settings-link">UpdateOTA</a>
  <a class="back" href="/">&#8592; Dashboard</a>
</header>
<div class="page">
  <h2>Settings</h2>

  <form id="sf" action="/settings/save" method="POST">

    <!-- ── Thresholds ── -->
    <h3>Temperature (greenhouse air)</h3>
    <div class="row2">
      <div class="field"><label>Min °C</label>
        <input type="number" name="min_temp" value="%MIN_TEMP%" step="0.5" min="-10" max="50"></div>
      <div class="field"><label>Max °C</label>
        <input type="number" name="max_temp" value="%MAX_TEMP%" step="0.5" min="-10" max="50"></div>
    </div>

    <h3>Humidity</h3>
    <div class="row2">
      <div class="field"><label>Min %</label>
        <input type="number" name="min_hum" value="%MIN_HUM%" step="1" min="0" max="100"></div>
      <div class="field"><label>Max %</label>
        <input type="number" name="max_hum" value="%MAX_HUM%" step="1" min="0" max="100"></div>
    </div>

    <h3>Soil Moisture (default threshold)</h3>
    <div class="field" style="max-width:160px">
      <label>Min %</label>
      <input type="number" name="min_soil" value="%MIN_SOIL%" step="1" min="0" max="100">
    </div>

    <h3>Environmental Control</h3>
      <div class="row2">
        <div class="field"><label>Cooling above °C</label>
          <input type="number" name="temp_max" value="%TEMP_MAX%" step="0.5"></div>
        <div class="field"><label>Night alert below °C</label>
          <input type="number" name="temp_night_min" value="%TEMP_NIGHT_MIN%" step="0.5"></div>
      </div>
      <div class="row2">
        <div class="field"><label>Mist below humidity %</label>
          <input type="number" name="hum_min" value="%HUM_MIN%" step="1"></div>
        <div class="field"><label>Stop misting above %</label>
          <input type="number" name="hum_max" value="%HUM_MAX%" step="1"></div>
      </div>
      <div class="row2">
        <div class="field"><label>Mist only if above °C</label>
          <input type="number" name="mist_temp_low" value="%MIST_LOW_TEMP%" step="1"></div>
      </div>
    <h3>Mist Burst Timing</h3>
      <div class="row2">
        <div class="field"><label>Burst duration (sec)</label>
          <input type="number" name="mist_on_s" value="%MIST_ON_S%" min="5" max="120"></div>
        <div class="field"><label>Cooldown (min)</label>
          <input type="number" name="mist_cd_m" value="%MIST_CD_M%" min="1" max="60"></div>
      </div>
      <div class="field" style="max-width:160px"><label>Daily cap (min)</label>
        <input type="number" name="mist_cap_m" value="%MIST_CAP_M%" min="10" max="240"></div>
    
    <h3>Auto-Water Safety Cap</h3>
      <div class="row2">
        <div class="field"><label>Max auto triggers</label>
        <input type="number" name="aw_max_count" value="%AW_MAX_COUNT%" min="1" max="6"></div>
        <div class="field"><label>Per (hours)</label>
        <input type="number" name="aw_max_period" value="%AW_MAX_PERIOD%" min="1" max="24"></div>
        </div>
      <p style="font-size:.72rem;color:var(--text-dim);margin-top:.4rem;line-height:1.4">
      Limits automatic soil-triggered watering. Manual triggers from web or LCD are never counted.
      </p>

    <h3>Greenhouse Entry Watering Pause</h3>
      <div class="row2">
        <div class="field">
          <label>Pause duration (min)</label>
          <input type="number" name="entry_pause_min" value="%ENTRY_PAUSE_MIN%" min="1" max="30">
        </div>
        <div class="field">
          <label>Applies to</label>
          <input type="text" value="Water + mist relays" disabled>
        </div>
      </div>
      <p style="font-size:.72rem;color:var(--text-dim);margin-top:.4rem;line-height:1.4">
        Dashboard pause button blocks new watering and misting relay starts.
      </p>



    <h3>MQTT</h3>
    <div class="field"><label>Broker IP</label>
      <input type="text" name="mqtt_host" value="%MQTT_HOST%" maxlength="64"></div>
    <div class="field" style="max-width:160px"><label>Port</label>
      <input type="number" name="mqtt_port" value="%MQTT_PORT%" min="1" max="65535"></div>
      <div class="field"><label>Grafana URL</label>
    <input type="text" name="grafana_url" value="%GRAFANA_URL%" maxlength="127"
         placeholder="http://192.168.1.x:3000/d/espbotanic-v1"></div>

    <h3>Vikunja</h3>
    <div class="field"><label>Proxy Host for Vikunja handling (IP:port)</label>
      <input type="text" name="vikunja_host" value="%VIKUNJA_HOST%"
             maxlength="63" placeholder="192.168.1.67:8766"></div>
    <div class="field" style="max-width:200px"><label>Project ID</label>
      <input type="number" name="vikunja_project" value="%VIKUNJA_PROJECT%" min="1"></div>
    <p style="font-size:.72rem;color:var(--text-dim);margin-top:-.4rem;margin-bottom:1rem;line-height:1.4">
      API token is set in firmware (secrets.h). Tasks labelled
      <strong style="color:#4ade80">esp-botanic</strong> will appear on the dashboard.
    </p>

    <h3>Dashboard display settings</h3>
    <div class="subsection">
      <div class="subhead">
        <span class="sublabel">&#9195; Sensor sparklines</span>
        <label class="tog">
          <input type="checkbox" name="spark_en" %SPARK_EN%>
          <span class="slider"></span>
        </label>
      </div>
      <p style="font-size:.72rem;color:var(--text-dim);margin-top:.5rem;line-height:1.4">
      Show 4-hour trend graphs inside sensor cards. Uses ~2KB RAM per sensor.
      </p>
    </div>

    <h3>Daily Stats</h3>
    <div class="subsection">
      <div class="subhead">
        <span class="sublabel">&#128190; NVS Snapshot</span>
        <button type="button" class="btn btn-outline btn-sm" onclick="saveStats()">
          Save Now
        </button>
        <span id="stats-save-msg" style="font-family:var(--mono);font-size:.75rem;
              color:var(--green);display:none">&#10003; Saved</span>
      </div>
      <p style="font-size:.72rem;color:var(--text-dim);margin-top:.4rem;line-height:1.4">
        Saves daily accumulators and sparklines to NVS immediately. Use before flashing to preserve volatile data.
      </p>
    </div>

    <!-- ── External DS18B20 ── -->
    <h3>External Temperature Sensor</h3>
    <div class="subsection">
      <div class="subhead">
        <span class="sublabel">DS18B20 — outside / ambient</span>
        <label class="tog">
          <input type="checkbox" name="ext_en" %EXT_EN%>
          <span class="slider"></span>
        </label>
      </div>
      <div class="field"><label>Label</label>
        <input type="text" name="ext_label" value="%EXT_LABEL%" maxlength="23" placeholder="e.g. Outside"></div>
      <div class="field"><label>ROM Address</label>
        <input type="text" id="ext-addr" name="ext_addr" value="%EXT_ADDR%"
               maxlength="23" placeholder="XX:XX:XX:XX:XX:XX:XX:XX"
               style="font-family:var(--mono);font-size:.82rem;letter-spacing:.04em">
      </div>
      <div style="display:flex;gap:.6rem;align-items:center;">
        <button type="button" class="btn btn-outline btn-sm" onclick="scanDS18()">Scan Bus</button>
        <span class="spinner" id="scan-spin">scanning…</span>
      </div>
      <div class="ds18-found" id="ds18-results"></div>
    </div>

    <!-- ── Flow Meter ── -->
    <h3>Flow Meter</h3>
    <div class="subsection">
      <div class="subhead">
        <span class="sublabel">&#128167; Water Flow Sensor</span>
        <label class="tog">
          <input type="checkbox" name="flow_en" %FLOW_EN%>
          <span class="slider"></span>
        </label>
      </div>
      <div class="row2">
        <div class="field"><label>GPIO Pin</label>
          <input type="number" name="flow_pin" value="%FLOW_PIN%" min="0" max="39"></div>
        <div class="field"><label>Pulses / Litre</label>
          <input type="number" id="flow-ppl" name="flow_ppl"
                value="%FLOW_PPL%" step="0.1" min="1" max="9999"></div>
      </div>
            <div class="subsection" style="margin-top:.85rem">
        <div class="subhead">
          <span class="sublabel">&#9888; Flow fault protection</span>
          <label class="tog">
            <input type="checkbox" name="flow_faults_en" %FLOW_FAULTS_EN%>
            <span class="slider"></span>
          </label>
        </div>
        <p style="font-size:.72rem;color:var(--text-dim);margin-top:.4rem;line-height:1.4">
          Stops watering on no-flow and raises leak alerts when flow is detected with all relays off.
        </p>
      </div>

      <!-- Calibration wizard -->
      <div style="margin-top:.75rem;padding-top:.75rem;border-top:1px solid var(--border)">
        <div style="font-size:.72rem;font-family:var(--mono);color:var(--text-dim);
                    text-transform:uppercase;letter-spacing:.08em;margin-bottom:.6rem">
          Calibration
        </div>
        <p style="font-size:.72rem;color:var(--text-dim);margin-bottom:.75rem;line-height:1.5">
          Hold a measuring jug under the outlet. Click Start, run a known volume,
          then enter the amount and click Finish.
        </p>
        <div style="display:flex;gap:.6rem;align-items:center;flex-wrap:wrap">
          <button type="button" class="btn btn-outline btn-sm" onclick="flowCalStart()">
            Start Cal</button>
          <span id="flow-cal-pulses" style="font-family:var(--mono);font-size:.78rem;
                color:var(--text-dim)">—</span>
          <span style="font-family:var(--mono);font-size:.72rem;color:var(--text-dim)">pulses</span>
        </div>
        <div style="display:flex;gap:.6rem;align-items:center;margin-top:.6rem;flex-wrap:wrap">
          <input type="number" id="flow-cal-vol" placeholder="Litres collected"
                step="0.05" min="0.1" max="10"
                style="width:140px;background:var(--surface);border:1px solid var(--border);
                        color:var(--text);padding:.4rem .6rem;border-radius:var(--r);
                        font-family:var(--mono);font-size:.85rem">
          <button type="button" class="btn btn-green btn-sm" onclick="flowCalFinish()">
            Finish — Save PPL</button>
        </div>
        <div id="flow-cal-result" style="margin-top:.5rem;font-family:var(--mono);
            font-size:.78rem;color:var(--green);display:none"></div>
      </div>
    </div>

    <!-- ── Zones ── -->
    <h3>Watering Zones</h3>
    %ZONE_CARDS%

    <!-- ── Settings actions ── -->
    <h3>Actions</h3>

    <div style="display:flex;flex-direction:column;gap:.75rem;align-items:flex-start">
      <button type="submit" class="btn btn-green">Save Settings</button>
      <div id="save-msg">&#10003; Saved to device memory</div>
    </div>
  </form>

  <!-- ── Maintenance actions outside main settings form ── -->
  <div style="display:flex;flex-direction:column;gap:.75rem;align-items:flex-start;margin-top:.75rem">
    <form action="/spark/clear" method="POST"
          onsubmit="return confirm('Clear sparkline data?')">
      <button type="submit" class="btn btn-amber">Clear Sparkline Data</button>
    </form>

    <form action="/settings/flow-reset-totals" method="POST"
          onsubmit="return confirm('Reset total and daily water litres?')">
      <button type="submit" class="btn btn-amber">Reset Water Totals</button>
    </form>
  </div>

  <!-- ── Danger zone ── -->
  <h3 style="color:var(--red);border-color:#3a2020;margin-top:3rem;">Danger Zone</h3>
  <p style="font-size:.82rem;color:var(--text-dim);margin-bottom:1rem;line-height:1.5">
    Factory reset clears all settings including WiFi credentials. Device reboots into setup mode.
  </p>

  <div style="display:flex;flex-direction:column;gap:.75rem;align-items:flex-start">
    <form action="/settings/reset" method="POST"
          onsubmit="return confirm('Erase all settings and reboot?')">
      <button type="submit" class="btn btn-red">Factory Reset</button>
    </form>
  </div>
       

<script>
// ── AJAX save ─────────────────────────────────────────────────
document.getElementById('sf').addEventListener('submit', function(e) {
  e.preventDefault();
  const data = new FormData(this);
  document.querySelectorAll('input[type=checkbox]').forEach(cb => {
    if (!cb.checked) data.append(cb.name, 'off');
  });
  fetch('/settings/save', {method:'POST', body: new URLSearchParams(data)})
    .then(r => r.text())
    .then(() => {
      const m = document.getElementById('save-msg');
      m.style.display = 'block';
      setTimeout(() => m.style.display = 'none', 3000);
    });
});

// ── DS18B20 bus scan ──────────────────────────────────────────
function scanDS18() {
  document.getElementById('scan-spin').style.display = 'inline';
  document.getElementById('ds18-results').innerHTML  = '';
  fetch('/settings/ds18-scan')
    .then(r => {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.json();
    })
    .then(data => {
      document.getElementById('scan-spin').style.display = 'none';
      const el = document.getElementById('ds18-results');
      el.innerHTML = '<p style="font-size:.75rem;color:var(--text-dim);margin-top:.4rem">Bus reported '
        + data.count + ' device(s)</p>';
      if (!data.addrs.length) {
        el.innerHTML += '<p style="color:var(--amber);font-size:.78rem;margin-top:.3rem">'
          + 'No addresses found — check 4.7k&Omega; pull-up on DATA &rarr; 3.3V</p>';
        return;
      }
      el.innerHTML += data.addrs.map(a =>
        `<div class="ds18-item">
           <span class="ds18-addr">${a}</span>
           <button type="button" class="btn btn-outline btn-sm"
                   onclick="assignDS18('${a}')">Assign to Ext</button>
         </div>`
      ).join('');
    })
    .catch(e => {
      document.getElementById('scan-spin').style.display = 'none';
      document.getElementById('ds18-results').innerHTML =
        '<p style="color:var(--red);font-size:.78rem;margin-top:.5rem">Scan failed: ' + e.message + '</p>';
    });
}

function assignDS18(addr) {
  document.getElementById('ext-addr').value = addr;
}

// ── Soil calibration ──────────────────────────────────────────
function calSoil(zone, point) {
  const endpoint = point === 'dry' ? '/settings/soil-cal-dry' : '/settings/soil-cal-wet';
  const btn = document.getElementById('cal-' + zone + '-' + point);
  btn.textContent = 'reading…';
  btn.disabled = true;

  fetch(endpoint, {method:'POST', body:'zone=' + zone,
        headers:{'Content-Type':'application/x-www-form-urlencoded'}})
    .then(r => r.json())
    .then(d => {
      const key  = point === 'dry' ? 'dry_adc' : 'wet_adc';
      const disp = document.getElementById('cal-' + zone + '-' + point + '-val');
      if (disp) disp.textContent = d[key];
      btn.textContent = point === 'dry' ? 'Mark Dry' : 'Mark Wet';
      btn.disabled = false;
    })
    .catch(() => { btn.textContent = 'Error'; btn.disabled = false; });
}

// ── Flow calibration ──────────────────────────────────────────
let flowCalInterval = null;

function flowCalStart() {
  fetch('/settings/flow-cal-start', {method:'POST'})
    .then(r => r.json())
    .then(() => {
      // Poll pulse count every second
      flowCalInterval = setInterval(() => {
        fetch('/settings/flow-cal-count')
          .then(r => r.json())
          .then(d => {
            document.getElementById('flow-cal-pulses').textContent = d.pulses;
          });
      }, 1000);
    });
}

function flowCalFinish() {
  const vol = parseFloat(document.getElementById('flow-cal-vol').value);
  if (isNaN(vol) || vol <= 0) {
    alert('Enter the volume collected in litres');
    return;
  }
  clearInterval(flowCalInterval);
  fetch('/settings/flow-cal-finish', {
    method: 'POST',
    headers: {'Content-Type':'application/x-www-form-urlencoded'},
    body: 'litres=' + vol
  }).then(r => r.json()).then(d => {
    document.getElementById('flow-ppl').value = d.ppl.toFixed(1);
    const res = document.getElementById('flow-cal-result');
    res.textContent = '✓ ' + d.pulses + ' pulses / ' + vol +
                      'L = ' + d.ppl.toFixed(1) + ' PPL — saved';
    res.style.display = 'block';
    document.getElementById('flow-cal-pulses').textContent = '—';
  });
}

// ── Save daily stats snapshot ─────────────────────────────────
function saveStats() {
  fetch('/settings/save-stats', {method:'POST'})
    .then(r => r.text())
    .then(() => {
      const el = document.getElementById('stats-save-msg');
      el.style.display = 'inline';
      setTimeout(() => el.style.display = 'none', 3000);
    })
    .catch(() => alert('Save failed'));
}

</script>
</body>
</html>
)html";

// ═══════════════════════════════════════════════════════════════
//  ZONE CARD BUILDER
// ═══════════════════════════════════════════════════════════════
static String buildZoneCards() {
    String html;
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        const ZoneConfig& z = appCfg.zones[i];
        bool active = (i < appCfg.zoneCount);
        String zi   = String(i);

        // ── Zone card wrapper ─────────────────────────────────
        html += "<div class='zcard'>";
        html += "<div class='zhead'>";
        html += "<span class='zbadge'>ZONE " + String(i+1) + "</span>";
        html += "<div class='field' style='flex:1;margin:0'>"
                "<input type='text' name='z" + zi + "_name' value='" +
                String(active ? z.name : "") +
                "' maxlength='23' placeholder='Zone name'></div>";
        html += "<select name='z" + zi + "_role' style='background:var(--surface);border:1px solid "
        "var(--border);color:var(--text-dim);font-family:var(--mono);font-size:.72rem;"
        "padding:.3rem .5rem;border-radius:var(--r)'>"
        "<option value='0'" + String(z.role == ZoneRole::WATER   ? " selected" : "") + ">Water</option>"
        "<option value='1'" + String(z.role == ZoneRole::MIST    ? " selected" : "") + ">Mist</option>"
        "<option value='2'" + String(z.role == ZoneRole::GENERIC ? " selected" : "") + ">Generic</option>"
        "</select>";
        html += "</div>"; // zhead

        // ── Relay subsection ──────────────────────────────────
        html += "<div class='subsection'>";
        html += "<div class='subhead'><span class='sublabel'>&#9654; Relay</span>"
                "<label class='tog'><input type='checkbox' name='z" + zi + "_rly_en' " +
                String(z.relayEnabled ? "checked" : "") + "><span class='slider'></span></label></div>";
        html += "<div class='field' style='max-width:140px'><label>Pin</label>"
                "<input type='number' name='z" + zi + "_rly_pin' value='" +
                String(z.relayPin) + "' min='0' max='39'></div>";
        html += "</div>"; // subsection relay

        // ── Soil subsection ───────────────────────────────────
        html += "<div class='subsection'>";
        html += "<div class='subhead'><span class='sublabel'>&#127807; Soil Sensor</span>"
                "<label class='tog'><input type='checkbox' name='z" + zi + "_soil_en' " +
                String(z.soilEnabled ? "checked" : "") + "><span class='slider'></span></label></div>";
        html += "<div class='field' style='max-width:140px'><label>ADC Pin</label>"
                "<input type='number' name='z" + zi + "_soil_pin' value='" +
                String(z.soilPin) + "' min='0' max='39'></div>";

        // Calibration UI
        html += "<div style='margin-top:.6rem'>";
        html += "<div style='font-size:.72rem;font-family:var(--mono);color:var(--text-dim);"
                "text-transform:uppercase;letter-spacing:.08em;margin-bottom:.5rem'>Calibration</div>";
        html += "<div class='cal-row'>"
                "<button type='button' class='btn btn-outline btn-sm' "
                "id='cal-" + zi + "-dry' onclick=\"calSoil(" + zi + ",'dry')\">Mark Dry</button>"
                "<div class='cal-val' id='cal-" + zi + "-dry-val'>" + String(z.soilAdcDry) + "</div>"
                "<span class='cal-label'>dry ADC</span></div>";
        html += "<div class='cal-row' style='margin-top:.4rem'>"
                "<button type='button' class='btn btn-amber btn-sm' "
                "id='cal-" + zi + "-wet' onclick=\"calSoil(" + zi + ",'wet')\">Mark Wet</button>"
                "<div class='cal-val' id='cal-" + zi + "-wet-val'>" + String(z.soilAdcWet) + "</div>"
                "<span class='cal-label'>wet ADC</span></div>";
        html += "<p style='font-size:.72rem;color:var(--text-dim);margin-top:.6rem;line-height:1.4'>"
                "Hold sensor in dry air &rarr; Mark Dry. Submerge in water &rarr; Mark Wet.</p>";
        html += "</div>"; // calibration
        html += "</div>"; // subsection soil
        // ── Auto-water subsection (WATER zones only) ──────────
        if (z.role == ZoneRole::WATER) {
            html += "<div class='subsection'>";
            html += "<div class='subhead'><span class='sublabel'>&#128167; Auto-Water</span>"
                    "<label class='tog'><input type='checkbox' name='z" + zi + "_aw_en' " +
                    String(z.autoWaterEnabled ? "checked" : "") + "><span class='slider'></span></label></div>";
            html += "<div class='row2'>"
                    "<div class='field'><label>Duration (sec)</label>"
                    "<input type='number' name='z" + zi + "_aw_dur' value='" + String(z.waterDurationSec) +
                    "' min='10' max='600'></div>"
                    "<div class='field'><label>Soak window (min)</label>"
                    "<input type='number' name='z" + zi + "_aw_soak' value='" + String(z.soakWindowMin) +
                    "' min='1' max='120'></div></div>";
            html += "<div class='row2'>"
                    "<div class='field'><label>Min lux to water</label>"
                    "<input type='number' name='z" + zi + "_aw_lux' value='" + String(z.minLuxToWater, 0) +
                    "' min='0' max='100000' step='100'></div>"
                    "<div class='field'><label>Min temp to water °C</label>"
                    "<input type='number' name='z" + zi + "_aw_temp' value='" + String(z.minTempToWater, 1) +
                    "' min='0' max='40' step='0.5'></div></div>";
            html += "<p style='font-size:.72rem;color:var(--text-dim);margin-top:.4rem;line-height:1.4'>"
                    "Waters when soil is dry, lux and temp conditions are met. "
                    "Soak window pauses checks after watering to let soil absorb.</p>";
            html += "</div>"; // subsection auto-water
        }

        html += "</div>"; // zcard
    }
    return html;
}

// ═══════════════════════════════════════════════════════════════
//  PAGE HANDLER
// ═══════════════════════════════════════════════════════════════
static void handleSettingsGet(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    String html = FPSTR(SETTINGS_HTML);

    // Detect if request came in via forwarded host
    String deviceUrl = "";
    if (req->hasHeader("X-Forwarded-Host")) {
      deviceUrl = "https://" + String(req->getHeader("X-Forwarded-Host")->value().c_str());
    } else {
      deviceUrl = "http://" + WiFi.localIP().toString();
      }
    html.replace("%DEVICE_URL%", deviceUrl);

    html.replace("%MIN_TEMP%",  String(appCfg.minTempC, 1));
    html.replace("%MAX_TEMP%",  String(appCfg.maxTempC, 1));
    html.replace("%MIN_HUM%",   String(appCfg.minHumidityPct, 0));
    html.replace("%MAX_HUM%",   String(appCfg.maxHumidityPct, 0));
    html.replace("%MIN_SOIL%",  String(appCfg.minSoilMoisturePct, 0));
    html.replace("%MQTT_HOST%", String(appCfg.mqttHost));
    html.replace("%MQTT_PORT%", String(appCfg.mqttPort));
    html.replace("%GRAFANA_URL%", String(appCfg.grafanaUrl));

    // Add to handleSettingsGet() after the existing replace calls:
    html.replace("%TEMP_MAX%",       String(appCfg.tempMax, 1));
    html.replace("%TEMP_NIGHT_MIN%", String(appCfg.tempNightMin, 1));
    html.replace("%HUM_MIN%",        String(appCfg.humidityMin, 0));
    html.replace("%HUM_MAX%",        String(appCfg.humidityMax, 0));
    html.replace("%MIST_LOW_TEMP%",   String(appCfg.mistTempLow));
    html.replace("%MIST_ON_S%",      String(appCfg.mistBurstOnSec));
    html.replace("%MIST_CD_M%",      String(appCfg.mistBurstCooldownMin));
    html.replace("%MIST_CAP_M%",     String(appCfg.mistDailyCapMin));
    html.replace("%ENTRY_PAUSE_MIN%", String(appCfg.entryPauseMinutes));

    html.replace("%AW_MAX_COUNT%",  String(appCfg.autoWaterMaxCount));
    html.replace("%AW_MAX_PERIOD%", String(appCfg.autoWaterMaxPeriodHours));

    html.replace("%SPARK_EN%", appCfg.sparkEnabled ? "checked" : "");

    html.replace("%EXT_EN%",    appCfg.extTempEnabled ? "checked" : "");
    html.replace("%EXT_LABEL%", String(appCfg.extTempLabel));

    html.replace("%FLOW_EN%",  appCfg.flowEnabled  ? "checked" : "");
    html.replace("%FLOW_FAULTS_EN%", appCfg.flowFaultsEnabled ? "checked" : "");
    html.replace("%FLOW_PIN%", String(appCfg.flowPin));
    html.replace("%FLOW_PPL%", String(appCfg.flowPulsesPerLitre, 1));

    char addrStr[24] = "";
    if (!ds18AddrIsEmpty(appCfg.extTempAddr))
        ds18AddrToStr(appCfg.extTempAddr, addrStr, sizeof(addrStr));
    html.replace("%EXT_ADDR%", String(addrStr));

    html.replace("%ZONE_CARDS%", buildZoneCards());
    html.replace("%VIKUNJA_HOST%",    String(appCfg.vikunjaHost));
    html.replace("%VIKUNJA_PROJECT%", String(appCfg.vikunjaProjectId));
    req->send(200, "text/html", html);
}

// ═══════════════════════════════════════════════════════════════
//  SAVE HANDLER
// ═══════════════════════════════════════════════════════════════
static void handleSettingsSave(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    auto getF = [&](const char* k, float fb) {
        return req->hasParam(k, true) ? req->getParam(k, true)->value().toFloat() : fb;
    };
    auto getS = [&](const char* k) -> String {
        return req->hasParam(k, true) ? req->getParam(k, true)->value() : String("");
    };
    auto getBool = [&](const char* k) -> bool {
        return req->hasParam(k, true) && req->getParam(k, true)->value() != "off";
    };

    appCfg.minTempC           = getF("min_temp",  appCfg.minTempC);
    appCfg.maxTempC           = getF("max_temp",  appCfg.maxTempC);
    appCfg.minHumidityPct     = getF("min_hum",   appCfg.minHumidityPct);
    appCfg.maxHumidityPct     = getF("max_hum",   appCfg.maxHumidityPct);
    appCfg.minSoilMoisturePct = getF("min_soil",  appCfg.minSoilMoisturePct);

    appCfg.tempMax           = getF("temp_max",      appCfg.tempMax);
    appCfg.tempNightMin      = getF("temp_night_min", appCfg.tempNightMin);
    appCfg.humidityMin       = getF("hum_min",        appCfg.humidityMin);
    appCfg.humidityMax       = getF("hum_max",        appCfg.humidityMax);
    appCfg.mistTempLow       = getF("mist_temp_low", appCfg.mistTempLow);
    appCfg.mistBurstOnSec    = (uint32_t)getF("mist_on_s", (float)appCfg.mistBurstOnSec);
    appCfg.mistBurstCooldownMin = (uint32_t)getF("mist_cd_m", (float)appCfg.mistBurstCooldownMin);
    appCfg.mistDailyCapMin   = (uint32_t)getF("mist_cap_m", (float)appCfg.mistDailyCapMin);
    appCfg.entryPauseMinutes = (uint16_t)getF("entry_pause_min", appCfg.entryPauseMinutes);

    appCfg.autoWaterMaxCount       = (uint8_t)getF("aw_max_count",  appCfg.autoWaterMaxCount);
    appCfg.autoWaterMaxPeriodHours = (uint8_t)getF("aw_max_period", appCfg.autoWaterMaxPeriodHours);

    if (req->hasParam("mqtt_host", true))
        strlcpy(appCfg.mqttHost, req->getParam("mqtt_host",true)->value().c_str(), sizeof(appCfg.mqttHost));
    if (req->hasParam("mqtt_port", true))
        appCfg.mqttPort = (uint16_t)req->getParam("mqtt_port",true)->value().toInt();
    
        String gurl = getS("grafana_url");
    if (gurl.length()) strlcpy(appCfg.grafanaUrl, gurl.c_str(), sizeof(appCfg.grafanaUrl));

    appCfg.sparkEnabled = getBool("spark_en");

    // Vikunja
    String vh = getS("vikunja_host");
    if (vh.length()) strlcpy(appCfg.vikunjaHost, vh.c_str(), sizeof(appCfg.vikunjaHost));
    if (req->hasParam("vikunja_project", true))
        appCfg.vikunjaProjectId = (uint32_t)req->getParam("vikunja_project", true)->value().toInt();

    // External DS18B20
    appCfg.extTempEnabled = getBool("ext_en");
    String extLabel = getS("ext_label");
    if (extLabel.length()) strlcpy(appCfg.extTempLabel, extLabel.c_str(), sizeof(appCfg.extTempLabel));
    String extAddr = getS("ext_addr");
    extAddr.trim();
    if (extAddr.length() == 23)   // "XX:XX:XX:XX:XX:XX:XX:XX"
        ds18StrToAddr(extAddr.c_str(), appCfg.extTempAddr);

    appCfg.flowEnabled        = getBool("flow_en");
    appCfg.flowFaultsEnabled = getBool("flow_faults_en");
    if (req->hasParam("flow_pin", true))
      appCfg.flowPin = (uint8_t)req->getParam("flow_pin",true)->value().toInt();
    if (req->hasParam("flow_ppl", true))
      appCfg.flowPulsesPerLitre = req->getParam("flow_ppl",true)->value().toFloat();

    // Zones
    appCfg.zoneCount = CFG_MAX_ZONES;
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        char k[20];
        snprintf(k, sizeof(k), "z%d_name",     i);
        String nm = getS(k); if (nm.length()) strlcpy(appCfg.zones[i].name, nm.c_str(), sizeof(appCfg.zones[i].name));

        snprintf(k, sizeof(k), "z%d_rly_en",   i); appCfg.zones[i].relayEnabled = getBool(k);
        snprintf(k, sizeof(k), "z%d_rly_pin",  i); if (req->hasParam(k,true)) appCfg.zones[i].relayPin  = (uint8_t)req->getParam(k,true)->value().toInt();
        snprintf(k, sizeof(k), "z%d_soil_en",  i); appCfg.zones[i].soilEnabled  = getBool(k);
        snprintf(k, sizeof(k), "z%d_soil_pin", i); if (req->hasParam(k,true)) appCfg.zones[i].soilPin = (uint8_t)req->getParam(k,true)->value().toInt();
        snprintf(k, sizeof(k), "z%d_role",     i); if (req->hasParam(k,true)) appCfg.zones[i].role = (ZoneRole)req->getParam(k,true)->value().toInt();
        snprintf(k, sizeof(k), "z%d_aw_en",    i); appCfg.zones[i].autoWaterEnabled = getBool(k);
        snprintf(k, sizeof(k), "z%d_aw_dur",   i); if (req->hasParam(k,true)) appCfg.zones[i].waterDurationSec = (uint32_t)req->getParam(k,true)->value().toInt();
        snprintf(k, sizeof(k), "z%d_aw_soak",  i); if (req->hasParam(k,true)) appCfg.zones[i].soakWindowMin    = (uint32_t)req->getParam(k,true)->value().toInt();
        snprintf(k, sizeof(k), "z%d_aw_lux",   i); if (req->hasParam(k,true)) appCfg.zones[i].minLuxToWater    = req->getParam(k,true)->value().toFloat();
        snprintf(k, sizeof(k), "z%d_aw_temp",  i); if (req->hasParam(k,true)) appCfg.zones[i].minTempToWater   = req->getParam(k,true)->value().toFloat();
    }

    cfgSave(appCfg);
    req->send(200, "text/plain", "saved");
    scheduleReboot(3000);
}

// ═══════════════════════════════════════════════════════════════
//  CALIBRATION ENDPOINTS
// ═══════════════════════════════════════════════════════════════
static void handleSoilCalDry(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    if (!req->hasParam("zone", true)) { req->send(400); return; }
    uint8_t zi = req->getParam("zone", true)->value().toInt();
    if (zi >= CFG_MAX_ZONES) { req->send(400); return; }
    int raw = soilReadRaw(appCfg.zones[zi].soilPin);
    appCfg.zones[zi].soilAdcDry = raw;
    cfgSave(appCfg);
    req->send(200, "application/json",
        "{\"zone\":" + String(zi) + ",\"dry_adc\":" + String(raw) + "}");
}

static void handleSoilCalWet(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    if (!req->hasParam("zone", true)) { req->send(400); return; }
    uint8_t zi = req->getParam("zone", true)->value().toInt();
    if (zi >= CFG_MAX_ZONES) { req->send(400); return; }
    int raw = soilReadRaw(appCfg.zones[zi].soilPin);
    appCfg.zones[zi].soilAdcWet = raw;
    cfgSave(appCfg);
    req->send(200, "application/json",
        "{\"zone\":" + String(zi) + ",\"wet_adc\":" + String(raw) + "}");
}

// ── DS18B20 bus scan ──────────────────────────────────────────
static void handleDS18Scan(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    uint8_t addrs[8][8];
    uint8_t found = ds18ScanBus(addrs, 8);

    // Log to Serial regardless of USB connection (appears in WebSerial too)
    Serial.printf("[DS18B20] Scan: %d device(s) found\n", found);


    String json = "{\"count\":" + String(found) + ",\"addrs\":[";
    for (uint8_t i = 0; i < found; i++) {
        char s[24];
        ds18AddrToStr(addrs[i], s, sizeof(s));
        if (i) json += ",";
        json += "\"" + String(s) + "\"";
    }
    json += "]}";
    req->send(200, "application/json", json);
}

// ── Flow Sensor calibration ──────────────────────────────────────────
static void handleFlowCalStart(AsyncWebServerRequest* req) {
    flowCalStart();
    req->send(200, "application/json", "{\"ok\":true}");
}

static void handleFlowCalCount(AsyncWebServerRequest* req) {
    req->send(200, "application/json",
        "{\"pulses\":" + String(flowCalPulseCount()) + "}");
}

static void handleFlowCalFinish(AsyncWebServerRequest* req) {
    float litres = req->hasParam("litres", true)
                 ? req->getParam("litres", true)->value().toFloat() : 0;
    uint32_t pulses = flowCalPulseCount();
    float ppl = flowCalFinish(litres);
    req->send(200, "application/json",
        "{\"ppl\":" + String(ppl, 1) +
        ",\"pulses\":" + String(pulses) + "}");
}



// I2C scan endpoint for debugging ------------------------------------
static void handleI2CScan(AsyncWebServerRequest* req) {
  if (!requireAdmin(req)) return;

  Wire.begin(21, 22); 
  String result = "I2C scan:\n";
    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            char line[32];
            snprintf(line, sizeof(line), "  0x%02X — found\n", addr);
            result += line;
        }
    }
    req->send(200, "text/plain", result);
}

static void handleSaveStats(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    dailyStatsSave();
    sparkSaveToNVS();
    req->send(200, "text/plain", "saved");
}

static void handleFlowResetTotals(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    flowResetTotals();
    dailyStatsSave();

    req->send(200, "text/plain", "Flow totals reset");
}



// ── Factory reset ─────────────────────────────────────────────
static void handleFactoryReset(AsyncWebServerRequest* req) {
    if (!requireAdmin(req)) return;

    req->send(200, "text/html",
        "<html><body style='background:#0e1210;color:#f87171;font-family:monospace;"
        "display:flex;align-items:center;justify-content:center;height:100vh'>"
        "<div style='text-align:center'><div style='font-size:2rem'>&#9888;</div>"
        "<p>Resetting and rebooting…</p></div></body></html>");
    delay(1000);
    cfgErase();
    ESP.restart();
}

// ═══════════════════════════════════════════════════════════════
//  REGISTER
// ═══════════════════════════════════════════════════════════════
void setupSettingsHandler(AsyncWebServer& server) {
    server.on("/settings/save", HTTP_ANY, [](AsyncWebServerRequest* req) {
      if (req->method() == HTTP_POST) {
        handleSettingsSave(req);
      } else {
        req->redirect("/settings");
      }});
    server.on("/settings/reset",       HTTP_POST, handleFactoryReset);
    server.on("/settings/soil-cal-dry",HTTP_POST, handleSoilCalDry);
    server.on("/settings/soil-cal-wet",HTTP_POST, handleSoilCalWet);
    server.on("/settings/flow-cal-start",  HTTP_POST, handleFlowCalStart);
    server.on("/settings/flow-cal-count",  HTTP_GET,  handleFlowCalCount);
    server.on("/settings/flow-cal-finish", HTTP_POST, handleFlowCalFinish);
    server.on("/settings/ds18-scan",   HTTP_GET,  handleDS18Scan);
    server.on("/settings/i2c-scan", HTTP_GET, handleI2CScan);
    server.on("/settings/save-stats", HTTP_POST, handleSaveStats);
    server.on("/settings/flow-reset-totals", HTTP_POST, handleFlowResetTotals);

    server.on("/settings",             HTTP_GET,  handleSettingsGet);
}