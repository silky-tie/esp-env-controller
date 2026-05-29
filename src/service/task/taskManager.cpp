#include "taskManager.h"
#include "config/appConfig.h"
#include "service/mqtt.h"
#include "service/events.h"
#include <Arduino.h>
#include <time.h>
#include <string.h>
#include <ArduinoJson.h>

// ── State storage ─────────────────────────────────────────────
static TaskStatus s_status[CFG_MAX_TASKS] = {};
static uint32_t   s_lastUpdateMs = 0;
constexpr uint32_t UPDATE_INTERVAL_MS = 60000;  // re-evaluate every minute

// ── Helpers ───────────────────────────────────────────────────
static uint32_t epochNow() {
    time_t now;
    time(&now);
    return (uint32_t)now;
}

static int32_t daysUntilDue(const TaskConfig& t, uint32_t now) {
    if (t.lastDoneEpoch == 0) {
        // Never done — treat as immediately overdue
        return -(int32_t)t.intervalDays;
    }
    uint32_t dueEpoch = t.lastDoneEpoch + (uint32_t)t.intervalDays * 86400UL;
    int32_t  diff     = (int32_t)((int64_t)dueEpoch - (int64_t)now);
    return diff / 86400;  // positive = days until due, negative = days overdue
}

static TaskState computeState(const TaskConfig& t, int32_t days) {
    if (days <= -(int32_t)(t.intervalDays / 2))  return TaskState::CRITICAL;
    if (days < 0)                                  return TaskState::OVERDUE;
    if (days <= (int32_t)t.warnDaysBeforeDue)      return TaskState::DUE;
    return TaskState::PENDING;
}

// ── MQTT full status publish ───────────────────────────────────
void mqttPublishTaskStatus() {
    if (!mqttClient.connected()) return;

    StaticJsonDocument<512> doc;
    JsonArray arr = doc.createNestedArray("tasks");

    for (uint8_t i = 0; i < appCfg.taskCount && i < CFG_MAX_TASKS; i++) {
        const TaskConfig& t  = appCfg.tasks[i];
        const TaskStatus& st = s_status[i];
        if (!t.enabled) continue;

        JsonObject obj = arr.createNestedObject();
        obj["id"]           = t.id;
        obj["name"]         = t.name;
        obj["state"]        = taskStateStr(st.state);
        obj["days_until"]   = st.daysUntilDue;
        obj["alert"]        = taskAlertStr(t.alertLevel);
        obj["interval_d"]   = t.intervalDays;
        obj["last_done"]    = t.lastDoneEpoch;
    }

    char buf[512];
    serializeJson(doc, buf, sizeof(buf));
    mqttClient.publish(TOPIC_TASKS, buf, true);  // retained
}

// ── Init ──────────────────────────────────────────────────────
void taskManagerInit() {
    memset(s_status, 0, sizeof(s_status));
    // Force immediate evaluation on first loop
    s_lastUpdateMs = 0;
}

// ── Update ────────────────────────────────────────────────────
void taskManagerUpdate() {
    uint32_t now = millis();
    if (now - s_lastUpdateMs < UPDATE_INTERVAL_MS) return;
    s_lastUpdateMs = now;

    uint32_t epoch   = epochNow();
    bool     changed = false;

    for (uint8_t i = 0; i < appCfg.taskCount && i < CFG_MAX_TASKS; i++) {
        const TaskConfig& t  = appCfg.tasks[i];
        TaskStatus&       st = s_status[i];

        if (!t.enabled) continue;

        int32_t   days     = daysUntilDue(t, epoch);
        TaskState newState = computeState(t, days);

        st.daysUntilDue = days;

        // Fire event on state escalation (not on de-escalation after done)
        if (newState != st.state) {
            bool escalating = (uint8_t)newState > (uint8_t)st.state;
            if (escalating && !st.alertFired) {
                GHEventType evt = EVT_UNKNOWN;
                switch (newState) {
                    case TaskState::DUE:      evt = EVT_TASK_DUE;      break;
                    case TaskState::OVERDUE:  evt = EVT_TASK_OVERDUE;  break;
                    case TaskState::CRITICAL: evt = EVT_TASK_CRITICAL; break;
                    default: break;
                }
                if (evt != EVT_UNKNOWN) {
                    mqttPublishEvent(evt, t.id);
                    st.alertFired = true;
                }
            }
            st.state = newState;
            changed  = true;
        }
    }

    if (changed) mqttPublishTaskStatus();
}

// ── Mark done ─────────────────────────────────────────────────
void taskMarkDone(uint8_t idx, uint32_t epoch) {
    if (idx >= CFG_MAX_TASKS || idx >= appCfg.taskCount) return;

    appCfg.tasks[idx].lastDoneEpoch = epoch ? epoch : epochNow();
    s_status[idx].state      = TaskState::PENDING;
    s_status[idx].alertFired = false;
    s_status[idx].daysUntilDue = (int32_t)appCfg.tasks[idx].intervalDays;

    cfgSave(appCfg);
    mqttPublishEvent(EVT_TASK_DONE, appCfg.tasks[idx].id);
    mqttPublishTaskStatus();

    Serial.printf("[Task] Done: %s\n", appCfg.tasks[idx].name);
}

void taskMarkDoneById(const char* id, uint32_t epoch) {
    for (uint8_t i = 0; i < appCfg.taskCount && i < CFG_MAX_TASKS; i++) {
        if (strcmp(appCfg.tasks[i].id, id) == 0) {
            taskMarkDone(i, epoch);
            return;
        }
    }
    Serial.printf("[Task] markDoneById: id '%s' not found\n", id);
}

// ── Status read ───────────────────────────────────────────────
TaskStatus taskGetStatus(uint8_t idx) {
    if (idx >= CFG_MAX_TASKS) return { TaskState::PENDING, 0, false };
    return s_status[idx];
}

TaskState taskGetWorstState() {
    TaskState worst = TaskState::PENDING;
    for (uint8_t i = 0; i < appCfg.taskCount && i < CFG_MAX_TASKS; i++) {
        if (!appCfg.tasks[i].enabled) continue;
        if ((uint8_t)s_status[i].state > (uint8_t)worst)
            worst = s_status[i].state;
    }
    return worst;
}

// ── String helpers ────────────────────────────────────────────
const char* taskStateStr(TaskState s) {
    switch (s) {
        case TaskState::PENDING:  return "pending";
        case TaskState::DUE:      return "due";
        case TaskState::OVERDUE:  return "overdue";
        case TaskState::CRITICAL: return "critical";
        default:                  return "unknown";
    }
}

const char* taskAlertStr(TaskAlert a) {
    switch (a) {
        case TaskAlert::ALERT_LOW:    return "low";
        case TaskAlert::ALERT_MEDIUM: return "medium";
        case TaskAlert::ALERT_HIGH:   return "high";
        default:                return "low";
    }
}