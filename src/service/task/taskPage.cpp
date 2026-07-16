#include "taskPage.h"
#include "taskManager.h"
#include "config/appConfig.h"
#include "vikunjaClient.h"
#include "secrets.h"
#include <Arduino.h>
#include <ESPAsyncWebServer.h>

#ifndef VIKUNJA_DIRECT_HOST
#error "VIKUNJA_DIRECT_HOST is not defined in secrets.h"
#endif

#ifndef VIKUNJA_DIRECT_PORT
#error "VIKUNJA_DIRECT_PORT is not defined in secrets.h"
#endif

// ═══════════════════════════════════════════════════════════════
//  HTML
// ═══════════════════════════════════════════════════════════════
static const char TASKS_HTML[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Tasks — ESP-Botanic</title>
<style>
  :root {
    --bg:#0e1210;--surface:#161c18;--surface2:#1e2822;--border:#2a3830;
    --green:#4ade80;--green-dim:#2d6b45;--text:#d4e4d8;--text-dim:#607868;
    --red:#f87171;--amber:#fbbf24;
    --mono:'Courier New',monospace;--r:4px;
  }
  *{box-sizing:border-box;margin:0;padding:0;}
  body{background:var(--bg);color:var(--text);font-family:sans-serif;font-size:15px;padding-bottom:4rem;}
  header{border-bottom:1px solid var(--border);padding:1.2rem 1.5rem;display:flex;align-items:center;gap:1rem;}
  header h1{font-family:var(--mono);font-size:.95rem;color:var(--green);letter-spacing:.08em;}
  a.back{font-family:var(--mono);font-size:.75rem;color:var(--text-dim);text-decoration:none;margin-left:auto;}
  a.back:hover{color:var(--green);}
  .page{max-width:560px;margin:0 auto;padding:2rem 1.5rem;}
  h2{font-size:1.1rem;margin-bottom:.5rem;}
  .sub{font-size:.82rem;color:var(--text-dim);margin-bottom:2rem;line-height:1.5;}
  .sub a{color:var(--text-dim);}
  .sub a:hover{color:var(--green);}
  .tcard{background:var(--surface);border:1px solid var(--border);border-radius:var(--r);
         padding:1.1rem;margin-bottom:.75rem;}
  .tcard.state-due      {border-left:3px solid var(--amber);}
  .tcard.state-overdue  {border-left:3px solid var(--red);}
  .tcard.state-critical {border-left:3px solid var(--red);background:#1a1212;}
  .tcard.state-pending  {border-left:3px solid var(--border);}
  .thead{display:flex;align-items:flex-start;gap:.75rem;margin-bottom:.75rem;}
  .tname{flex:1;font-weight:600;font-size:.95rem;}
  .tbadge{font-family:var(--mono);font-size:.65rem;letter-spacing:.08em;
          padding:.2rem .6rem;border-radius:2px;text-transform:uppercase;white-space:nowrap;}
  .badge-pending {background:#1a2a1a;color:var(--text-dim);}
  .badge-due     {background:#2a1e00;color:var(--amber);}
  .badge-overdue {background:#2a0d0d;color:var(--red);}
  .badge-critical{background:#3a0d0d;color:var(--red);animation:pulse 1.5s infinite;}
  @keyframes pulse{0%,100%{opacity:1}50%{opacity:.6}}
  .tmeta{display:flex;gap:1.5rem;margin-bottom:.85rem;flex-wrap:wrap;}
  .tmeta-item{font-size:.75rem;color:var(--text-dim);font-family:var(--mono);}
  .tmeta-item span{color:var(--text);display:block;margin-top:.1rem;}
  .tactions{display:flex;gap:.6rem;flex-wrap:wrap;}
  .btn{font-family:var(--mono);font-size:.75rem;font-weight:600;letter-spacing:.08em;
       padding:.45rem .9rem;border-radius:var(--r);cursor:pointer;border:1px solid;
       transition:background .15s;text-decoration:none;display:inline-block;}
  .btn-done{background:var(--green-dim);color:var(--green);border-color:var(--green-dim);}
  .btn-done:hover{background:#1e4d2e;}
  .btn-ext{background:transparent;color:var(--text-dim);border-color:var(--border);}
  .btn-ext:hover{border-color:var(--green-dim);color:var(--green);}
  .toast{position:fixed;bottom:1.5rem;left:50%;transform:translateX(-50%);
         background:#14391f;border:1px solid var(--green-dim);color:var(--green);
         font-family:var(--mono);font-size:.8rem;padding:.6rem 1.2rem;
         border-radius:var(--r);display:none;z-index:20;}
  .toast.err{background:#2a0d0d;border-color:#5a1f1f;color:var(--red);}
</style>
</head>
<body>
<header>
  <h1>&#9650; ESP-BOTANIC</h1>
  <a class="back" href="/">&#8592; Dashboard</a>
</header>
<div class="page">
  <h2>Tasks</h2>
  <p class="sub">
    Showing <strong style="color:var(--green)">esp-botanic</strong> tasks from Vikunja.
    Add or edit at <a href="%VIKUNJA_URL%" target="_blank">%VIKUNJA_HOST% &#8599;</a>
  </p>
  <div id="task-list">%TASK_CARDS%</div>
</div>
<div class="toast" id="toast"></div>
<script>
function showToast(msg, err) {
  const t = document.getElementById('toast');
  t.textContent = msg;
  t.className = 'toast' + (err ? ' err' : '');
  t.style.display = 'block';
  setTimeout(() => t.style.display = 'none', 2500);
}
function markDone(id) {
  fetch('/tasks/done', {
    method:'POST',
    headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:'id=' + id
  })
  .then(r => r.json())
  .then(d => {
    if (d.status === 'ok') { showToast('✓ Marked done'); setTimeout(() => location.reload(), 900); }
    else showToast('Error: ' + (d.error || 'unknown'), true);
  })
  .catch(() => showToast('Request failed', true));
}
</script>
</body>
</html>
)html";

// ═══════════════════════════════════════════════════════════════
//  CARD BUILDER
// ═══════════════════════════════════════════════════════════════

static const char* badgeClass(TaskState s) {
    switch (s) {
        case TaskState::DUE:      return "badge-due";
        case TaskState::OVERDUE:  return "badge-overdue";
        case TaskState::CRITICAL: return "badge-critical";
        default:                  return "badge-pending";
    }
}
static const char* cardClass(TaskState s) {
    switch (s) {
        case TaskState::DUE:      return "state-due";
        case TaskState::OVERDUE:  return "state-overdue";
        case TaskState::CRITICAL: return "state-critical";
        default:                  return "state-pending";
    }
}
static String daysStr(int32_t d) {
    if (d == INT32_MAX) return "no due date";
    if (d <  0) return String(-d) + "d overdue";
    if (d == 0) return "due today";
    return "in " + String(d) + "d";
}
static const char* priorityStr(uint8_t p) {
    if (p >= 4) return "high";
    if (p >= 2) return "medium";
    return "low";
}

static String buildTaskCards() {
    uint8_t count = vikunjaCacheCount();
    if (!count)
        return "<p style='color:var(--text-dim);font-size:.85rem'>No tasks found. "
               "Add tasks in Vikunja and label them "
               "<strong style='color:var(--green)'>esp-botanic</strong>.</p>";

    String html;
    for (uint8_t i = 0; i < count; i++) {
        VikunjaTask t  = vikunjaCacheGet(i);
        String vikunjaTaskUrl = String("http://") + VIKUNJA_DIRECT_HOST + ":" + String(VIKUNJA_DIRECT_PORT) +
                                "/tasks/" + String(t.id);

        html += "<div class='tcard " + String(cardClass(t.state)) + "'>";
        html += "<div class='thead'>"
                "<span class='tname'>" + String(t.title) + "</span>"
                "<span class='tbadge " + String(badgeClass(t.state)) + "'>" +
                String(taskStateStr(t.state)) + "</span></div>";
        html += "<div class='tmeta'>"
                "<div class='tmeta-item'>Due<span>" + daysStr(t.daysUntilDue) + "</span></div>";
        if (t.dueDate[0])
            html += "<div class='tmeta-item'>Date<span>" + String(t.dueDate) + "</span></div>";
        if (t.repeatDays)
            html += "<div class='tmeta-item'>Repeat<span>Every " + String(t.repeatDays) + "d</span></div>";
        html += "<div class='tmeta-item'>Priority<span>" + String(priorityStr(t.priority)) + "</span></div>"
                "</div>";
        html += "<div class='tactions'>"
                "<button class='btn btn-done' onclick='markDone(" + String(t.id) + ")'>&#10003; Done</button>"
                "<a class='btn btn-ext' href='" + vikunjaTaskUrl + "' target='_blank'>Vikunja &#8599;</a>"
                "</div>";
        html += "</div>";
    } 
    return html;
}

// ═══════════════════════════════════════════════════════════════
//  HANDLERS
// ═══════════════════════════════════════════════════════════════

static void handleTasksPage(AsyncWebServerRequest* req) {
    if (req->url() != "/tasks" && req->url() != "/tasks/") {
        req->send(404);
        return;
    }

    String html = FPSTR(TASKS_HTML);

    String cards;

    cards += buildTaskCards();

    String directUrl = String("http://") + VIKUNJA_DIRECT_HOST + ":" + String(VIKUNJA_DIRECT_PORT);
    html.replace("%VIKUNJA_URL%",  directUrl);
    html.replace("%VIKUNJA_HOST%", directUrl);
    html.replace("%TASK_CARDS%",   cards);
    req->send(200, "text/html", html);
}


static void handleTaskDone(AsyncWebServerRequest* req) {
    if (!req->hasParam("id", true)) {
        req->send(400, "application/json", "{\"error\":\"id required\"}");
        return;
    }
    uint32_t id = req->getParam("id", true)->value().toInt();
    if (vikunjaMarkDone(id)) {
        vikunjaTaskPollReset();  // next loop() call will re-fetch
        req->send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        req->send(502, "application/json", "{\"error\":\"vikunja_api_failed\"}");
    }
}

static void handleTasksDebug(AsyncWebServerRequest* req) {
    StaticJsonDocument<2048> doc;

    doc["configuredHost"] = appCfg.vikunjaHost;
    doc["lastHost"] = g_vikunjaLastHost;
    doc["lastPort"] = g_vikunjaLastPort;
    doc["lastFetchMs"] = g_vikunjaLastFetchMs;
    doc["lastHttpCode"] = g_vikunjaLastHttpCode;
    doc["lastBodyLen"] = g_vikunjaLastBodyLen;
    doc["lastCount"] = g_vikunjaLastCount;
    doc["cacheCount"] = vikunjaCacheCount();
    doc["lastError"] = g_vikunjaLastError;
    doc["pollCallCount"] = vikunjaPollCallCount();
    doc["fetchAttemptCount"] = vikunjaFetchAttemptCount();


    JsonArray arr = doc.createNestedArray("tasks");
    uint8_t count = vikunjaCacheCount();

    for (uint8_t i = 0; i < count; i++) {
        VikunjaTask t = vikunjaCacheGet(i);
        JsonObject o = arr.createNestedObject();
        o["id"] = t.id;
        o["title"] = t.title;
        o["due"] = t.dueDate;
        o["days"] = t.daysUntilDue;
        o["state"] = taskStateStr(t.state);
        o["repeat"] = t.repeatDays;
        o["priority"] = priorityStr(t.priority);
    }

    String out;
    serializeJsonPretty(doc, out);
    req->send(200, "application/json", out);
}

static void handleTasksRefresh(AsyncWebServerRequest* req) {
    vikunjaTaskRequestRefresh();

    StaticJsonDocument<512> doc;
    doc["status"] = "queued";
    doc["message"] = "refresh requested; reload /tasks after a few seconds";
    doc["configuredHost"] = appCfg.vikunjaHost;
    doc["cacheCount"] = vikunjaCacheCount();
    doc["lastError"] = g_vikunjaLastError;
    doc["lastHttpCode"] = g_vikunjaLastHttpCode;
    doc["lastBodyLen"] = g_vikunjaLastBodyLen;
    doc["lastCount"] = g_vikunjaLastCount;

    String out;
    serializeJsonPretty(doc, out);
    req->send(202, "application/json", out);
}



// ═══════════════════════════════════════════════════════════════
//  REGISTER
// ═══════════════════════════════════════════════════════════════
void setupTasksHandler(AsyncWebServer& server) {
    server.on("/tasks/debug", HTTP_GET, handleTasksDebug);
    server.on("/tasks/refresh", HTTP_GET, handleTasksRefresh);
    server.on("/tasks/done",  HTTP_POST, handleTaskDone);
    server.on("/tasks",       HTTP_GET,  handleTasksPage);  // must be last
}