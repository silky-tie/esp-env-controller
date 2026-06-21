#include "taskManager.h"
#include <string.h>

// ── In-memory cache ───────────────────────────────────────────
static VikunjaTask s_cache[VIKUNJA_MAX_TASKS];
static uint8_t     s_count = 0;

static uint32_t s_pollCallCount = 0;
static uint32_t s_fetchAttemptCount = 0;


// Refresh state
static uint32_t s_lastPollMs = 0;
static bool     s_polledOnce = false;
static volatile bool s_refreshRequested = false;

constexpr uint32_t VIKUNJA_POLL_MS = 5 * 60 * 1000UL;
// For testing you can use:
// constexpr uint32_t VIKUNJA_POLL_MS = 20 * 1000UL;

void vikunjaCacheInit() {
    memset(s_cache, 0, sizeof(s_cache));
    s_count = 0;
}

void vikunjaCacheSet(const VikunjaTask* tasks, uint8_t count) {
    s_count = (count > VIKUNJA_MAX_TASKS) ? VIKUNJA_MAX_TASKS : count;
    memcpy(s_cache, tasks, s_count * sizeof(VikunjaTask));
}

uint8_t vikunjaCacheCount() {
    return s_count;
}

VikunjaTask vikunjaCacheGet(uint8_t idx) {
    if (idx >= s_count) return {};
    return s_cache[idx];
}

TaskState taskGetWorstState() {
    TaskState worst = TaskState::PENDING;
    for (uint8_t i = 0; i < s_count; i++) {
        if ((uint8_t)s_cache[i].state > (uint8_t)worst)
            worst = s_cache[i].state;
    }
    return worst;
}

const char* taskStateStr(TaskState s) {
    switch (s) {
        case TaskState::DUE:      return "due";
        case TaskState::OVERDUE:  return "overdue";
        case TaskState::CRITICAL: return "critical";
        default:                  return "pending";
    }
}

// ── Background poll ───────────────────────────────────────────
#include "vikunjaClient.h"

void vikunjaTaskPoll() {
    s_pollCallCount++;

    bool due = !s_polledOnce || (millis() - s_lastPollMs >= VIKUNJA_POLL_MS);

    if (!due && !s_refreshRequested) return;

    s_refreshRequested = false;
    s_lastPollMs = millis();
    s_polledOnce = true;

    s_fetchAttemptCount++;
    vikunjaFetchTasks();
}


void vikunjaTaskPollReset() {
    s_lastPollMs = 0;
    s_polledOnce = false;
    s_refreshRequested = true;
}

void vikunjaTaskRequestRefresh() {
    s_refreshRequested = true;
}

uint32_t vikunjaPollCallCount() {
    return s_pollCallCount;
}

uint32_t vikunjaFetchAttemptCount() {
    return s_fetchAttemptCount;
}
