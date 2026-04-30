#pragma once
#include <pgmspace.h>

// ── Page 1: WiFi + Network ────────────────────────────────────
static const char SETUP_PAGE_WIFI[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>GreenGuard Setup</title>
<style>
  :root {
    --bg: #0e1210; --surface: #161c18; --border: #2a3830;
    --green: #4ade80; --green-dim: #2d6b45; --text: #d4e4d8;
    --text-dim: #607868; --red: #f87171; --amber: #fbbf24;
    --mono: 'Courier New', monospace; --radius: 4px;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; }
  body { background: var(--bg); color: var(--text); font-family: sans-serif;
         font-size: 15px; min-height: 100vh; }
  header { border-bottom: 1px solid var(--border); padding: 1.2rem 1.5rem;
           display: flex; align-items: center; gap: 1rem; }
  header h1 { font-family: var(--mono); font-size: 0.95rem; color: var(--green);
              letter-spacing: 0.08em; }
  .step-badge { font-family: var(--mono); font-size: 0.7rem; color: var(--text-dim);
                margin-left: auto; }
  .page { max-width: 480px; margin: 0 auto; padding: 2rem 1.5rem; }
  h2 { font-size: 1.1rem; font-weight: 600; margin-bottom: 0.4rem; }
  .hint { font-size: 0.82rem; color: var(--text-dim); margin-bottom: 1.8rem;
          line-height: 1.5; }
  .field { margin-bottom: 1.2rem; }
  label { display: block; font-size: 0.75rem; font-family: var(--mono);
          letter-spacing: 0.08em; color: var(--text-dim); margin-bottom: 0.4rem;
          text-transform: uppercase; }
  input[type=text], input[type=password], input[type=number], select {
    width: 100%; background: var(--surface); border: 1px solid var(--border);
    color: var(--text); padding: 0.65rem 0.85rem; border-radius: var(--radius);
    font-size: 0.95rem; font-family: inherit; outline: none;
    transition: border-color 0.15s; }
  input:focus, select:focus { border-color: var(--green-dim); }
  select option { background: var(--surface); }
  .scan-row { display: flex; gap: 0.6rem; }
  .scan-row select { flex: 1; }
  .btn-scan { background: transparent; border: 1px solid var(--border);
              color: var(--text-dim); padding: 0 1rem; border-radius: var(--radius);
              cursor: pointer; font-size: 0.8rem; white-space: nowrap;
              font-family: var(--mono); transition: border-color 0.15s, color 0.15s; }
  .btn-scan:hover { border-color: var(--green-dim); color: var(--green); }
  .eye-row { position: relative; }
  .eye-row input { padding-right: 2.8rem; }
  .eye-btn { position: absolute; right: 0.75rem; top: 50%; transform: translateY(-50%);
             background: none; border: none; color: var(--text-dim); cursor: pointer;
             font-size: 1rem; padding: 0; }
  .divider { border: none; border-top: 1px solid var(--border); margin: 1.8rem 0; }
  .btn-primary { width: 100%; background: var(--green-dim); color: var(--green);
                 border: 1px solid var(--green-dim); padding: 0.75rem;
                 border-radius: var(--radius); font-size: 0.9rem; font-weight: 600;
                 font-family: var(--mono); letter-spacing: 0.06em; cursor: pointer;
                 transition: background 0.15s; }
  .btn-primary:hover { background: #1e4d2e; }
  .notice { background: var(--surface); border: 1px solid var(--border);
            border-radius: var(--radius); padding: 0.8rem 1rem;
            font-size: 0.8rem; color: var(--text-dim); margin-bottom: 1.5rem; }
  .notice strong { color: var(--amber); }
  #scan-status { font-size: 0.75rem; color: var(--text-dim); margin-top: 0.35rem;
                 font-family: var(--mono); min-height: 1.2em; }
</style>
</head>
<body>
<header>
  <h1>&#9650; ESP-BOTANIC SETUP</h1>
  <span class="step-badge">STEP 1 OF 2 — NETWORK</span>
</header>
<div class="page">
  <h2>Connect to your network</h2>
  <p class="hint">These credentials are saved to device memory and never leave your network.</p>

  <div class="notice">
    <strong>Note:</strong> After saving, the device will reboot and connect to your WiFi.
    You'll find the dashboard at <strong>http://%HOSTNAME%.local</strong> or via your router's device list.
  </div>

  <form action="/save-wifi" method="POST">
    <div class="field">
      <label>WiFi Network</label>
      <div class="scan-row">
        <select id="ssid-select" name="ssid" onchange="syncSSID(this.value)">
          <option value="">— select or type below —</option>
          %SCAN_OPTIONS%
        </select>
        <button type="button" class="btn-scan" onclick="doScan()">Scan</button>
      </div>
      <div id="scan-status"></div>
    </div>

    <div class="field">
      <label>Or enter SSID manually</label>
      <input type="text" id="ssid-manual" name="ssid_manual"
             placeholder="Network name" maxlength="32" autocomplete="off">
    </div>

    <div class="field">
      <label>Password</label>
      <div class="eye-row">
        <input type="password" id="wifi-pass" name="password"
               placeholder="WiFi password" maxlength="64" autocomplete="off">
        <button type="button" class="eye-btn" onclick="togglePw('wifi-pass',this)">&#128065;</button>
      </div>
    </div>

    <hr class="divider">

    <div class="field">
      <label>Device Hostname</label>
      <input type="text" name="hostname" value="%HOSTNAME%"
             maxlength="32" pattern="[a-z0-9\-]+" title="lowercase letters, numbers, hyphens">
    </div>

    <div class="field">
      <label>MQTT Broker IP</label>
      <input type="text" name="mqtt_host" value="%MQTT_HOST%"
             placeholder="192.168.1.100" maxlength="64">
    </div>

    <div class="field">
      <label>MQTT Port</label>
      <input type="number" name="mqtt_port" value="%MQTT_PORT%"
             min="1" max="65535" style="width:120px">
    </div>

    <button type="submit" class="btn-primary">Save &amp; Continue &#8594;</button>
  </form>
</div>

<script>
function togglePw(id, btn) {
  const el = document.getElementById(id);
  el.type = el.type === 'password' ? 'text' : 'password';
}
function syncSSID(val) {
  if (val) document.getElementById('ssid-manual').value = val;
}
function doScan() {
  document.getElementById('scan-status').textContent = 'Scanning...';
  fetch('/scan').then(r => r.json()).then(nets => {
    const sel = document.getElementById('ssid-select');
    sel.innerHTML = '<option value="">— select —</option>';
    nets.forEach(n => {
      const opt = document.createElement('option');
      opt.value = n.ssid;
      opt.textContent = n.ssid + '  (' + n.rssi + ' dBm)' + (n.secure ? ' 🔒' : '');
      sel.appendChild(opt);
    });
    document.getElementById('scan-status').textContent = nets.length + ' networks found';
  }).catch(() => {
    document.getElementById('scan-status').textContent = 'Scan failed';
  });
}
</script>
</body>
</html>
)html";

// ── Page 2: Thresholds + Zones ────────────────────────────────
static const char SETUP_PAGE_SETTINGS[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>GreenGuard Setup — Settings</title>
<style>
  :root {
    --bg: #0e1210; --surface: #161c18; --border: #2a3830;
    --green: #4ade80; --green-dim: #2d6b45; --text: #d4e4d8;
    --text-dim: #607868; --mono: 'Courier New', monospace; --radius: 4px;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; }
  body { background: var(--bg); color: var(--text); font-family: sans-serif;
         font-size: 15px; min-height: 100vh; }
  header { border-bottom: 1px solid var(--border); padding: 1.2rem 1.5rem;
           display: flex; align-items: center; gap: 1rem; }
  header h1 { font-family: var(--mono); font-size: 0.95rem; color: var(--green);
              letter-spacing: 0.08em; }
  .step-badge { font-family: var(--mono); font-size: 0.7rem; color: var(--text-dim);
                margin-left: auto; }
  .page { max-width: 480px; margin: 0 auto; padding: 2rem 1.5rem; }
  h2 { font-size: 1.1rem; font-weight: 600; margin-bottom: 0.4rem; }
  h3 { font-size: 0.85rem; font-family: var(--mono); letter-spacing: 0.08em;
       color: var(--text-dim); text-transform: uppercase; margin: 1.8rem 0 1rem; }
  .hint { font-size: 0.82rem; color: var(--text-dim); margin-bottom: 1.8rem; line-height: 1.5; }
  .field { margin-bottom: 1.1rem; }
  label { display: block; font-size: 0.75rem; font-family: var(--mono);
          letter-spacing: 0.08em; color: var(--text-dim); margin-bottom: 0.4rem;
          text-transform: uppercase; }
  .range-row { display: grid; grid-template-columns: 1fr 1fr; gap: 0.75rem; }
  input[type=text], input[type=number] {
    width: 100%; background: var(--surface); border: 1px solid var(--border);
    color: var(--text); padding: 0.65rem 0.85rem; border-radius: var(--radius);
    font-size: 0.95rem; font-family: inherit; outline: none; }
  input:focus { border-color: var(--green-dim); }
  .zone-card { background: var(--surface); border: 1px solid var(--border);
               border-radius: var(--radius); padding: 1rem; margin-bottom: 0.75rem; }
  .zone-header { display: flex; align-items: center; gap: 0.75rem; margin-bottom: 0.75rem; }
  .zone-num { font-family: var(--mono); font-size: 0.7rem; color: var(--text-dim);
              background: var(--bg); border: 1px solid var(--border);
              padding: 0.2rem 0.5rem; border-radius: 2px; }
  .toggle { position: relative; width: 42px; height: 24px; margin-left: auto; }
  .toggle input { opacity: 0; width: 0; height: 0; }
  .slider { position: absolute; inset: 0; background: var(--border);
            border-radius: 24px; cursor: pointer; transition: background 0.2s; }
  .slider:before { content: ''; position: absolute; width: 18px; height: 18px;
                   left: 3px; bottom: 3px; background: var(--text-dim);
                   border-radius: 50%; transition: transform 0.2s; }
  input:checked + .slider { background: var(--green-dim); }
  input:checked + .slider:before { transform: translateX(18px); background: var(--green); }
  .divider { border: none; border-top: 1px solid var(--border); margin: 1.8rem 0; }
  .btn-row { display: flex; gap: 0.75rem; margin-top: 1.5rem; }
  .btn-back { flex: 0; background: transparent; border: 1px solid var(--border);
              color: var(--text-dim); padding: 0.75rem 1.2rem;
              border-radius: var(--radius); font-size: 0.85rem; cursor: pointer;
              font-family: var(--mono); }
  .btn-primary { flex: 1; background: var(--green-dim); color: var(--green);
                 border: 1px solid var(--green-dim); padding: 0.75rem;
                 border-radius: var(--radius); font-size: 0.9rem; font-weight: 600;
                 font-family: var(--mono); letter-spacing: 0.06em; cursor: pointer; }
</style>
</head>
<body>
<header>
  <h1>&#9650; GREENGUARD SETUP</h1>
  <span class="step-badge">STEP 2 OF 2 — SETTINGS</span>
</header>
<div class="page">
  <h2>Greenhouse settings</h2>
  <p class="hint">These can be changed later from the Settings page in the dashboard.</p>

  <form action="/save-settings" method="POST">

    <h3>Temperature</h3>
    <div class="range-row">
      <div class="field">
        <label>Min (°C)</label>
        <input type="number" name="min_temp" value="%MIN_TEMP%"
               step="0.5" min="-10" max="50">
      </div>
      <div class="field">
        <label>Max (°C)</label>
        <input type="number" name="max_temp" value="%MAX_TEMP%"
               step="0.5" min="-10" max="50">
      </div>
    </div>

    <h3>Humidity</h3>
    <div class="range-row">
      <div class="field">
        <label>Min (%)</label>
        <input type="number" name="min_hum" value="%MIN_HUM%"
               step="1" min="0" max="100">
      </div>
      <div class="field">
        <label>Max (%)</label>
        <input type="number" name="max_hum" value="%MAX_HUM%"
               step="1" min="0" max="100">
      </div>
    </div>

    <h3>Soil Moisture</h3>
    <div class="field" style="max-width:160px">
      <label>Min (%)</label>
      <input type="number" name="min_soil" value="%MIN_SOIL%"
             step="1" min="0" max="100">
    </div>

    <hr class="divider">

    <h3>Watering Zones</h3>
    %ZONE_CARDS%

    <div class="btn-row">
      <button type="button" class="btn-back" onclick="history.back()">&#8592; Back</button>
      <button type="submit" class="btn-primary">Save &amp; Reboot &#8594;</button>
    </div>

  </form>
</div>
</body>
</html>
)html";

// ── Saving / rebooting splash ─────────────────────────────────
static const char SETUP_PAGE_SAVED[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="refresh" content="12;url=http://%HOSTNAME%.local">
<title>GreenGuard — Saved</title>
<style>
  :root { --bg:#0e1210; --green:#4ade80; --text:#d4e4d8; --text-dim:#607868; }
  body { background:var(--bg); color:var(--text); font-family:sans-serif;
         display:flex; flex-direction:column; align-items:center;
         justify-content:center; min-height:100vh; text-align:center; gap:1rem; }
  .icon { font-size:3rem; }
  h1 { font-size:1.3rem; }
  p  { color:var(--text-dim); font-size:0.9rem; max-width:320px; line-height:1.6; }
  code { color:var(--green); }
</style>
</head>
<body>
  <div class="icon">&#9654;</div>
  <h1>Configuration saved</h1>
  <p>The device is rebooting and will connect to your WiFi network.<br><br>
     Find your dashboard at <code>http://%HOSTNAME%.local</code><br>
     or check your router for the device IP.</p>
  <p style="font-size:0.78rem">Redirecting automatically in 12 seconds&hellip;</p>
</body>
</html>
)html";