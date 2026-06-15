// ═══════════════════════════════════════════════════════════════
//  nodeConfig.cpp
//  All sensor, health, and state configuration for this node.
//  Edit here when adding sensors, changing thresholds, or adding
//  new MQTT state topics.
// ═══════════════════════════════════════════════════════════════

#include "nodeConfig.h"
#include "appGlobals.h"
#include "config/appConfig.h"
#include "config/timings.h"
#include "service/events.h"
#include "connectivity/connectivity.h"
#include "service/mqtt.h"
#include "service/web/webpage.h"
#include "service/web/settingsPage.h"
#include "service/web/setupPortal.h"
#include "service/reboot.h"
#include "sensors/SensorRegistry.h"
#include "sensors/sensor_BH1750.h"
#include "sensors/sensor_flow.h"
#include "health/healthMonitor.h"
#include "health/greenhouseHealth.h"
#include "service/web/sparkline.h"
#include "service/dailyStats.h"
#include "service/task/taskManager.h"
#include "service/task/taskPage.h"
#include "health/envController.h"
#include "output/mistController.h"
#include "output/wateringQueue.h"
#include "output/soilAutoWater.h"
#include <esp_system.h>

#if ENABLE_BME280
  #include "sensors/sensor_BME280.h"
#endif
#if ENABLE_DS18
  #include "sensors/sensor_DS18B20.h"
#endif
#if ENABLE_SOIL
  #include "sensors/sensor_soil.h"
#endif
#if ENABLE_BH1750
  #include "sensors/sensor_BH1750.h"
#endif
#if ENABLE_RELAY
  #include "output/relay.h"
#endif
#if ENABLE_LCD
  #include "output/lcd.h"
#endif

// ── Thresholds — read directly from appCfg ───────────────────
//  No aliases needed; check functions reference appCfg inline so
//  any runtime settings change takes effect immediately.

// ── Sensor slots ──────────────────────────────────────────────
#if ENABLE_BME280
SensorSlot slotAirTemp  = { "bme_temp", NAN, false, 0, SENSOR_POLL_INTERVAL_MS,     readBME_Temp     };
SensorSlot slotHumidity = { "bme_hum",  NAN, false, 0, SENSOR_POLL_INTERVAL_MS,     readBME_Humidity };
SensorSlot slotPressure = { "bme_pres", NAN, false, 0, SENSOR_POLL_INTERVAL_MS,     readBME_Pressure };
#endif

// ── External DS18B20 slot ────────────────────────────────────
#if ENABLE_DS18
static SensorSlot slotExtTemp = { "ext_temp", NAN, false, 0, SENSOR_POLL_INTERVAL_MS, nullptr };
 
static bool readExtTemp(SensorSlot& slot) {
    if (!appCfg.extTempEnabled || ds18AddrIsEmpty(appCfg.extTempAddr))
        return false;
    return ds18ReadByAddr(slot, appCfg.extTempAddr);
}
#endif

// ── LUX SENSOR SLOT ───────────────────────────────────────────

#if ENABLE_BH1750
static SensorSlot slotLight = { "bh1750_lux", NAN, false, 0, SENSOR_POLL_INTERVAL_MS, readBH1750 };
uint8_t t_luxLevel = 0;
#endif

#if ENABLE_SOIL
static SensorSlot soilSlots[CFG_MAX_ZONES];
 
static bool readSoilZone(SensorSlot& slot) {
    // slot.name = "soil_N"
    uint8_t zi = (slot.name[5] >= '0' && slot.name[5] <= '3') ? slot.name[5] - '0' : 0;
    if (!appCfg.zones[zi].soilEnabled) return false;
    return readSoil(slot,
                    appCfg.zones[zi].soilPin,
                    appCfg.zones[zi].soilAdcDry,
                    appCfg.zones[zi].soilAdcWet);
}

#endif

// ─────────────────────────────────────────────────────────────
//  Slot pointer array — built at runtime in setupNode()
// ─────────────────────────────────────────────────────────────
static SensorSlot* s_slotPtrs[2 + CFG_MAX_ZONES * 2]; // BME(3) + ext(1) + soil(4) max
SensorSlot** sensorSlots     = reinterpret_cast<SensorSlot**>(s_slotPtrs);
size_t       sensorSlotCount = 0;


// ═══════════════════════════════════════════════════════════════
//  HEALTH FAULTS
// ═══════════════════════════════════════════════════════════════
PersistentFault faultAirTemp (TEMP_FAULT_HYSTERESIS_MS);
PersistentFault faultHumidity(HUMIDITY_FAULT_HYSTERESIS_MS);
#if ENABLE_SOIL
    PersistentFault soilFaults[CFG_MAX_ZONES] = {
    PersistentFault(SOIL_FAULT_HYSTERESIS_MS),
    PersistentFault(SOIL_FAULT_HYSTERESIS_MS),
    PersistentFault(SOIL_FAULT_HYSTERESIS_MS),
    PersistentFault(SOIL_FAULT_HYSTERESIS_MS),
};
#endif

static bool s_lastTempOK     = true;
static bool s_lastHumidityOK = true;
static bool s_lastSoilOK[CFG_MAX_ZONES] = { true, true, true, true };

static bool checkTempOK    (float v) { return v >= appCfg.minTempC           && v <= appCfg.maxTempC;           }
static bool checkHumidityOK(float v) { return v >= appCfg.minHumidityPct     && v <= appCfg.maxHumidityPct;     }
static bool checkSoilOK    (float v) { return v >= appCfg.minSoilMoisturePct; }

// ── Health rules array — built at runtime ────────────────────
static HealthRule s_healthRules[2 + CFG_MAX_ZONES];
HealthRule* healthRules     = s_healthRules;
size_t      healthRuleCount = 0;

// ═══════════════════════════════════════════════════════════════
//  STATE DESCRIPTORS
// ═══════════════════════════════════════════════════════════════
static const char* getHealthStr() { return ghHealthStr(greenhouseHealth); }
#if ENABLE_RELAY
static const char* getRelayStr()  { return relayStateStr(); }
#endif

StateDescriptor states[] = {
    { "health", TOPIC_STATE_HEALTH, getHealthStr }
};
size_t statesCount = sizeof(states) / sizeof(states[0]);

// ═══════════════════════════════════════════════════════════════
//  TELEMETRY SYNC — slot values → shared globals
// ═══════════════════════════════════════════════════════════════
static void syncTelemetry() {
#if ENABLE_BME280
    t_airTemp  = slotAirTemp.ok  ? slotAirTemp.value  : NAN;
    t_humidity = slotHumidity.ok ? slotHumidity.value : NAN;
    t_pressure = slotPressure.ok ? slotPressure.value : NAN;
#endif
#if ENABLE_DS18
    t_extTemp  = slotExtTemp.ok  ? slotExtTemp.value  : NAN;
#endif
#if ENABLE_BH1750
    t_lux = slotLight.ok ? slotLight.value : NAN;
    t_luxLevel = (uint8_t)classifyLux(t_lux);
#endif
#if ENABLE_SOIL
    for (uint8_t i = 0; i < appCfg.zoneCount && i < CFG_MAX_ZONES; i++) {
        t_soilMoisture[i] = (appCfg.zones[i].soilEnabled && soilSlots[i].ok)
                            ? soilSlots[i].value : NAN;
    }
#endif
#if ENABLE_FLOW
    t_flowLPM         = flowGetLPM();
    t_flowDailyLitres = flowGetDailyLitres();
#endif

sparkPush(t_airTemp, t_humidity, t_extTemp,
          t_soilMoisture, appCfg.zoneCount, t_lux, t_pressure);
}

// ═══════════════════════════════════════════════════════════════
//  SETUP
// ═══════════════════════════════════════════════════════════════
extern AsyncWebServer server;  // defined in main.cpp

void setupNode() {
#if ENABLE_BME280
    setupBME280();
#endif
#if ENABLE_DS18
    ds18Setup();
    slotExtTemp.readFn = readExtTemp;
#endif
#if ENABLE_BH1750
    setupBH1750();
#endif
#if ENABLE_SOIL
    setupSoil();
#endif

#if ENABLE_FLOW
    if (appCfg.flowEnabled && appCfg.flowPin > 0)
        flowSetup(appCfg.flowPin, appCfg.flowPulsesPerLitre);
#endif

    // ── Register static slots ─────────────────────────────────
    sensorSlotCount = 0;
#if ENABLE_BME280
    s_slotPtrs[sensorSlotCount++] = &slotAirTemp;
    s_slotPtrs[sensorSlotCount++] = &slotHumidity;
    s_slotPtrs[sensorSlotCount++] = &slotPressure;
#endif
#if ENABLE_DS18
    s_slotPtrs[sensorSlotCount++] = &slotExtTemp;
#endif
#if ENABLE_BH1750
    s_slotPtrs[sensorSlotCount++] = &slotLight;
#endif
 
    // ── Per-zone setup ────────────────────────────────────────
    for (uint8_t i = 0; i < appCfg.zoneCount && i < CFG_MAX_ZONES; i++) {
        ZoneConfig& z = appCfg.zones[i];
 
#if ENABLE_RELAY
        if (z.relayEnabled && z.relayPin > 0)
            relaySetup(i, z.relayPin);
#endif
 
#if ENABLE_SOIL
        if (z.soilEnabled && z.soilPin > 0) {
            snprintf(soilSlots[i].name, sizeof(soilSlots[i].name), "soil_%d", i);
            soilSlots[i].value         = NAN;
            soilSlots[i].ok            = false;
            soilSlots[i].lastReadMs    = 0;
            soilSlots[i].pollIntervalMs = SENSOR_POLL_INTERVAL_MS;
            soilSlots[i].readFn        = readSoilZone;
            s_slotPtrs[sensorSlotCount++] = &soilSlots[i];
        }
#endif
    }

    // ── Build health rules ────────────────────────────────────
    healthRuleCount = 0;
#if ENABLE_BME280
    {
    HealthRule& r = s_healthRules[healthRuleCount++];
    r.name        = "air_temp";
    r.slot        = &slotAirTemp;
    r.value       = &t_airTemp;
    r.checkFn     = checkTempOK;
    r.paramMin    = appCfg.minTempC;
    r.paramMax    = appCfg.maxTempC;
    r.fault       = &faultAirTemp;
    r.lastState   = &s_lastTempOK;
    r.faultEvent  = EVT_TEMP_FAULT;
    r.recoverEvent = EVT_TEMP_RECOVERED;
    }

    {
    HealthRule& r = s_healthRules[healthRuleCount++];
    r.name        = "humidity";
    r.slot        = &slotHumidity;
    r.value       = &t_humidity;
    r.checkFn     = checkHumidityOK;
    r.paramMin    = appCfg.minHumidityPct;
    r.paramMax    = appCfg.maxHumidityPct;
    r.fault       = &faultHumidity;
    r.lastState   = &s_lastHumidityOK;
    r.faultEvent  = EVT_HUMIDITY_FAULT;
    r.recoverEvent = EVT_HUMIDITY_RECOVERED;
    }

#endif

#if ENABLE_SOIL
    for (uint8_t i = 0; i < appCfg.zoneCount && i < CFG_MAX_ZONES; i++) {
        if (!appCfg.zones[i].soilEnabled) continue;
        
        {
        HealthRule& r = s_healthRules[healthRuleCount++];
        r.name        = soilSlots[i].name;
        r.slot        = &soilSlots[i];
        r.value       = &soilSlots[i].value;
        r.checkFn     = checkSoilOK;
        r.paramMin    = appCfg.minSoilMoisturePct;
        r.paramMax    = 100.0f;
        r.fault       = &soilFaults[i];
        r.lastState   = &s_lastSoilOK[i];
        r.faultEvent  = EVT_SOIL_DRY_FAULT;
        r.recoverEvent = EVT_SOIL_DRY_RECOVERED;
        }
    }
#endif
 
    // ── Services ──────────────────────────────────────────────
    setupMQTT();
    initWiFi();
    setupWebHandlers(server);
    setupSettingsHandler(server);
    setupTasksHandler(server);
    setupTime();
    dailyStatsInit();
    wateringQueueInit();
    // soilAutoWater needs no explicit init — state defaults to IDLE
    sparkInit();
    taskManagerInit();
}

static GreenhouseHealth prevHealth = GH_OK;

void loopNode() {
    checkConnectivity();
    processSensors();
    flowUpdate();
    syncTelemetry();
    processHealthRules();

    greenhouseHealth = evaluateGreenhouseHealth();
    if (greenhouseHealth != prevHealth) {
        publishAllStates();
        prevHealth = greenhouseHealth;
    }

    envControllerUpdate();
    mistControllerUpdate();
    wateringQueueUpdate();
    soilAutoWaterUpdate();

    #if ENABLE_RELAY
        relayLoopAll();
    #endif
    #if ENABLE_LCD
        loopLCD();
    #endif

    mqttPublishTelemetry();
    mqttPublishRelayStatus();
    

    dailyStatsLoop();
    taskManagerUpdate();

    rebootLoopCheck();
}