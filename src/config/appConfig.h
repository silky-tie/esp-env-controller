#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ═══════════════════════════════════════════════════════════════
//  AppConfig  — everything that persists across reboots in NVS.
//
//  All runtime-configurable settings live here.
//  Firmware defaults are defined in appConfig.cpp.
// ═══════════════════════════════════════════════════════════════

// Field size constants — also used by portal input validation
constexpr size_t CFG_SSID_LEN     = 33;   // 32 + null
constexpr size_t CFG_PASSWORD_LEN = 65;   // 64 + null
constexpr size_t CFG_HOSTNAME_LEN = 33;
constexpr size_t CFG_MQTT_HOST_LEN = 65;
constexpr size_t CFG_ZONE_NAME_LEN = 24;
constexpr uint8_t CFG_MAX_ZONES   = 4;    // expandable

struct ZoneConfig {
    char    name[CFG_ZONE_NAME_LEN];  // e.g. "Raised Bed 1"
    bool    enabled;
    uint8_t relayPin;                 // physical pin — set in firmware, not portal
};

struct AppConfig {
    // ── Network ───────────────────────────────────────────────
    char    wifiSSID    [CFG_SSID_LEN];
    char    wifiPassword[CFG_PASSWORD_LEN];
    char    hostname    [CFG_HOSTNAME_LEN];

    // ── MQTT ──────────────────────────────────────────────────
    char    mqttHost[CFG_MQTT_HOST_LEN];
    uint16_t mqttPort;
    bool    mqttEnabled;

    // ── Thresholds ────────────────────────────────────────────
    float   minTempC;
    float   maxTempC;
    float   minHumidityPct;
    float   maxHumidityPct;
    float   minSoilMoisturePct;

    // ── Watering zones ────────────────────────────────────────
    ZoneConfig zones[CFG_MAX_ZONES];
    uint8_t    zoneCount;

    // ── Flags ─────────────────────────────────────────────────
    bool    configured;   // false = first boot, show setup portal
};

// ── NVS interface ─────────────────────────────────────────────
void     cfgLoad   (AppConfig& cfg);   // load from NVS; fills defaults if missing
void     cfgSave   (const AppConfig& cfg);
void     cfgErase  ();                 // factory reset — clears NVS namespace
void     cfgDefaults(AppConfig& cfg);  // write firmware defaults into struct

// ── Global config instance (defined in appConfig.cpp) ─────────
extern AppConfig appCfg;