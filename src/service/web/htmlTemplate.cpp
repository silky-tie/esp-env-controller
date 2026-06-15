#include "htmlTemplate.h"

const char GREENHOUSE_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>%DEVICE%</title>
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
*{box-sizing:border-box;margin:0;padding:0;}
  body{background:var(--bg);color:var(--text);font-family:var(--sans);
       font-weight:300;min-height:100vh;padding-bottom:3rem;}
 
  /* ── Header ── */
  header{
      border-bottom:1px solid var(--border);
      padding:1.25rem 2rem;
      display:flex;
      align-items:center;
      gap:.75rem;
      flex-wrap:wrap;        /* ← allows items to wrap on narrow screens */
    }
    header h1{
      font-family:var(--mono);font-size:1rem;font-weight:600;
      color:var(--green);letter-spacing:.08em;
      flex-shrink:0;         /* ← never shrink the title */
    }
    header .meta{
      font-family:var(--mono);font-size:.72rem;color:var(--text-dim);
    }
    @media(max-width:480px){
      header{padding:1rem 1.25rem;gap:.5rem;}
      header .meta{display:none;}          /* hide device/firmware on mobile */
      .health-badge{margin-left:auto;}     /* push badge to right edge */
    }
  .health-badge{margin-left:auto;font-family:var(--mono);font-size:.72rem;
                font-weight:600;padding:.25rem .75rem;border-radius:2px;letter-spacing:.1em;}
  .health-OK          {background:#14391f;color:var(--green);}
  .health-WARNING     {background:#3b2800;color:var(--amber);}
  .health-ERROR       {background:#3b0d0d;color:var(--red);}
  .health-SYSTEM_ERROR{background:#3b0d0d;color:var(--red);}
  a.settings-link{font-family:var(--mono);font-size:.72rem;color:var(--text-dim);
                  text-decoration:none;margin-left:.75rem;padding:.25rem .75rem;
                  border:1px solid var(--border);border-radius:2px;}
  a.settings-link:hover{color:var(--green);border-color:var(--green-dim);}

  /* ── Fault banner ── */
  .fault-banner{
    grid-column:1/-1;
    display:none;
    margin-bottom:.25rem;
  } 
  .fault-banner.has-faults{ display:block; }
  .fault-list{
    background:#1e0f0f;border:1px solid #5a1f1f;border-radius:var(--r);
    padding:.75rem 1rem;display:flex;flex-wrap:wrap;gap:.5rem;align-items:center;
  }
  .fault-item{
    font-family:var(--mono);font-size:.75rem;font-weight:600;
    background:#3b0d0d;color:var(--red);border:1px solid #5a1f1f;
    border-radius:var(--r);padding:.3rem .65rem;
    display:flex;align-items:center;gap:.4rem;
  }
  .fault-item::before{ content:'⚠'; font-size:.8rem; }
  .fault-item.fault-high{ color:#fb923c;background:#2d1500;border-color:#7c3500; }
  .fault-item.fault-low { color:#818cf8;background:#0f1030;border-color:#2a2d6e; }
  .fault-banner-label{
    font-family:var(--mono);font-size:.68rem;color:var(--red);
    text-transform:uppercase;letter-spacing:.1em;margin-right:.25rem;
  }
 
  /* ── Grid ── */
  main{max-width:900px;margin:0 auto;padding:2rem 1.5rem 0;
       display:grid;grid-template-columns:repeat(auto-fill,minmax(260px,1fr));
       gap:1px;background:var(--border);border:1px solid var(--border);}
  .card{background:var(--surface);padding:1.5rem;}
  .card:hover{background:var(--surface2);}
  .card-label{font-size:.68rem;font-family:var(--mono);letter-spacing:.12em;
              color:var(--text-dim);text-transform:uppercase;margin-bottom:.75rem;}
  .card-value{font-family:var(--mono);font-size:2.2rem;font-weight:600;
              line-height:1;color:var(--text);}
  .card-value .unit{font-size:1rem;font-weight:400;color:var(--text-dim);margin-left:.25rem;}
  .card-sub{font-size:.72rem;color:var(--text-dim);margin-top:.5rem;font-family:var(--mono);}
  /* ── Spark layout ── */
  .card-inner{display:flex;align-items:center;justify-content:space-between;gap:.5rem;}
  .card-inner .card-text{flex:1;min-width:0;}
  .spark-wrap{flex-shrink:0;width:80px;height:28px;opacity:.7;}
  .spark-wrap svg{display:block;}

  /* ── Task card ── */
  .card-tasks{grid-column:1/-1;}
  .task-row{display:flex;align-items:center;gap:.75rem;padding:.5rem 0;border-bottom:1px solid var(--border);}
  .task-row:last-child{border-bottom:none;}
  .task-state-dot{width:8px;height:8px;border-radius:50%;flex-shrink:0;}
  .dot-pending {background:var(--border);}
  .dot-due     {background:var(--amber);box-shadow:0 0 5px var(--amber);}
  .dot-overdue {background:var(--red);box-shadow:0 0 5px var(--red);}
  .dot-critical{background:var(--red);box-shadow:0 0 8px var(--red);animation:pulse 1.2s infinite;}
  .task-name{flex:1;font-size:.85rem;}
  .task-when{font-family:var(--mono);font-size:.72rem;color:var(--text-dim);}
 
  /* ── Relay card ── */
  .card-relay{grid-column:1/-1;}
  .relay-status{font-family:var(--mono);font-size:1.1rem;font-weight:600;
                letter-spacing:.05em;margin:.25rem 0;}
  .relay-ON {color:var(--green);}
  .relay-OFF{color:var(--text-dim);}
  .btn{font-family:var(--mono);font-size:.75rem;font-weight:600;
       letter-spacing:.1em;padding:.5rem 1.1rem;border:1px solid;
       cursor:pointer;transition:background .15s;border-radius:2px;text-transform:uppercase;}
  .btn-on {border-color:var(--green-dim);color:var(--green);background:transparent;}
  .btn-on:hover{background:#14391f;}
  .btn-off{border-color:#3a2020;color:var(--red);background:transparent;}
  .btn-off:hover{background:#2a1010;}
 
  /* ── System row ── */
  .card-sys{grid-column:1/-1;display:grid;
            grid-template-columns:repeat(auto-fill,minmax(180px,1fr));gap:1.5rem;}
  .sys-label{font-size:.65rem;font-family:var(--mono);color:var(--text-dim);
             letter-spacing:.1em;text-transform:uppercase;margin-bottom:.3rem;}
  .sys-val{font-family:var(--mono);font-size:.85rem;}
  .dot{display:inline-block;width:7px;height:7px;border-radius:50%;margin-right:.4rem;vertical-align:middle;}
  .dot-green{background:var(--green);box-shadow:0 0 6px var(--green);}
  .dot-red  {background:var(--red);  box-shadow:0 0 6px var(--red);}
  /* ── RSSI bars ── */
  .rssi{display:inline-flex;align-items:flex-end;gap:2px;height:14px;vertical-align:middle;margin-left:.3rem;}
  .rssi b{display:inline-block;width:4px;border-radius:1px;background:var(--border);}
  .rssi b.lit{background:var(--green);}
  .rssi b:nth-child(1){height:4px;}
  .rssi b:nth-child(2){height:8px;}
  .rssi b:nth-child(3){height:13px;}
 
  footer{display:flex; justify-content:center;align-items:center; max-width:900px;margin:1.5rem auto 0;padding:0 1.5rem;
         font-size:.68rem;font-family:var(--mono);color:var(--text-dim);display:flex;gap:2rem;}
  #last-updated{margin-left:auto;}
</style>
</head>
<body>
 
<header>
  <h1>&#9650; ESP-BOTANIC</h1>
  <span class="meta">%DEVICE% &nbsp;/&nbsp; %FIRM%</span>
  <span class="health-badge health-%HEALTH%">%HEALTH%</span>
  <a href="%GRAFANA_URL%" target="_blank" class="settings-link">Grafana &#8599;</a>
  <a href="/settings" class="settings-link">Settings</a>
</header>

<main>

<!-- ── Active fault banner ── -->
<div class="fault-banner" id="fault-banner">
  <div class="fault-list">
    <span class="fault-banner-label">&#9888; Active Alerts</span>
    <span id="fault-items"></span>
  </div>
</div>

  <!-- Greenhouse air temp -->
  <div class="card">
    <div class="card-label">Air Temperature</div>
    <div class="card-inner">
      <div class="card-text">
        <div class="card-value" id="air-temp">%AIR_TEMP%<span class="unit">°C</span></div>
        <div class="card-sub">Range: %TEMP_MIN% – %TEMP_MAX% °C</div>
      </div>
      <div class="spark-wrap" style="display:none"><div id="spark-temp" style="width:80px;height:28px"></div></div>
    </div>
  </div>
 
  
  <!-- Humidity -->
  <div class="card">
  <div class="card-label">Relative Humidity</div>
  <div class="card-inner">
    <div class="card-text">
      <div class="card-value" id="humidity">%HUMIDITY%<span class="unit">%</span></div>
    </div>
    <div class="spark-wrap" style="display:none"><div id="spark-hum" style="width:80px;height:28px"></div></div>
  </div>
  </div>
  
  <!-- Pressure -->
  <div class="card">
  <div class="card-label">Pressure</div>
  <div class="card-inner">
    <div class="card-text">
      <div class="card-value" id="pressure">%PRESSURE%<span class="unit">hPa</span></div>
    </div>
    <div class="spark-wrap" style="display:none"><div id="spark-pressure" style="width:80px;height:28px"></div></div>
  </div>
  </div>
  
  <!-- External temp — shown only when enabled -->
  <div class="card" id="ext-card" style="display:%EXT_ENABLED%">
    <div class="card-label" id="ext-label">%EXT_LABEL%</div>
    <div class="card-inner">
      <div class="card-text">
        <div class="card-value" id="ext-temp">%EXT_TEMP%<span class="unit">°C</span></div>
        <div class="card-sub">External probe</div>
      </div>
      <div class="spark-wrap" style="display:none"><div id="spark-ext" style="width:80px;height:28px"></div></div>
    </div>
  </div>

  <div class="card">
  <div class="card-label" style="display:flex;align-items:center;gap:.4rem">
    <span id="lux-icon" style="color:var(--text-dim);line-height:0"></span>
    Light
  </div>
  <div class="card-inner">
    <div class="card-text">
      <div class="card-value" id="light">%LIGHT%<span class="unit">lux</span></div>
      <div id="lux-label" style="font-family:var(--mono);font-size:.7rem;
           color:var(--text-dim);letter-spacing:.08em;margin-top:.3rem">%LUX_LEVEL%</div>
    </div>
    <div class="spark-wrap" style="display:none">
    <div id="spark-lux" style="width:80px;height:28px"></div></div>
  </div>
  </div>

  <div class="card">
  <div class="card-label">Environment</div>
  <div class="card-inner">
    <div class="card-text">
      <div class="card-value" style="font-size:1.1rem" id="env-state">%ENV_STATE%</div>
      <div class="card-sub" id="env-sub">—</div>
    </div>
    </div>
  </div>

    <!-- Water usage -->
  <div class="card">
    <div class="card-label">Water Usage</div>
    <div class="card-inner">
      <div class="card-text">
        <div class="card-value" id="water-daily">%WATER_DAILY_L%<span class="unit">L</span></div>
        <div class="card-sub">
          Flow now: <span id="flow-lpm">%FLOW_LPM%</span> L/min
        </div>
      </div>
    </div>
  </div>

    <!-- Greenhouse entry pause -->
  <div class="card" id="relay-pause-card">
    <div class="card-label">Greenhouse Entry</div>
    <div class="card-inner">
      <div class="card-text">
        <div class="card-value" style="font-size:1.15rem" id="relay-pause-state">Ready</div>
        <div class="card-sub" id="relay-pause-sub">Watering and misting allowed</div>
        <div style="margin-top:.9rem">
          <button class="btn btn-off" onclick="pauseWateringMist()" id="relay-pause-btn">Pause</button>
        </div>
      </div>
    </div>
  </div>


  <!-- Relay zones — dynamically built server-side -->
  <div class="card card-relay">
    <div class="card-label">Watering Control</div>
    <div id="relay-zones">%RELAY_ZONES%</div>
  </div>
 
  <!-- System info -->
  <!-- Task summary card — top 2 tasks by priority -->
  <div class="card card-tasks" id="task-card" style="grid-column:1/-1">
    <div class="card-label" style="display:flex;align-items:center;justify-content:space-between">
      <span>&#9745; Tasks</span>
      <a href="/tasks" style="font-family:var(--mono);font-size:.68rem;color:var(--text-dim);
         text-decoration:none;padding:.2rem .6rem;border:1px solid var(--border);
         border-radius:2px" onmouseover="this.style.color='var(--green)'"
         onmouseout="this.style.color='var(--text-dim)'">Manage all &#8599;</a>
    </div>
    <div id="task-summary">%TASK_SUMMARY%</div>
  </div>

  <!-- System info -->
  <div class="card card-sys">
    <div>
      <div class="sys-label">WiFi</div>
      <div class="sys-val">
        <span class="dot %WIFI_DOT%"></span>%WIFI_STATUS%
        <span class="rssi" id="rssi-bars">
          <b class="%RSSI_B1%"></b><b class="%RSSI_B2%"></b><b class="%RSSI_B3%"></b>
        </span>
      </div>
    </div>
    <div>
      <div class="sys-label">MQTT</div>
      <div class="sys-val"><span class="dot %MQTT_DOT%"></span>%MQTT_STATUS%</div>
    </div>
    <div>
      <div class="sys-label">Hardware</div>
      <div class="sys-val">%HARDWARE%</div>
    </div>
    <div>
      <div class="sys-label">Uptime</div>
      <div class="sys-val" id="uptime">%UPTIME%</div>
    </div>

  </div>
 
</main>
 
<footer>
  <span>%FIRM%</span>
  <span id="footer-datetime">—</span>
</footer>
 
<script>
// ── Relay control ─────────────────────────────────────────────
function setRelay(zone, state) {
  fetch('/relay', {
    method:'POST',
    headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:'zone=' + zone + '&state=' + state
  }).then(r => r.text()).then(s => {
    const el = document.getElementById('relay-' + zone);
    if (el) { el.textContent = s; el.className = 'relay-status relay-' + s; }
  });
}

function pauseWateringMist() {
  fetch('/entry-pause', {method:'POST'})
    .then(r => r.json())
    .then(() => refreshData());
}

 
// ── Live refresh ──────────────────────────────────────────────
function refreshData() {
  fetch('/data').then(r => r.json()).then(d => {
    setVal('air-temp',  d.air_temp);
    setVal('humidity',  d.humidity);
    setVal('pressure',  d.pressure);
    setVal('ext-temp',  d.ext_temp);
    setVal('soil',      d.soil);
    setVal('light', d.lux);
    setVal('water-daily', d.water_daily_l);

    if (d.relay_pause_active !== undefined) {
      const stateEl = document.getElementById('relay-pause-state');
      const subEl = document.getElementById('relay-pause-sub');
      const btnEl = document.getElementById('relay-pause-btn');

      if (btnEl && d.relay_pause_minutes !== undefined) {
        btnEl.textContent = 'Pause ' + d.relay_pause_minutes + ' min';
      }

      if (d.relay_pause_active) {
        const sec = d.relay_pause_remaining_s || 0;
        const min = Math.floor(sec / 60);
        const rem = sec % 60;
        if (stateEl) {
          stateEl.textContent = 'Watering paused';
          stateEl.style.color = 'var(--amber)';
        }
        if (subEl) {
          subEl.textContent = 'Watering/misting blocked for ' + min + 'm ' + rem + 's';
        }
      } else {
        if (stateEl) {
          stateEl.textContent = 'Watering armed';
          stateEl.style.color = 'var(--green)';
        }
        if (subEl) {
          subEl.textContent = 'Watering and misting allowed';
        }
      }
    }


    const flowEl = document.getElementById('flow-lpm');
    if (flowEl) flowEl.textContent = (d.flow_lpm === null || d.flow_lpm === undefined) ? '—' : d.flow_lpm;

    if (d.lux_level) {
      const icon = document.getElementById('lux-icon');
      const lbl  = document.getElementById('lux-label');

      const colours = {
        Sunny:    'var(--amber)',
        Overcast: 'var(--text-dim)',
        Night:    '#7b93c4',
        Unknown:  'var(--text-dim)'
      };

      if (icon) {
        icon.innerHTML = LUX_ICONS[d.lux_level] || LUX_ICONS.Unknown;
        icon.style.color = colours[d.lux_level] || 'var(--text-dim)';
      } 
      if (lbl)  lbl.textContent = d.lux_level;
    }


    document.getElementById('uptime').textContent = d.uptime;

    if (d.time && d.date) {
    document.getElementById('footer-datetime').textContent = d.date + '  ' + d.time;
}
 
    // Update relay states (d.relay is an array)
    if (Array.isArray(d.relay)) {
      d.relay.forEach((s, i) => {
        const el = document.getElementById('relay-' + i);
        if (el) { el.textContent = s; el.className = 'relay-status relay-' + s; }
      });
    }
 
    // Per-zone soil
    if (Array.isArray(d.soil_zones)) {
      d.soil_zones.forEach((v, i) => {
        const el = document.getElementById('soil-z' + i);
        if (el) el.textContent = (v === null) ? '—' : v + '%';
      });
    }

    if (d.humidity !== null && d.humidity !== undefined) {
    // Update any mist zone humidity displays
    document.querySelectorAll('[id^="mist-hum-"]').forEach(el => {
      el.textContent = Math.round(d.humidity) + '%';
    });
}
    // RSSI bars
    if (d.rssi_bars !== undefined) {
      const bars = d.rssi_bars;
      const b = document.querySelectorAll('#rssi-bars b');
      b.forEach((el, i) => el.className = (i < bars) ? 'lit' : '');
    }

    // ── Fault banner ─────────────────────────────────────────────
    if (d.faults) {
      const items = [];

      if (d.faults.temp && d.faults.temp.active) {
        const det = d.faults.temp.detail || '';
        items.push(`<span class="fault-item fault-${det}">Temp ${det}</span>`);
      }

      if (d.faults.humidity && d.faults.humidity.active) {
        const det = d.faults.humidity.detail || '';
        items.push(`<span class="fault-item fault-${det}">Humidity ${det}</span>`);
      }

      if (d.faults.leak && d.faults.leak.active) {
        items.push('<span class="fault-item fault-high">&#128167; Leak detected</span>');
      }

      if (Array.isArray(d.faults.soil)) {
        d.faults.soil.forEach(s => {
          if (s.active) {
            const name = d.relay && d.relay[s.zone] !== undefined
              ? 'Zone ' + (s.zone + 1)
              : 'Soil ' + s.zone;
            const det = s.detail || '';
            items.push(`<span class="fault-item fault-${det}">${name} ${det}</span>`);
          }
          if (s.flow) {
            items.push(`<span class="fault-item fault-high">Zone ${s.zone + 1} no flow</span>`);
          }
        });
      }

  const banner = document.getElementById('fault-banner');
  const faultEl = document.getElementById('fault-items');
  faultEl.innerHTML = items.join('');
  banner.className = items.length > 0 ? 'fault-banner has-faults' : 'fault-banner';
  }

  //env state 
  const STATE_LABELS = {
    night_idle:     ['Night',        'var(--text-dim)', 'Monitoring only'],
    morning_warmup: ['Warming Up',   'var(--amber)',    'Below 20°C'],
    cool:           ['Cool Day',     '#60a5fa',         'Below 20°C'],   
    optimal:        ['Optimal ✓',    'var(--green)',    'All conditions good'],
    stress_heat:    ['Cooling',      'var(--amber)',    'Misting active'],
    stress_humid:   ['High Humidity','var(--red)',      'Misting suspended'],
    stress_dry:     ['Dry Conditions', 'var(--amber)',    'Misting active'],
    stress_cold:    ['Cold Warning', '#818cf8',         'Check heating']
  };

  if (d.env_state) {
    const [label, colour, sub] = STATE_LABELS[d.env_state] || ['Unknown', 'var(--text-dim)', ''];
    const el = document.getElementById('env-state');
    el.textContent = label;
    el.style.color = colour;
    const subEl = document.getElementById('env-sub');
    if (subEl) subEl.textContent = sub;
  }


  // Sparkline gate
    if (d.spark_en) {
      document.querySelectorAll('.spark-wrap').forEach(el => el.style.display = 'block');
      if (!window._sparkLoaded) { fetchSparklines(); window._sparkLoaded = true; }
    } else {
      document.querySelectorAll('.spark-wrap').forEach(el => el.style.display = 'none');
      window._sparkLoaded = false;
    }
  }).catch(() => {});
}

function drawSparkline(canvasId, values, color='#4ade80') {
  const el = document.getElementById(canvasId);
  if (!el || !values.length) return;
  const w = 80, h = 28;
  const valid = values.filter(v => v !== null && v !== 0);  // ← add v !== 0
  if (valid.length < 2) return;
  const min = Math.min(...valid), max = Math.max(...valid);
  const range = max - min || 1;
  const pts = valid.map((v, i) => {        // ← iterate valid, not values
    const x = (i / (valid.length - 1)) * w;
    const y = h - ((v - min) / range) * (h - 4) - 2;
    return `${x},${y}`;
  }).join(' ');
  el.innerHTML = `<svg viewBox="0 0 ${w} ${h}" width="${w}" height="${h}">
    <polyline points="${pts}" fill="none" stroke="${color}" stroke-width="1.5"
              stroke-linejoin="round" stroke-linecap="round"/>
  </svg>`;
}

function fetchSparklines() {
  fetch('/spark').then(r => r.json()).then(d => {
    drawSparkline('spark-temp', d.temp,           '#2a864c');
    drawSparkline('spark-hum',  d.hum,            '#2a864c');
    drawSparkline('spark-ext',  d.ext,            '#2a864c');
    drawSparkline('spark-lux',  d.lux,            '#2a864c');
    drawSparkline('spark-pressure', d.pressure,   '#2a864c');
    if (d.soil) {
      Object.keys(d.soil).forEach(zi => {
        drawSparkline('spark-soil-' + zi, d.soil[zi], '#a78bfa');
      });
    }
  }).catch(() => {});
}
 
function setVal(id, val) {
  const el = document.getElementById(id);
  if (!el) return;
  const unit = el.querySelector('.unit');
  el.childNodes[0].textContent = (val === null || val === undefined) ? '—' : val;
  if (unit && !el.contains(unit)) el.appendChild(unit);
}

const LUX_ICONS = {
  Sunny:    `<svg viewBox="0 0 28 28" width="28" height="28" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"><circle cx="14" cy="14" r="5"/><line x1="14" y1="2" x2="14" y2="5.5"/><line x1="14" y1="22.5" x2="14" y2="26"/><line x1="2" y1="14" x2="5.5" y2="14"/><line x1="22.5" y1="14" x2="26" y2="14"/><line x1="5.6" y1="5.6" x2="8.1" y2="8.1"/><line x1="19.9" y1="19.9" x2="22.4" y2="22.4"/><line x1="22.4" y1="5.6" x2="19.9" y2="8.1"/><line x1="8.1" y1="19.9" x2="5.6" y2="22.4"/></svg>`,
  Overcast: `<svg viewBox="0 0 28 28" width="28" height="28" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="M7 18a5 5 0 1 1 4.1-7.8A4 4 0 1 1 20 14H7z"/></svg>`,
  Night:    `<svg viewBox="0 0 28 28" width="28" height="28" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"><path d="M21 16.5A9 9 0 1 1 11.5 7a7 7 0 0 0 9.5 9.5z"/></svg>`,
  Unknown:  `<svg viewBox="0 0 28 28" width="28" height="28" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"><circle cx="14" cy="14" r="11" stroke-dasharray="3 3"/><text x="14" y="19" text-anchor="middle" font-size="12" stroke="none" fill="currentColor">?</text></svg>`
};
 
refreshData();
setInterval(refreshData, 5000);
</script>
</body>
</html>
)rawhtml";