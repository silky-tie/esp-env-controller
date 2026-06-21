#pragma once
#include <stdint.h>
#include <stdbool.h>

#define VIKUNJA_MAX_TASKS 16
#define VIKUNJA_TITLE_LEN 48
#define VIKUNJA_DATE_LEN  16   // "DD Mon YYYY\0"

enum class TaskState : uint8_t {
    PENDING  = 0,
    DUE      = 1,
    OVERDUE  = 2,
    CRITICAL = 3
};

struct VikunjaTask {
    uint32_t  id;
    char      title[VIKUNJA_TITLE_LEN];
    char      dueDate[VIKUNJA_DATE_LEN];  // "21 Jun 2026", "" if none
    int32_t   daysUntilDue;               // INT32_MAX = no due date
    uint16_t  repeatDays;                 // 0 = no repeat
    TaskState state;
    uint8_t   priority;                   // 0–5 from Vikunja
    bool      done;
};

// ── Cache API ─────────────────────────────────────────────────
void        vikunjaCacheInit();
void        vikunjaCacheSet(const VikunjaTask* tasks, uint8_t count);
uint8_t     vikunjaCacheCount();
VikunjaTask vikunjaCacheGet(uint8_t idx);
TaskState   taskGetWorstState();  // for dashboard health summary card

// ── String helpers ────────────────────────────────────────────
const char* taskStateStr(TaskState s);

// ── Background poll — call from loopNode() ────────────────────
// Fetches Vikunja on interval so handlers never block the server
void vikunjaTaskPoll();
void vikunjaTaskRequestRefresh();
void vikunjaTaskPollReset();  // force refresh on next poll call

uint32_t vikunjaPollCallCount();
uint32_t vikunjaFetchAttemptCount();