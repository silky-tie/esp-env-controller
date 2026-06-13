#include "appConfig.h"
#include "pins.h"
#include <Preferences.h>
#include <Arduino.h>
#include <string.h>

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

    //Grafana
    strlcpy(cfg.grafanaUrl, "http://", sizeof(cfg.grafanaUrl));

    //Display settings
    cfg.sparkEnabled = true; //show sparkline graphs on display

    // Thresholds — sensible defaults for a temperate greenhouse
    cfg.minTempC           = 5.0f;
    cfg.maxTempC           = 35.0f;
    cfg.minHumidityPct     = 40.0f;
    cfg.maxHumidityPct     = 90.0f;
    cfg.minSoilMoisturePct = 20.0f;

    // Environment state handling
    cfg.tempMax              = 28.0f;
    cfg.tempNightMin         = 5.0f;
    cfg.humidityMin          = 45.0f;
    cfg.humidityMax          = 80.0f;
    cfg.mistTempLow          = 18.0f;
    cfg.mistBurstOnSec       = 20;
    cfg.mistBurstCooldownMin = 3;
    cfg.mistDailyCapMin      = 60;
    cfg.entryPauseMinutes    = 15;

    // External DS18B20
    cfg.extTempEnabled = false;
    memset(cfg.extTempAddr, 0, sizeof(cfg.extTempAddr));
    strlcpy(cfg.extTempLabel, "Outside", sizeof(cfg.extTempLabel));

        // Zone 0 default
    cfg.zoneCount = 1;
    strlcpy(cfg.zones[0].name, "Zone 1", sizeof(cfg.zones[0].name));
    cfg.zones[0].relayEnabled = true;
    cfg.zones[0].relayPin     = PIN_RELAY_WATER;
    cfg.zones[0].soilEnabled  = false;
    cfg.zones[0].soilPin      = PIN_SOIL_MOISTURE;
    cfg.zones[0].soilAdcDry   = 2800;
    cfg.zones[0].soilAdcWet   = 1200;
    cfg.zones[0].ds18Enabled  = false;
    memset(cfg.zones[0].ds18Addr, 0, sizeof(cfg.zones[0].ds18Addr));
    strlcpy(cfg.zones[0].ds18Label, "", sizeof(cfg.zones[0].ds18Label));
    cfg.zones[0].autoWaterEnabled  = false;
    cfg.zones[0].waterDurationSec  = 120;
    cfg.zones[0].soakWindowMin     = 15;
    cfg.zones[0].minLuxToWater     = 500.0f;
    cfg.zones[0].minTempToWater    = 12.0f;
 
    for (uint8_t i = 1; i < CFG_MAX_ZONES; i++) {
        strlcpy(cfg.zones[i].name, "", sizeof(cfg.zones[i].name));
        cfg.zones[i].relayEnabled = false;
        cfg.zones[i].relayPin     = 0;
        cfg.zones[i].soilEnabled  = false;
        cfg.zones[i].soilPin      = 0;
        cfg.zones[i].soilAdcDry   = 2800;
        cfg.zones[i].soilAdcWet   = 1200;
        cfg.zones[i].ds18Enabled  = false;
        memset(cfg.zones[i].ds18Addr, 0, sizeof(cfg.zones[i].ds18Addr));
        strlcpy(cfg.zones[i].ds18Label, "", sizeof(cfg.zones[i].ds18Label));
        cfg.zones[i].autoWaterEnabled  = false;
        cfg.zones[i].waterDurationSec  = 120;
        cfg.zones[i].soakWindowMin     = 15;
        cfg.zones[i].minLuxToWater     = 500.0f;
        cfg.zones[i].minTempToWater    = 12.0f;

    }

    // autowater defaults
    cfg.autoWaterMaxCount       = 3;
    cfg.autoWaterMaxPeriodHours = 6;

    //flow sensor
    cfg.flowEnabled         = false;
    cfg.flowFaultsEnabled   = false;
    cfg.flowPin             = PIN_FLOW_METRE;
    cfg.flowPulsesPerLitre  = 450.0f; 

    // Tasks — two tasks pre-populated
    cfg.taskCount = 2;

    strlcpy(cfg.tasks[0].name,  "Feed tomatoes",  sizeof(cfg.tasks[0].name));
    strlcpy(cfg.tasks[0].id,    "feed_tomatoes",  sizeof(cfg.tasks[0].id));
    cfg.tasks[0].intervalDays      = 14;
    cfg.tasks[0].lastDoneEpoch     = 0;
    cfg.tasks[0].warnDaysBeforeDue = 2;
    cfg.tasks[0].alertLevel        = TaskAlert::ALERT_MEDIUM;
    cfg.tasks[0].enabled           = true;

    strlcpy(cfg.tasks[1].name,  "Pest inspection", sizeof(cfg.tasks[1].name));
    strlcpy(cfg.tasks[1].id,    "pest_check",      sizeof(cfg.tasks[1].id));
    cfg.tasks[1].intervalDays      = 7;
    cfg.tasks[1].lastDoneEpoch     = 0;
    cfg.tasks[1].warnDaysBeforeDue = 1;
    cfg.tasks[1].alertLevel        = TaskAlert::ALERT_LOW;
    cfg.tasks[1].enabled           = true;

    for (uint8_t i = 2; i < CFG_MAX_TASKS; i++) {
        strlcpy(cfg.tasks[i].name, "", sizeof(cfg.tasks[i].name));
        strlcpy(cfg.tasks[i].id,   "", sizeof(cfg.tasks[i].id));
        cfg.tasks[i].intervalDays      = 7;
        cfg.tasks[i].lastDoneEpoch     = 0;
        cfg.tasks[i].warnDaysBeforeDue = 1;
        cfg.tasks[i].alertLevel        = TaskAlert::ALERT_LOW;
        cfg.tasks[i].enabled           = false;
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

    // Grafana
    prefs.getString("grafana_url",   cfg.grafanaUrl,   sizeof(cfg.grafanaUrl));

    //Display settings
    cfg.sparkEnabled = prefs.getBool("spark_en", true);

    // Thresholds
    cfg.minTempC           = prefs.getFloat("min_temp",  cfg.minTempC);
    cfg.maxTempC           = prefs.getFloat("max_temp",  cfg.maxTempC);
    cfg.minHumidityPct     = prefs.getFloat("min_hum",   cfg.minHumidityPct);
    cfg.maxHumidityPct     = prefs.getFloat("max_hum",   cfg.maxHumidityPct);
    cfg.minSoilMoisturePct = prefs.getFloat("min_soil",  cfg.minSoilMoisturePct);

    // Environment state handling
    cfg.tempMax = prefs.getFloat("env_temp_max", cfg.tempMax);
    cfg.tempNightMin = prefs.getFloat("env_t_night", cfg.tempNightMin);
    cfg.humidityMin = prefs.getFloat("env_hum_min", cfg.humidityMin);
    cfg.humidityMax = prefs.getFloat("env_hum_max", cfg.humidityMax);
    cfg.mistTempLow = prefs.getFloat("mist_temp_low", cfg.mistTempLow);
    cfg.mistBurstOnSec = prefs.getUInt("mist_burst_sec", cfg.mistBurstOnSec);
    cfg.mistBurstCooldownMin = prefs.getUInt("mist_cd_min", cfg.mistBurstCooldownMin);
    cfg.mistDailyCapMin = prefs.getUInt("mist_cap_min", cfg.mistDailyCapMin);
    cfg.entryPauseMinutes = prefs.getUShort("entryPauseMin", cfg.entryPauseMinutes);

    // External DS18B20
    cfg.extTempEnabled = prefs.getBool("ext_en", cfg.extTempEnabled);
    prefs.getString("ext_label", cfg.extTempLabel, sizeof(cfg.extTempLabel));
    prefs.getBytes ("ext_addr",  cfg.extTempAddr,  sizeof(cfg.extTempAddr));

    // Zones
    cfg.zoneCount = prefs.getUChar("zone_count", cfg.zoneCount);
    cfg.zoneCount = min(cfg.zoneCount, (uint8_t)CFG_MAX_ZONES);

    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        char key[18];
        snprintf(key, sizeof(key), "z%d_name",     i); prefs.getString(key, cfg.zones[i].name,      sizeof(cfg.zones[i].name));
        snprintf(key, sizeof(key), "z%d_rly_en",   i); cfg.zones[i].relayEnabled = prefs.getBool (key, cfg.zones[i].relayEnabled);
        snprintf(key, sizeof(key), "z%d_rly_pin",  i); cfg.zones[i].relayPin     = prefs.getUChar(key, cfg.zones[i].relayPin);
        snprintf(key, sizeof(key), "z%d_soil_en",  i); cfg.zones[i].soilEnabled  = prefs.getBool (key, cfg.zones[i].soilEnabled);
        snprintf(key, sizeof(key), "z%d_soil_pin", i); cfg.zones[i].soilPin      = prefs.getUChar(key, cfg.zones[i].soilPin);
        snprintf(key, sizeof(key), "z%d_soil_dry", i); cfg.zones[i].soilAdcDry   = prefs.getInt  (key, cfg.zones[i].soilAdcDry);
        snprintf(key, sizeof(key), "z%d_soil_wet", i); cfg.zones[i].soilAdcWet   = prefs.getInt  (key, cfg.zones[i].soilAdcWet);
        snprintf(key, sizeof(key), "z%d_ds18_en",  i); cfg.zones[i].ds18Enabled  = prefs.getBool (key, cfg.zones[i].ds18Enabled);
        snprintf(key, sizeof(key), "z%d_role", i);      cfg.zones[i].role = (ZoneRole)prefs.getUChar(key, (uint8_t)cfg.zones[i].role);
        snprintf(key, sizeof(key), "z%d_ds18_lbl", i); prefs.getString(key, cfg.zones[i].ds18Label, sizeof(cfg.zones[i].ds18Label));
        snprintf(key, sizeof(key), "z%d_ds18_adr", i); prefs.getBytes (key, cfg.zones[i].ds18Addr,  sizeof(cfg.zones[i].ds18Addr));
        snprintf(key, sizeof(key), "z%d_aw_en",    i); cfg.zones[i].autoWaterEnabled = prefs.getBool (key, cfg.zones[i].autoWaterEnabled);
        snprintf(key, sizeof(key), "z%d_aw_dur",   i); cfg.zones[i].waterDurationSec = prefs.getUInt (key, cfg.zones[i].waterDurationSec);
        snprintf(key, sizeof(key), "z%d_aw_soak",  i); cfg.zones[i].soakWindowMin    = prefs.getUInt (key, cfg.zones[i].soakWindowMin);
        snprintf(key, sizeof(key), "z%d_aw_lux",   i); cfg.zones[i].minLuxToWater    = prefs.getFloat(key, cfg.zones[i].minLuxToWater);
        snprintf(key, sizeof(key), "z%d_aw_temp",  i); cfg.zones[i].minTempToWater   = prefs.getFloat(key, cfg.zones[i].minTempToWater);
    }

    //flow sensor
    cfg.flowEnabled        = prefs.getBool ("flow_en",  cfg.flowEnabled);
    cfg.flowFaultsEnabled = prefs.getBool("flowFaultsEn", cfg.flowFaultsEnabled);
    cfg.flowPin            = prefs.getUChar("flow_pin", cfg.flowPin);
    cfg.flowPulsesPerLitre = prefs.getFloat("flow_ppl", cfg.flowPulsesPerLitre);

    //autowater
    cfg.autoWaterMaxCount       = prefs.getUChar("aw_max_count",  cfg.autoWaterMaxCount);
    cfg.autoWaterMaxPeriodHours = prefs.getUChar("aw_max_period", cfg.autoWaterMaxPeriodHours);

    // Tasks
    cfg.taskCount = prefs.getUChar("task_count", cfg.taskCount);
    cfg.taskCount = min(cfg.taskCount, (uint8_t)CFG_MAX_TASKS);
    for (uint8_t i = 0; i < CFG_MAX_TASKS; i++) {
        char key[18];
        snprintf(key, sizeof(key), "t%d_name", i);    prefs.getString(key, cfg.tasks[i].name, sizeof(cfg.tasks[i].name));
        snprintf(key, sizeof(key), "t%d_id",   i);    prefs.getString(key, cfg.tasks[i].id,   sizeof(cfg.tasks[i].id));
        snprintf(key, sizeof(key), "t%d_intv", i);    cfg.tasks[i].intervalDays      = prefs.getUShort(key, cfg.tasks[i].intervalDays);
        snprintf(key, sizeof(key), "t%d_done", i);    cfg.tasks[i].lastDoneEpoch     = prefs.getUInt  (key, cfg.tasks[i].lastDoneEpoch);
        snprintf(key, sizeof(key), "t%d_warn", i);    cfg.tasks[i].warnDaysBeforeDue = prefs.getUChar (key, cfg.tasks[i].warnDaysBeforeDue);
        snprintf(key, sizeof(key), "t%d_alrt", i);    cfg.tasks[i].alertLevel        = (TaskAlert)prefs.getUChar(key, (uint8_t)cfg.tasks[i].alertLevel);
        snprintf(key, sizeof(key), "t%d_en",   i);    cfg.tasks[i].enabled           = prefs.getBool  (key, cfg.tasks[i].enabled);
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

    prefs.putString("grafana_url", cfg.grafanaUrl);

    prefs.putBool("spark_en", cfg.sparkEnabled);

    prefs.putFloat("min_temp",  cfg.minTempC);
    prefs.putFloat("max_temp",  cfg.maxTempC);
    prefs.putFloat("min_hum",   cfg.minHumidityPct);
    prefs.putFloat("max_hum",   cfg.maxHumidityPct);
    prefs.putFloat("min_soil",  cfg.minSoilMoisturePct);

    prefs.putFloat("env_temp_max", cfg.tempMax);
    prefs.putFloat("env_t_night", cfg.tempNightMin);
    prefs.putFloat("env_hum_min", cfg.humidityMin);
    prefs.putFloat("env_hum_max", cfg.humidityMax);
    prefs.putFloat("mist_temp_low", cfg.mistTempLow);
    prefs.putUInt("mist_burst_sec", cfg.mistBurstOnSec);
    prefs.putUInt("mist_cd_min", cfg.mistBurstCooldownMin);
    prefs.putUInt("mist_cap_min", cfg.mistDailyCapMin);
    prefs.putUShort("entryPauseMin", cfg.entryPauseMinutes);

    prefs.putBool  ("ext_en",    cfg.extTempEnabled);
    prefs.putString("ext_label", cfg.extTempLabel);
    prefs.putBytes ("ext_addr",  cfg.extTempAddr, sizeof(cfg.extTempAddr));

    prefs.putUChar("zone_count", cfg.zoneCount);
    for (uint8_t i = 0; i < CFG_MAX_ZONES; i++) {
        char key[18];
        snprintf(key, sizeof(key), "z%d_name",     i); prefs.putString(key, cfg.zones[i].name);
        snprintf(key, sizeof(key), "z%d_rly_en",   i); prefs.putBool  (key, cfg.zones[i].relayEnabled);
        snprintf(key, sizeof(key), "z%d_rly_pin",  i); prefs.putUChar (key, cfg.zones[i].relayPin);
        snprintf(key, sizeof(key), "z%d_soil_en",  i); prefs.putBool  (key, cfg.zones[i].soilEnabled);
        snprintf(key, sizeof(key), "z%d_soil_pin", i); prefs.putUChar (key, cfg.zones[i].soilPin);
        snprintf(key, sizeof(key), "z%d_soil_dry", i); prefs.putInt   (key, cfg.zones[i].soilAdcDry);
        snprintf(key, sizeof(key), "z%d_soil_wet", i); prefs.putInt   (key, cfg.zones[i].soilAdcWet);
        snprintf(key, sizeof(key), "z%d_ds18_en",  i); prefs.putBool  (key, cfg.zones[i].ds18Enabled);
        snprintf(key, sizeof(key), "z%d_ds18_lbl", i); prefs.putString(key, cfg.zones[i].ds18Label);
        snprintf(key, sizeof(key), "z%d_role", i);      prefs.putUChar (key, (uint8_t)cfg.zones[i].role);
        snprintf(key, sizeof(key), "z%d_ds18_adr", i); prefs.putBytes (key, cfg.zones[i].ds18Addr, sizeof(cfg.zones[i].ds18Addr));
        snprintf(key, sizeof(key), "z%d_aw_en",    i); prefs.putBool  (key, cfg.zones[i].autoWaterEnabled);
        snprintf(key, sizeof(key), "z%d_aw_dur",   i); prefs.putUInt  (key, cfg.zones[i].waterDurationSec);
        snprintf(key, sizeof(key), "z%d_aw_soak",  i); prefs.putUInt  (key, cfg.zones[i].soakWindowMin);
        snprintf(key, sizeof(key), "z%d_aw_lux",   i); prefs.putFloat (key, cfg.zones[i].minLuxToWater);
        snprintf(key, sizeof(key), "z%d_aw_temp",  i); prefs.putFloat (key, cfg.zones[i].minTempToWater);
    }

    prefs.putBool ("flow_en",  cfg.flowEnabled);
    prefs.putBool("flowFaultsEn", cfg.flowFaultsEnabled);
    prefs.putUChar("flow_pin", cfg.flowPin);
    prefs.putFloat("flow_ppl", cfg.flowPulsesPerLitre);

    prefs.putUChar("aw_max_count",  cfg.autoWaterMaxCount);
    prefs.putUChar("aw_max_period", cfg.autoWaterMaxPeriodHours);
    
    // Tasks
    prefs.putUChar("task_count", cfg.taskCount);
    for (uint8_t i = 0; i < CFG_MAX_TASKS; i++) {
        char key[18];
        snprintf(key, sizeof(key), "t%d_name", i); prefs.putString (key, cfg.tasks[i].name);
        snprintf(key, sizeof(key), "t%d_id",   i); prefs.putString (key, cfg.tasks[i].id);
        snprintf(key, sizeof(key), "t%d_intv", i); prefs.putUShort (key, cfg.tasks[i].intervalDays);
        snprintf(key, sizeof(key), "t%d_done", i); prefs.putUInt   (key, cfg.tasks[i].lastDoneEpoch);
        snprintf(key, sizeof(key), "t%d_warn", i); prefs.putUChar  (key, cfg.tasks[i].warnDaysBeforeDue);
        snprintf(key, sizeof(key), "t%d_alrt", i); prefs.putUChar  (key, (uint8_t)cfg.tasks[i].alertLevel);
        snprintf(key, sizeof(key), "t%d_en",   i); prefs.putBool   (key, cfg.tasks[i].enabled);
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