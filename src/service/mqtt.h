#pragma once
#include "appGlobals.h"
#include "service/events.h"

// ── MQTT Service ──────────────────────────────────────────────

void setupMQTT();

// Publish telemetry on interval
void mqttPublishTelemetry();     // call from loop — rate-limited internally
void mqttPublishRelayStatus();
void mqttPublishFlow();
bool mqttPublishDue();

// Targeted publish helpers
void mqttPublishEvent(GHEventType evt, const char* detail = nullptr);
void mqttPublishState(const char* topic, const char* value);
void mqttPublishDaily(const char* topic, const char* value);
void mqttPublishTaskStatus();   // publishes full task state JSON, retained
void publishAllStates();

// Subscribe handlers (called on connect)
void onMqttConnected();

// PubSubClient callback — registered in setupMQTT()
void mqttCallback(char* topic, byte* payload, unsigned int length);

// ── Topic constants ───────────────────────────────────────────
#define TOPIC_ROOT              "home/greenhouse"
#define TOPIC_TELEMETRY         TOPIC_ROOT "/telemetry"
#define TOPIC_FLOW              TOPIC_ROOT "/flow"
#define TOPIC_EVENTS            TOPIC_ROOT "/events"
#define TOPIC_DAILY             TOPIC_ROOT "/daily"
#define TOPIC_STATE_HEALTH      TOPIC_ROOT "/state/health"
#define TOPIC_STATE_RELAY       TOPIC_ROOT "/state/relay"
#define TOPIC_CMD_RELAY         TOPIC_ROOT "/cmd/relay"     // subscribe: "ON" / "OFF"
#define TOPIC_CMD_WATER         TOPIC_ROOT "/cmd/water"     // subscribe JSON Schedule / home assistant
#define TOPIC_TASKS             TOPIC_ROOT "/tasks/status"
#define TOPIC_CMD_TASK_DONE     TOPIC_ROOT "/cmd/task/done"