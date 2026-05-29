#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config/appConfig.h"

// ── Task Manager ──────────────────────────────────────────────
//  Tracks task state, fires MQTT events on escalation,
//  publishes full status to TOPIC_TASKS (retained).
//
//  State machine per task:
//    PENDING  — not yet due
//    DUE      — within warnDaysBeforeDue window
//    OVERDUE  — past due date
//    CRITICAL — overdue by > intervalDays/2 (configurable)
//
//  Only automatic state escalations count as events.
//  Marking done always resets to PENDING.

enum class TaskState : uint8_t {
    PENDING  = 0,
    DUE      = 1,
    OVERDUE  = 2,
    CRITICAL = 3
};

struct TaskStatus {
    TaskState state;
    int32_t   daysUntilDue;   // negative = overdue
    bool      alertFired;     // prevents repeated event publishing per state
};

void taskManagerInit();
void taskManagerUpdate();        // call from loopNode() — rate-limited internally

void taskMarkDone(uint8_t taskIdx, uint32_t epochNow);  // marks task complete
void taskMarkDoneById(const char* id, uint32_t epochNow);

// Read current computed status (doesn't re-evaluate, uses last update)
TaskStatus taskGetStatus(uint8_t taskIdx);
TaskState  taskGetWorstState();   // for dashboard health summary

const char* taskStateStr(TaskState s);
const char* taskAlertStr(TaskAlert a);