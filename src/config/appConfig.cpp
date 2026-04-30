#include "appConfig.h"
#include "pins.h"
#include <Preferences.h>
#include <Arduino.h>

// ── NVS namespace ─────────────────────────────────────────────
//  One namespace per logical group keeps key length short.
//  Preferences keys are max 15 chars.
static const char* NVS_NS = "gg_cfg";   // GreenGuard config

// ── Global instance ───────────────────────────────────────────
AppConfig appCfg;

// ── Defaults ─────────────────────────────────────────────────
void cfgDefaults(AppConfig& cfg) {
    // Network
    strlcpy(cfg.wifiSSID,     "",               sizeof(cfg.wifiSSID));
    strlcpy(cfg.wifiPassword, "",               sizeof(cfg.wifiPassword));
    strlcpy(cfg.hostname,     "ESP-botanic",     sizeof(cfg.hostname));

    // MQTT
    strlcpy(cfg.mqttHost, "192.168.1.67",      sizeof(cfg.mqttHost));
    cfg.mqttPort    = 1883;
    cfg.mqttEnabled = true;

    // Thresholds — sensible defaults for a temperate greenhouse
    cfg.minTempC           = 10.0f;
    cfg.maxTempC           = 35.0f;
    cfg.minHumidityPct     = 40.0f;
    cfg.maxHumidityPct     = 90.0f;
    cfg.minSoilMoisturePct = 20.0f;

    // Zones — one default zone, pin from pins.h
    cfg.zoneCount = 1;
    strlcpy(cfg.zones[0].name, "Zone 1", sizeof(cfg.zones[0].name));
    cfg.zones[0].enabled  = true;
    cfg.zones[0].relayPin = PIN_RELAY_WATER;

    // Remaining zones blank
    for (uint8_t i = 1; i < CFG_MAX_ZONES; i++) {
        strlcpy(cfg.zones[i].name, "", sizeof(cfg.zones[i].name));
        cfg.zones[i].enabled  = false;
        cfg.zones[i].relayPin = 0;
    }

    cfg.configured = false;
}

// ── Load ──────────────────────────────────────────────────────
void cfgLoad(AppConfig& cfg) {
    cfgDefaults(cfg);   // start from defaults so missing keys get a value

    Preferences prefs;
    if (!prefs.begin(NVS_NS, true)) {   // true = read-only
        Serial.println("[NVS] namespace not found — using defaults");
        return;
    }

    // Network
    prefs.getString("wifi_ssid",     cfg.wifiSSID,     sizeof(cfg.wifiSSID));
    prefs.getString("wifi_pass",     cfg.wifiPassword, sizeof(cfg.wifiPassword));
    prefs.getString("hostname",      cfg.hostname,     sizeof(cfg.hostname));

    // MQTT
    prefs.getString("mqtt_host",     cfg.mqttHost,     sizeof(cfg.mqttHost));
    cfg.mqttPort    = prefs.getUShort("mqtt_port",    cfg.mqttPort);
    cfg.mqttEnabled = prefs.getBool  ("mqtt_en",      cfg.mqttEnabled);

    // Thresholds
    cfg.minTempC           = prefs.getFloat("min_temp",  cfg.minTempC);
    cfg.maxTempC           = prefs.getFloat("max_temp",  cfg.maxTempC);
    cfg.minHumidityPct     = prefs.getFloat("min_hum",   cfg.minHumidityPct);
    cfg.maxHumidityPct     = prefs.getFloat("max_hum",   cfg.maxHumidityPct);
    cfg.minSoilMoisturePct = prefs.getFloat("min_soil",  cfg.minSoilMoisturePct);

    // Zones
    cfg.zoneCount = prefs.getUChar("zone_count", cfg.zoneCount);
    cfg.zoneCount = min(cfg.zoneCount, (uint8_t)CFG_MAX_ZONES);

    for (uint8_t i = 0; i < cfg.zoneCount; i++) {
        char key[16];
        snprintf(key, sizeof(key), "z%d_name", i);
        prefs.getString(key, cfg.zones[i].name, sizeof(cfg.zones[i].name));
        snprintf(key, sizeof(key), "z%d_en", i);
        cfg.zones[i].enabled = prefs.getBool(key, cfg.zones[i].enabled);
        // relayPin is firmware-defined, not stored (would be dangerous to allow)
    }

    cfg.configured = prefs.getBool("configured", false);

    prefs.end();
    Serial.println("[NVS] config loaded");
}

// ── Save ──────────────────────────────────────────────────────
void cfgSave(const AppConfig& cfg) {
    Preferences prefs;
    if (!prefs.begin(NVS_NS, false)) {  // false = read-write
        Serial.println("[NVS] ERROR: could not open namespace for write");
        return;
    }

    prefs.putString("wifi_ssid",  cfg.wifiSSID);
    prefs.putString("wifi_pass",  cfg.wifiPassword);
    prefs.putString("hostname",   cfg.hostname);

    prefs.putString ("mqtt_host", cfg.mqttHost);
    prefs.putUShort ("mqtt_port", cfg.mqttPort);
    prefs.putBool   ("mqtt_en",   cfg.mqttEnabled);

    prefs.putFloat("min_temp",  cfg.minTempC);
    prefs.putFloat("max_temp",  cfg.maxTempC);
    prefs.putFloat("min_hum",   cfg.minHumidityPct);
    prefs.putFloat("max_hum",   cfg.maxHumidityPct);
    prefs.putFloat("min_soil",  cfg.minSoilMoisturePct);

    prefs.putUChar("zone_count", cfg.zoneCount);
    for (uint8_t i = 0; i < cfg.zoneCount; i++) {
        char key[16];
        snprintf(key, sizeof(key), "z%d_name", i);
        prefs.putString(key, cfg.zones[i].name);
        snprintf(key, sizeof(key), "z%d_en", i);
        prefs.putBool(key, cfg.zones[i].enabled);
    }

    prefs.putBool("configured", cfg.configured);

    prefs.end();
    Serial.println("[NVS] config saved");
}

// ── Erase ─────────────────────────────────────────────────────
void cfgErase() {
    Preferences prefs;
    prefs.begin(NVS_NS, false);
    prefs.clear();
    prefs.end();
    Serial.println("[NVS] config erased — factory reset");
}