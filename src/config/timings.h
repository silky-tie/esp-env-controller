#pragma once
#include <stdint.h>

// ── Connectivity ──────────────────────────────────────
constexpr uint32_t WIFI_RECONNECT_INTERVAL_MS   = 10000;   // 10s between WiFi retries
constexpr uint32_t MQTT_RECONNECT_INTERVAL_MS   = 5000;    // 5s between MQTT retries
constexpr uint32_t WIFI_REBOOT_TIMEOUT_MS       = 600000;  // 10min no WiFi → reboot

// ── Sensor polling ────────────────────────────────────
constexpr uint32_t SENSOR_POLL_INTERVAL_MS      = 5000;    // How often to read sensors

// ── MQTT publishing ───────────────────────────────────
constexpr uint32_t MQTT_PUBLISH_INTERVAL_MS     = 120000;   // 2 min telemetry publish
constexpr uint32_t MQTT_RELAY_PUBLISH_INTERVAL_MS     = 20000;   // 20s relay state telemetry publish
constexpr uint32_t MQTT_RELAY_BACKGROUND_INTERVAL_MS = 300000;  // 5min when all off

// ── Health fault hysteresis ───────────────────────────
constexpr uint32_t TEMP_FAULT_HYSTERESIS_MS     = 10000;   // 10s out of range → fault
constexpr uint32_t HUMIDITY_FAULT_HYSTERESIS_MS = 10000;
constexpr uint32_t SOIL_FAULT_HYSTERESIS_MS     = 60000;   // 60s dry → fault

// ── Relay ─────────────────────────────────────────────
constexpr uint32_t RELAY_MAX_ON_MS              = 300000;  // 5min safety cutoff