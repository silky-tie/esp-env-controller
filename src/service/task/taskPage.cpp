#include "taskPage.h"
#include "config/appConfig.h"
#include "service/task/taskManager.h"
#include "service/mqtt.h"
#include "service/auth/auth.h"
#include <Arduino.h>
#include <time.h>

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
    --red:#f87171;--amber:#fbbf24;--blue:#60a5fa;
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
  .sub{font-size:.82rem;color:var(--text-dim);margin-bottom:2rem;}
  /* ── Task card ── */
  .tcard{background:var(--surface);border:1px solid var(--border);border-radius:var(--r);
         padding:1.1rem;margin-bottom:.75rem;transition:border-color .15s;}
  .tcard.state-due      {border-left:3px solid var(--amber);}
  .tcard.state-overdue  {border-left:3px solid var(--red);}
  .tcard.state-critical {border-left:3px solid var(--red);background:#1a1212;}
  .tcard.state-pending  {border-left:3px solid var(--border);}
  .thead{display:flex;align-items:flex-start;gap:.75rem;margin-bottom:.75rem;}
  .tname{flex:1;font-weight:600;font-size:.95rem;}
  .tbadge{font-family:var(--mono);font-size:.65rem;letter-spacing:.08em;
          padding:.2rem .6rem;border-radius:2px;text-transform:uppercase;white-space:nowrap;}
  .badge-pending  {background:#1a2a1a;color:var(--text-dim);}
  .badge-due      {background:#2a1e00;color:var(--amber);}
  .badge-overdue  {background:#2a0d0d;color:var(--red);}
  .badge-critical {background:#3a0d0d;color:var(--red);animation:pulse 1.5s infinite;}
  @keyframes pulse{0%,100%{opacity:1}50%{opacity:.6}}
  .tmeta{display:flex;gap:1.5rem;margin-bottom:.85rem;}
  .tmeta-item{font-size:.75rem;color:var(--text-dim);font-family:var(--mono);}
  .tmeta-item span{color:var(--text);display:block;margin-top:.1rem;}
  .tactions{display:flex;gap:.6rem;flex-wrap:wrap;}
  /* ── Buttons ── */
  .btn{font-family:var(--mono);font-size:.75rem;font-weight:600;letter-spacing:.08em;
       padding:.45rem .9rem;border-radius:var(--r);cursor:pointer;border:1px solid;transition:background .15s;}
  .btn-done{background:var(--green-dim);color:var(--green);border-color:var(--green-dim);}
  .btn-done:hover{background:#1e4d2e;}
  .btn-edit{background:transparent;color:var(--text-dim);border-color:var(--border);}
  .btn-edit:hover{border-color:var(--green-dim);color:var(--green);}
  .btn-del{background:transparent;color:var(--red);border-color:#3a2020;}
  .btn-del:hover{background:#2a1010;}
  .btn-add{width:100%;background:transparent;border:1px dashed var(--border);
           color:var(--text-dim);padding:.7rem;border-radius:var(--r);
           font-family:var(--mono);font-size:.78rem;cursor:pointer;
           transition:border-color .15s,color .15s;margin-top:.5rem;}
  .btn-add:hover{border-color:var(--green-dim);color:var(--green);}
  /* ── Edit modal ── */
  .modal-bg{display:none;position:fixed;inset:0;background:rgba(0,0,0,.7);z-index:10;
            align-items:center;justify-content:center;}
  .modal-bg.open{display:flex;}
  .modal{background:var(--surface);border:1px solid var(--border);border-radius:var(--r);
         padding:1.5rem;width:min(480px,95vw);max-height:90vh;overflow-y:auto;}
  .modal h3{font-size:.85rem;font-family:var(--mono);color:var(--text-dim);
            text-transform:uppercase;letter-spacing:.1em;margin-bottom:1.2rem;}
  .field{margin-bottom:1rem;}
  label{display:block;font-size:.72rem;font-family:var(--mono);letter-spacing:.08em;
        color:var(--text-dim);margin-bottom:.4rem;text-transform:uppercase;}
  input[type=text],input[type=number],select{
    width:100%;background:var(--surface2);border:1px solid var(--border);
    color:var(--text);padding:.6rem .8rem;border-radius:var(--r);
    font-size:.9rem;font-family:inherit;outline:none;}
  input:focus,select:focus{border-color:var(--green-dim);}
  select option{background:var(--surface2);}
  .modal-btns{display:flex;gap:.6rem;margin-top:1.2rem;}
  .btn-save{flex:1;background:var(--green-dim);color:var(--green);border-color:var(--green-dim);
            padding:.65rem;border-radius:var(--r);font-family:var(--mono);
            font-size:.82rem;font-weight:600;cursor:pointer;border:1px solid;}
  .btn-cancel{background:transparent;color:var(--text-dim);border:1px solid var(--border);
              padding:.65rem 1rem;border-radius:var(--r);font-family:var(--mono);
              font-size:.82rem;cursor:pointer;}
  /* ── Feedback ── */
  .toast{position:fixed;bottom:1.5rem;left:50%;transform:translateX(-50%);
         background:#14391f;border:1px solid var(--green-dim);color:var(--green);
         font-family:var(--mono);font-size:.8rem;padding:.6rem 1.2rem;
         border-radius:var(--r);display:none;z-index:20;}
</style>
</head>
<body>
<header>
  <h1>&#9650; ESP-BOTANIC</h1>
  <a class="back" href="/">&#8592; Dashboard</a>
</header>
<div class="page">
  <h2>Task Manager</h2>
  <p class="sub">Track recurring maintenance tasks. Marking done saves to device memory.</p>

  <div id="task-list">%TASK_CARDS%</div>

  <button class="btn-add" onclick="openAdd()">&#43; Add task</button>
</div>

<!-- ── Edit / Add modal ── -->
<div class="modal-bg" id="modal">
  <div class="modal">
    <h3 id="modal-title">Edit Task</h3>
    <input type="hidden" id="edit-idx" value="-1">
    <div class="field"><label>Task name</label>
      <input type="text" id="edit-name" maxlength="31" placeholder="e.g. Feed tomatoes"></div>
    <div class="field"><label>ID (no spaces)</label>
      <input type="text" id="edit-id" maxlength="15" placeholder="e.g. feed_tomatoes"></div>
    <div class="field"><label>Repeat every (days)</label>
      <input type="number" id="edit-interval" min="1" max="365" value="7"></div>
    <div class="field"><label>Warn (days before due)</label>
      <input type="number" id="edit-warn" min="0" max="30" value="1"></div>
    <div class="field"><label>Alert level</label>
      <select id="edit-alert">
        <option value="0">Low</option>
        <option value="1">Medium</option>
        <option value="2">High</option>
      </select>
    </div>
    <div class="modal-btns">
      <button class="btn-cancel" onclick="closeModal()">Cancel</button>
      <button class="btn-save" onclick="saveTask()">Save Task</button>
    </div>
  </div>
</div>

<div class="toast" id="toast"></div>

<script>
function showToast(msg, ms=2500) {
  const t = document.getElementById('toast');
  t.textContent = msg;
  t.style.display = 'block';
  setTimeout(() => t.style.display = 'none', ms);
}

function markDone(idx) {
  fetch('/tasks/done', {method:'POST',
        headers:{'Content-Type':'application/x-www-form-urlencoded'},
        body:'idx=' + idx})
    .then(r => r.text())
    .then(() => { showToast('✓ Marked done'); setTimeout(() => location.reload(), 800); })
    .catch(() => showToast('Error'));
}

function deleteTask(idx) {
  if (!confirm('Delete this task?')) return;
  fetch('/tasks/delete', {method:'POST',
        headers:{'Content-Type':'application/x-www-form-urlencoded'},
        body:'idx=' + idx})
    .then(() => location.reload());
}

function openEdit(idx, name, id, interval, warn, alert) {
  document.getElementById('modal-title').textContent = 'Edit Task';
  document.getElementById('edit-idx').value      = idx;
  document.getElementById('edit-name').value     = name;
  document.getElementById('edit-id').value       = id;
  document.getElementById('edit-interval').value = interval;
  document.getElementById('edit-warn').value     = warn;
  document.getElementById('edit-alert').value    = alert;
  document.getElementById('modal').classList.add('open');
}

function openAdd() {
  document.getElementById('modal-title').textContent = 'Add Task';
  document.getElementById('edit-idx').value      = -1;
  document.getElementById('edit-name').value     = '';
  document.getElementById('edit-id').value       = '';
  document.getElementById('edit-interval').value = 7;
  document.getElementById('edit-warn').value     = 1;
  document.getElementById('edit-alert').value    = 0;
  document.getElementById('modal').classList.add('open');
}

function closeModal() {
  document.getElementById('modal').classList.remove('open');
}

function saveTask() {
  const idx      = document.getElementById('edit-idx').value;
  const name     = document.getElementById('edit-name').value.trim();
  const id       = document.getElementById('edit-id').value.trim().replace(/\s+/g,'_');
  const interval = document.getElementById('edit-interval').value;
  const warn     = document.getElementById('edit-warn').value;
  const alert    = document.getElementById('edit-alert').value;

  if (!name || !id) { showToast('Name and ID required'); return; }

  const body = `idx=${idx}&name=${encodeURIComponent(name)}&id=${encodeURIComponent(id)}`
             + `&interval=${interval}&warn=${warn}&alert=${alert}`;

  fetch('/tasks/save', {method:'POST',
        headers:{'Content-Type':'application/x-www-form-urlencoded'}, body})
    .then(r => r.text())
    .then(() => { closeModal(); setTimeout(() => location.reload(), 300); })
    .catch(() => showToast('Save failed'));
}

// Close modal on backdrop click
document.getElementById('modal').addEventListener('click', function(e) {
  if (e.target === this) closeModal();
});
</script>
</body>
</html>
)html";

// ═══════════════════════════════════════════════════════════════
//  HELPERS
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

static String daysStr(int32_t days) {
    if (days < 0)  return String(-days) + "d overdue";
    if (days == 0) return "due today";
    return "in " + String(days) + "d";
}

static String lastDoneStr(uint32_t epoch) {
    if (epoch == 0) return "Never";
    time_t t = (time_t)epoch;
    struct tm* tm = localtime(&t);
    char buf[16];
    strftime(buf, sizeof(buf), "%d %b %Y", tm);
    return String(buf);
}

static String buildTaskCards() {
    // Sort indices by state severity (worst first), then by days until due
    uint8_t order[CFG_MAX_TASKS];
    uint8_t count = 0;
    for (uint8_t i = 0; i < appCfg.taskCount && i < CFG_MAX_TASKS; i++) {
        if (appCfg.tasks[i].enabled) order[count++] = i;
    }
    // Bubble sort by state desc, then daysUntilDue asc
    for (uint8_t a = 0; a < count; a++) {
        for (uint8_t b = a + 1; b < count; b++) {
            TaskStatus sa = taskGetStatus(order[a]);
            TaskStatus sb = taskGetStatus(order[b]);
            bool swap = ((uint8_t)sb.state > (uint8_t)sa.state) ||
                        ((uint8_t)sb.state == (uint8_t)sa.state &&
                         sb.daysUntilDue < sa.daysUntilDue);
            if (swap) { uint8_t tmp = order[a]; order[a] = order[b]; order[b] = tmp; }
        }
    }

    String html;
    for (uint8_t n = 0; n < count; n++) {
        uint8_t i = order[n];
        const TaskConfig& t  = appCfg.tasks[i];
        TaskStatus        st = taskGetStatus(i);
        String            zi = String(i);

        html += "<div class='tcard " + String(cardClass(st.state)) + "'>";
        html += "<div class='thead'>"
                "<span class='tname'>" + String(t.name) + "</span>"
                "<span class='tbadge " + String(badgeClass(st.state)) + "'>" +
                String(taskStateStr(st.state)) + "</span></div>";
        html += "<div class='tmeta'>"
                "<div class='tmeta-item'>Schedule<span>Every " + String(t.intervalDays) + " days</span></div>"
                "<div class='tmeta-item'>Due<span>" + daysStr(st.daysUntilDue) + "</span></div>"
                "<div class='tmeta-item'>Last done<span>" + lastDoneStr(t.lastDoneEpoch) + "</span></div>"
                "<div class='tmeta-item'>Alert<span>" + String(taskAlertStr(t.alertLevel)) + "</span></div>"
                "</div>";
        html += "<div class='tactions'>"
                "<button class='btn btn-done' onclick='markDone(" + zi + ")'>&#10003; Done</button>"
                "<button class='btn btn-edit' onclick=\"openEdit(" + zi + ",'" +
                String(t.name) + "','" + String(t.id) + "'," +
                String(t.intervalDays) + "," + String(t.warnDaysBeforeDue) + "," +
                String((uint8_t)t.alertLevel) + ")\">Edit</button>"
                "<button class='btn btn-del' onclick='deleteTask(" + zi + ")'>Delete</button>"
                "</div>";
        html += "</div>"; // tcard
    }

    if (!count) html = "<p style='color:var(--text-dim);font-size:.85rem'>No tasks configured. Add one below.</p>";
    return html;
}

// ═══════════════════════════════════════════════════════════════
//  HANDLERS
// ═══════════════════════════════════════════════════════════════
static void handleTasksPage(AsyncWebServerRequest* req) {
    if (!requireTaskAccess(req)) return;

    String html = FPSTR(TASKS_HTML);
    html.replace("%TASK_CARDS%", buildTaskCards());
    req->send(200, "text/html", html);
}

static void handleTaskDone(AsyncWebServerRequest* req) {
    if (!requireTaskAccess(req)) return;

    if (!req->hasParam("idx", true)) { req->send(400); return; }
    uint8_t idx = req->getParam("idx", true)->value().toInt();
    taskMarkDone(idx, 0);
    req->send(200, "text/plain", "done");
}

static void handleTaskSave(AsyncWebServerRequest* req) {
    if (!requireTaskAccess(req)) return;

    auto getP = [&](const char* k) -> String {
        return req->hasParam(k, true) ? req->getParam(k, true)->value() : String("");
    };

    int idx = getP("idx").toInt();

    // Determine slot
    uint8_t slot;
    if (idx < 0) {
        // New task
        if (appCfg.taskCount >= CFG_MAX_TASKS) { req->send(400, "text/plain", "max tasks"); return; }
        slot = appCfg.taskCount++;
        appCfg.tasks[slot].lastDoneEpoch = 0;
    } else {
        slot = (uint8_t)idx;
        if (slot >= CFG_MAX_TASKS) { req->send(400); return; }
    }

    String name = getP("name"); name.trim();
    String id   = getP("id");   id.trim();

    strlcpy(appCfg.tasks[slot].name, name.c_str(), sizeof(appCfg.tasks[slot].name));
    strlcpy(appCfg.tasks[slot].id,   id.c_str(),   sizeof(appCfg.tasks[slot].id));
    appCfg.tasks[slot].intervalDays      = (uint16_t)getP("interval").toInt();
    appCfg.tasks[slot].warnDaysBeforeDue = (uint8_t)getP("warn").toInt();
    appCfg.tasks[slot].alertLevel        = (TaskAlert)getP("alert").toInt();
    appCfg.tasks[slot].enabled           = true;

    cfgSave(appCfg);
    mqttPublishTaskStatus();
    req->send(200, "text/plain", "saved");
}

static void handleTaskDelete(AsyncWebServerRequest* req) {
    if (!requireTaskAccess(req)) return;

    if (!req->hasParam("idx", true)) { req->send(400); return; }
    uint8_t idx = req->getParam("idx", true)->value().toInt();
    if (idx >= CFG_MAX_TASKS || idx >= appCfg.taskCount) { req->send(400); return; }

    // Shift remaining tasks down
    for (uint8_t i = idx; i < appCfg.taskCount - 1; i++)
        appCfg.tasks[i] = appCfg.tasks[i + 1];
    appCfg.taskCount--;
    appCfg.tasks[appCfg.taskCount].enabled = false;

    cfgSave(appCfg);
    mqttPublishTaskStatus();
    req->send(200, "text/plain", "deleted");
}

// ═══════════════════════════════════════════════════════════════
//  REGISTER
// ═══════════════════════════════════════════════════════════════
void setupTasksHandler(AsyncWebServer& server) {
    server.on("/tasks",        HTTP_GET,  handleTasksPage);
    server.on("/tasks/done",   HTTP_POST, handleTaskDone);
    server.on("/tasks/save",   HTTP_POST, handleTaskSave);
    server.on("/tasks/delete", HTTP_POST, handleTaskDelete);
}