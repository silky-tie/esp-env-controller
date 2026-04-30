#pragma once
#include <pgmspace.h>

// ── Greenhouse Dashboard ──────────────────────────────────────
//  Aesthetic: Industrial botanical — dark slate + deep green accents,
//  monospaced data readouts, clean card grid.
//  Relay toggle uses POST /relay with body "state=ON|OFF"
//  Auto-refreshes sensor data every 10s via fetch().

static const char GREENHOUSE_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>%DEVICE% — ESP-Botanic</title>
<style>
  @import url('https://fonts.googleapis.com/css2?family=IBM+Plex+Mono:wght@400;600&family=IBM+Plex+Sans:wght@300;400;600&display=swap');

  :root {
    --bg:        #0e1210;
    --surface:   #161c18;
    --surface2:  #1e2822;
    --border:    #2a3830;
    --green:     #4ade80;
    --green-dim: #2d6b45;
    --amber:     #fbbf24;
    --red:       #f87171;
    --text:      #d4e4d8;
    --text-dim:  #607868;
    --mono:      'IBM Plex Mono', monospace;
    --sans:      'IBM Plex Sans', sans-serif;
  }

  * { box-sizing: border-box; margin: 0; padding: 0; }

  body {
    background: var(--bg);
    color: var(--text);
    font-family: var(--sans);
    font-weight: 300;
    min-height: 100vh;
    padding: 0 0 3rem 0;
  }

  /* ── Header ── */
  header {
    border-bottom: 1px solid var(--border);
    padding: 1.25rem 2rem;
    display: flex;
    align-items: baseline;
    gap: 1.5rem;
  }
  header h1 {
    font-family: var(--mono);
    font-size: 1rem;
    font-weight: 600;
    letter-spacing: 0.08em;
    color: var(--green);
  }
  header .meta {
    font-family: var(--mono);
    font-size: 0.72rem;
    color: var(--text-dim);
  }
  .health-badge {
    margin-left: auto;
    font-family: var(--mono);
    font-size: 0.72rem;
    font-weight: 600;
    padding: 0.25rem 0.75rem;
    border-radius: 2px;
    letter-spacing: 0.1em;
  }
  .health-OK           { background: #14391f; color: var(--green); }
  .health-WARNING      { background: #3b2800; color: var(--amber); }
  .health-ERROR        { background: #3b0d0d; color: var(--red);   }
  .health-SYSTEM_ERROR { background: #3b0d0d; color: var(--red);   }

  /* ── Main grid ── */
  main {
    max-width: 900px;
    margin: 0 auto;
    padding: 2rem 1.5rem 0;
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(260px, 1fr));
    gap: 1px;
    background: var(--border);
    border: 1px solid var(--border);
  }

  .card {
    background: var(--surface);
    padding: 1.5rem;
  }
  .card:hover { background: var(--surface2); }

  .card-label {
    font-size: 0.68rem;
    font-family: var(--mono);
    letter-spacing: 0.12em;
    color: var(--text-dim);
    text-transform: uppercase;
    margin-bottom: 0.75rem;
  }

  .card-value {
    font-family: var(--mono);
    font-size: 2.2rem;
    font-weight: 600;
    line-height: 1;
    color: var(--text);
  }
  .card-value .unit {
    font-size: 1rem;
    font-weight: 400;
    color: var(--text-dim);
    margin-left: 0.25rem;
  }

  .card-sub {
    font-size: 0.72rem;
    color: var(--text-dim);
    margin-top: 0.5rem;
    font-family: var(--mono);
  }

  /* ── Relay card (full width) ── */
  .card-relay {
    grid-column: 1 / -1;
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 1rem;
  }

  .relay-info { flex: 1; }

  .relay-status {
    font-family: var(--mono);
    font-size: 1.4rem;
    font-weight: 600;
    letter-spacing: 0.05em;
  }
  .relay-ON  { color: var(--green); }
  .relay-OFF { color: var(--text-dim); }

  .relay-controls { display: flex; gap: 0.75rem; }

  .btn {
    font-family: var(--mono);
    font-size: 0.78rem;
    font-weight: 600;
    letter-spacing: 0.1em;
    padding: 0.6rem 1.4rem;
    border: 1px solid;
    cursor: pointer;
    transition: background 0.15s, color 0.15s;
    text-transform: uppercase;
    border-radius: 2px;
  }
  .btn-on {
    border-color: var(--green-dim);
    color: var(--green);
    background: transparent;
  }
  .btn-on:hover { background: #14391f; }

  .btn-off {
    border-color: #3a2020;
    color: var(--red);
    background: transparent;
  }
  .btn-off:hover { background: #2a1010; }

  /* ── System row ── */
  .card-sys {
    grid-column: 1 / -1;
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(180px, 1fr));
    gap: 1.5rem;
  }

  .sys-item { }
  .sys-item .sys-label {
    font-size: 0.65rem;
    font-family: var(--mono);
    color: var(--text-dim);
    letter-spacing: 0.1em;
    text-transform: uppercase;
    margin-bottom: 0.3rem;
  }
  .sys-item .sys-val {
    font-family: var(--mono);
    font-size: 0.85rem;
    color: var(--text);
  }

  .dot {
    display: inline-block;
    width: 7px; height: 7px;
    border-radius: 50%;
    margin-right: 0.4rem;
    vertical-align: middle;
  }
  .dot-green { background: var(--green); box-shadow: 0 0 6px var(--green); }
  .dot-red   { background: var(--red);   box-shadow: 0 0 6px var(--red); }
  .dot-amber { background: var(--amber); box-shadow: 0 0 6px var(--amber); }

  /* ── Footer ── */
  footer {
    max-width: 900px;
    margin: 1.5rem auto 0;
    padding: 0 1.5rem;
    font-size: 0.68rem;
    font-family: var(--mono);
    color: var(--text-dim);
    display: flex;
    gap: 2rem;
  }

  #last-updated { margin-left: auto; }
</style>
</head>
<body>

<header>
  <h1>&#9650; ESP-BOTANIC</h1>
  <span class="meta">%DEVICE% &nbsp;/&nbsp; %FIRM%</span>
  <span class="health-badge health-%HEALTH%">%HEALTH%</span>
  <a href="/settings" style="font-family:var(--mono);font-size:0.72rem;color:var(--text-dim);
     text-decoration:none;margin-left:0.75rem;padding:0.25rem 0.75rem;
     border:1px solid var(--border);border-radius:2px;" onmouseover="this.style.color='var(--green)'"
     onmouseout="this.style.color='var(--text-dim)'">Settings</a>
</header>

<main id="grid">

  <!-- Sensor cards -->
  <div class="card">
    <div class="card-label">Air Temperature</div>
    <div class="card-value" id="air-temp">%AIR_TEMP%<span class="unit">°C</span></div>
    <div class="card-sub" id="temp-range">Range: %TEMP_MIN% – %TEMP_MAX% °C</div>
  </div>

  <div class="card">
    <div class="card-label">Relative Humidity</div>
    <div class="card-value" id="humidity">%HUMIDITY%<span class="unit">%</span></div>
  </div>

  <div class="card">
    <div class="card-label">Pressure</div>
    <div class="card-value" id="pressure">%PRESSURE%<span class="unit">hPa</span></div>
  </div>

  <div class="card">
    <div class="card-label">Soil Moisture</div>
    <div class="card-value" id="soil">%SOIL%<span class="unit">%</span></div>
    <div class="card-sub">%SOIL_STATUS%</div>
  </div>

  <!-- Relay control (full-width) -->
  <div class="card card-relay">
    <div class="relay-info">
      <div class="card-label">Water Relay</div>
      <div class="relay-status relay-%RELAY_STATE%" id="relay-status">%RELAY_STATE%</div>
      <div class="card-sub" id="relay-sub">Manual control</div>
    </div>
    <div class="relay-controls">
      <button class="btn btn-on"  onclick="setRelay('ON')">Water ON</button>
      <button class="btn btn-off" onclick="setRelay('OFF')">Water OFF</button>
    </div>
  </div>

  <!-- System info (full-width) -->
  <div class="card card-sys">
    <div class="sys-item">
      <div class="sys-label">WiFi</div>
      <div class="sys-val">
        <span class="dot %WIFI_DOT%"></span>%WIFI_STATUS%
      </div>
    </div>
    <div class="sys-item">
      <div class="sys-label">MQTT</div>
      <div class="sys-val">
        <span class="dot %MQTT_DOT%"></span>%MQTT_STATUS%
      </div>
    </div>
    <div class="sys-item">
      <div class="sys-label">Hardware</div>
      <div class="sys-val">%HARDWARE%</div>
    </div>
    <div class="sys-item">
      <div class="sys-label">Uptime</div>
      <div class="sys-val" id="uptime">%UPTIME%</div>
    </div>
    <div class="sys-item">
      <div class="sys-label">IP</div>
      <div class="sys-val">%IP%</div>
    </div>
  </div>

</main>

<footer>
  <span>%FIRM%</span>
  <span id="last-updated">— refreshed at page load</span>
</footer>

<script>
  // ── Relay control ─────────────────────────────────────────────
  function setRelay(state) {
    fetch('/relay', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: 'state=' + state
    }).then(r => r.text()).then(() => refreshData());
  }

  // ── Live data refresh (no full page reload) ───────────────────
  function refreshData() {
    fetch('/data')
      .then(r => r.json())
      .then(d => {
        setText('air-temp',      d.air_temp  ?? '—');
        setText('humidity',      d.humidity  ?? '—');
        setText('pressure',      d.pressure  ?? '—');
        setText('soil',          d.soil      ?? '—');

        const rs = document.getElementById('relay-status');
        rs.textContent = d.relay;
        rs.className = 'relay-status relay-' + d.relay;

        document.getElementById('uptime').textContent = d.uptime;
        document.getElementById('last-updated').textContent =
          '— updated ' + new Date().toLocaleTimeString();
      })
      .catch(() => {});
  }

  function setText(id, val) {
    // Preserve the <span class="unit"> child if present
    const el = document.getElementById(id);
    if (!el) return;
    const unit = el.querySelector('.unit');
    el.firstChild.textContent = val;
    if (unit && !el.contains(unit)) el.appendChild(unit);
  }

  setInterval(refreshData, 10000);   // refresh every 10s
</script>
</body>
</html>
)rawhtml";