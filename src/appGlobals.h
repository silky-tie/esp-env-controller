#pragma once
#include <PubSubClient.h>
#include <stdint.h>
#include "config/appConfig.h"

// ═══════════════════════════════════════════════════════════════
//  IDENTITY
// ═══════════════════════════════════════════════════════════════
extern const char* DEVICE_NAME;
extern const char* FW_VERSION;
extern const char* HARDWARE_NAME;

// ═══════════════════════════════════════════════════════════════
//  SENSOR SLOT  — one per physical sensor value
//  Fill via SensorRegistry; health rules point at these.
// ═══════════════════════════════════════════════════════════════
struct SensorSlot {
    char     name[16];          // e.g. "bme_temp"
    float       value;          // latest reading (NAN until first read)
    bool        ok;             // false if sensor failed validation
    uint32_t    lastReadMs;     // millis() of last successful read
    uint32_t    pollIntervalMs; // how often to call readFn
    // readFn signature: bool readFn(SensorSlot&)
    bool (*readFn)(SensorSlot&);
};

// ═══════════════════════════════════════════════════════════════
//  PERSISTENT FAULT  — hysteresis latch
// ═══════════════════════════════════════════════════════════════
struct PersistentFault {
    uint32_t    minDurationMs;  // how long condition must persist
    uint32_t    since;          // millis() when condition first appeared
    bool        active;         // latched fault
    const char* detail;         // "high" / "low" / "nan" etc.

    explicit PersistentFault(uint32_t ms) : minDurationMs(ms), since(0), active(false), detail(nullptr) {}
};

// ═══════════════════════════════════════════════════════════════
//  HEALTH RULE  — one per value-range check
// ═══════════════════════════════════════════════════════════════
struct HealthRule {
    const char*     name;
    SensorSlot*     slot;           // nullptr = rule always runs (no sensor gate)
    float*          value;          // usually &slot->value
    bool (*checkFn)(float);
    float           paramMin;
    float           paramMax;
    PersistentFault* fault;
    bool*           lastState;      // tracks previous ok/fault for edge detection
    int             faultEvent;
    int             recoverEvent;
};

// ═══════════════════════════════════════════════════════════════
//  STATE DESCRIPTOR  — for MQTT retained state publishing
// ═══════════════════════════════════════════════════════════════
struct StateDescriptor {
    const char* name;
    const char* topic;
    const char* (*getValue)();
};

// ═══════════════════════════════════════════════════════════════
//  SYSTEM / GREENHOUSE HEALTH ENUMS
// ═══════════════════════════════════════════════════════════════
enum GreenhouseHealth {
    GH_OK,
    GH_WARNING,
    GH_ERROR,
    GH_SYSTEM_ERROR   // WiFi/MQTT down
};

// ═══════════════════════════════════════════════════════════════
//  RELAY STATE
// ═══════════════════════════════════════════════════════════════
enum RelayMode {
    RELAY_OFF,
    RELAY_MANUAL_ON,    // triggered from web/MQTT
    RELAY_AUTO_ON       // (Phase 2: automation)
};

// ═══════════════════════════════════════════════════════════════
//  SHARED GLOBALS  (defined in main.cpp)
// ═══════════════════════════════════════════════════════════════
extern PubSubClient     mqttClient;
extern bool             mqttConnected;

// Rule arrays — defined in main.cpp, used by health + mqtt modules
extern SensorSlot**      sensorSlots;
extern size_t           sensorSlotCount;

extern HealthRule*       healthRules;
extern size_t           healthRuleCount;

extern StateDescriptor  states[];
extern size_t           statesCount;

// System state
extern GreenhouseHealth greenhouseHealth;
extern RelayMode        relayMode;
extern uint32_t         relayOnAt;     // millis() when relay last turned on

// Connectivity timing
extern unsigned long lastGoodWiFi;
extern unsigned long lastGoodMQTT;
extern unsigned long lastWiFiAttempt;
extern unsigned long lastMqttAttempt;

// Telemetry
// BME280
extern float t_airTemp;
extern float t_humidity;
extern float t_pressure;
// External DS18B20
extern float t_extTemp;
//light
extern float t_lux;
extern uint8_t t_luxLevel;
// Flow metre
extern float t_flowLPM;
extern float t_flowDailyLitres;

// Per-zone soil (index = zone number)
extern float t_soilMoisture[CFG_MAX_ZONES];   // zone-0 alias kept for backwards compat

// Thresholds — refs into appCfg (defined in nodeConfig.cpp)
extern float& MIN_TEMP;
extern float& MAX_TEMP;
extern float& MIN_HUM;
extern float& MAX_HUM;
extern float& MIN_SOIL;

// Debug
extern bool debugEnabled;

// ═══════════════════════════════════════════════════════════════
//  SHARED FUNCTION DECLARATIONS
// ═══════════════════════════════════════════════════════════════
void publishAllStates();
void mqttPublishState(const char* topic, const char* value);