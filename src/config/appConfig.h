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
constexpr size_t  CFG_DS18_ADDR_LEN = 8;    // 64-bit OneWire ROM address
constexpr uint8_t CFG_MAX_ZONES   = 4;    // expandable
constexpr uint8_t CFG_MAX_TASKS   = 8;

enum class ZoneRole : uint8_t {
    WATER = 0,
    MIST = 1,
    GENERIC  = 2
};

struct ZoneConfig {
    char    name[CFG_ZONE_NAME_LEN];  // e.g. "Raised Bed 1"
    ZoneRole role;

        // ── Relay ─────────────────────────────────────────
    bool    relayEnabled;
    uint8_t relayPin;
 
    // ── Soil moisture sensor ──────────────────────────
    bool    soilEnabled;
    uint8_t soilPin;
    int     soilAdcDry;     // ADC value in dry air   (calibrated)
    int     soilAdcWet;     // ADC value in water     (calibrated)
 
    // ── Zone-linked DS18B20 (soil temp etc.) ─────────────────────────
    bool    ds18Enabled;
    uint8_t ds18Addr[CFG_DS18_ADDR_LEN];
    char    ds18Label[CFG_ZONE_NAME_LEN];

    // ── Auto-watering ─────────────────────────────────────────
    bool     autoWaterEnabled;    // soil-triggered auto watering
    uint32_t waterDurationSec;    // duration per auto-trigger (seconds)
    uint32_t soakWindowMin;       // post-water cooldown before re-checking (minutes)
    float    minLuxToWater;       // skip if lux below this (0 = no check)
    float    minTempToWater;      // skip if temp below this (0 = no check)
};

// ── Task alert levels ─────────────────────────────────────────
enum class TaskAlert : uint8_t {
    ALERT_LOW    = 0,
    ALERT_MEDIUM = 1,
    ALERT_HIGH   = 2
};

// ── Task definition ───────────────────────────────────────────
struct TaskConfig {
    char      name[32];           // "Feed tomatoes"
    char      id[16];             // "feed_tomatoes" — used in MQTT/events
    uint16_t  intervalDays;       // repeat every N days
    uint32_t  lastDoneEpoch;      // unix timestamp of last completion (0 = never)
    uint8_t   warnDaysBeforeDue;  // start warning this many days early
    TaskAlert alertLevel;         // LOW / MEDIUM / HIGH
    bool      enabled;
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

    // ── Grafana link ───────────────────────────────────────────
    char grafanaUrl[128];

    // ── Thresholds ────────────────────────────────────────────
    float   minTempC;
    float   maxTempC;
    float   minHumidityPct;
    float   maxHumidityPct;
    float   minSoilMoisturePct;

    // ── Environment state handling ───────────────────────────────────
    float tempMax;
    float  tempNightMin;
    float  humidityMin;
    float  humidityMax;
    float mistTempLow;
    uint32_t mistBurstOnSec;
    uint32_t mistBurstCooldownMin;
    uint32_t mistDailyCapMin;
    uint16_t entryPauseMinutes;

    // ── External DS18B20 (outside air temp) ──────────
    bool     extTempEnabled;
    uint8_t  extTempAddr[CFG_DS18_ADDR_LEN];   // ROM address assigned in settings
    char     extTempLabel[CFG_ZONE_NAME_LEN];  // e.g. "Outside"

    // ── Watering zones ────────────────────────────────────────
    ZoneConfig zones[CFG_MAX_ZONES];
    uint8_t    zoneCount;

    // ── Auto-water safety cap ─────────────────────────────────────
    uint8_t  autoWaterMaxCount;       // max auto triggers per period
    uint8_t  autoWaterMaxPeriodHours; // rolling window length


    // ── Flow sensor ──────────
    bool flowEnabled;
    bool flowFaultsEnabled;
    uint8_t flowPin;
    float flowPulsesPerLitre;

    // ── Flags ─────────────────────────────────────────────────
    bool    configured;   // false = first boot, show setup portal

    //Display Settings
    bool sparkEnabled; //show sparkline graphs on display

    // ── Tasks ─────────────────────────────────────────────────
    TaskConfig tasks[CFG_MAX_TASKS];
    uint8_t    taskCount;
    char     vikunjaHost[64];      // e.g. "192.168.1.50:3456"
    uint32_t vikunjaProjectId;     // Vikunja project ID (number in URL)
};

// ── NVS interface ─────────────────────────────────────────────
void     cfgLoad   (AppConfig& cfg);   // load from NVS; fills defaults if missing
void     cfgSave   (const AppConfig& cfg);
void     cfgErase  ();                 // factory reset — clears NVS namespace
void     cfgDefaults(AppConfig& cfg);  // write firmware defaults into struct

// ── Global config instance (defined in appConfig.cpp) ─────────
extern AppConfig appCfg;