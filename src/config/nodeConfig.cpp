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
#include "sensors/SensorRegistry.h"
#include "health/healthMonitor.h"
#include "health/greenhouseHealth.h"

#if ENABLE_BME280
  #include "sensors/sensor_BME280.h"
#endif
#if ENABLE_SOIL
  #include "sensors/sensor_soil.h"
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
#if ENABLE_SOIL
SensorSlot slotSoil     = { "soil",     NAN, false, 0, SENSOR_POLL_INTERVAL_MS * 2, readSoil         };
#endif

SensorSlot* sensorSlots[] = {
#if ENABLE_BME280
    &slotAirTemp, &slotHumidity, &slotPressure,
#endif
#if ENABLE_SOIL
    &slotSoil,
#endif
};
size_t sensorSlotCount = sizeof(sensorSlots) / sizeof(sensorSlots[0]);

// ── Health faults & check functions ──────────────────────────
PersistentFault faultAirTemp (TEMP_FAULT_HYSTERESIS_MS);
PersistentFault faultHumidity(HUMIDITY_FAULT_HYSTERESIS_MS);
#if ENABLE_SOIL
PersistentFault faultSoilDry (SOIL_FAULT_HYSTERESIS_MS);
#endif

static bool s_lastTempOK     = true;
static bool s_lastHumidityOK = true;
static bool s_lastSoilOK     = true;

static bool checkTempOK    (float v) { return v >= appCfg.minTempC           && v <= appCfg.maxTempC;           }
static bool checkHumidityOK(float v) { return v >= appCfg.minHumidityPct     && v <= appCfg.maxHumidityPct;     }
static bool checkSoilOK    (float v) { return v >= appCfg.minSoilMoisturePct; }

// ── Health rules ──────────────────────────────────────────────
HealthRule healthRules[] = {
#if ENABLE_BME280
    { "air_temp", &slotAirTemp, &t_airTemp,
      checkTempOK,     appCfg.minTempC,           appCfg.maxTempC,
      &faultAirTemp,  &s_lastTempOK,
      EVT_TEMP_FAULT,     EVT_TEMP_RECOVERED },

    { "humidity", &slotHumidity, &t_humidity,
      checkHumidityOK, appCfg.minHumidityPct,     appCfg.maxHumidityPct,
      &faultHumidity, &s_lastHumidityOK,
      EVT_HUMIDITY_FAULT, EVT_HUMIDITY_RECOVERED },
#endif
#if ENABLE_SOIL
    { "soil_dry", &slotSoil, &t_soilMoisture,
      checkSoilOK,     appCfg.minSoilMoisturePct, 100.0f,
      &faultSoilDry,  &s_lastSoilOK,
      EVT_SOIL_DRY_FAULT, EVT_SOIL_DRY_RECOVERED },
#endif
};
size_t healthRuleCount = sizeof(healthRules) / sizeof(healthRules[0]);

// ── MQTT state descriptors ────────────────────────────────────
static const char* getHealthStr() { return ghHealthStr(greenhouseHealth); }
#if ENABLE_RELAY
static const char* getRelayStr()  { return relayStateStr(); }
#endif

StateDescriptor states[] = {
    { "health", TOPIC_STATE_HEALTH, getHealthStr },
#if ENABLE_RELAY
    { "relay",  TOPIC_STATE_RELAY,  getRelayStr  },
#endif
};
size_t statesCount = sizeof(states) / sizeof(states[0]);

// ── Telemetry sync ────────────────────────────────────────────
static void syncTelemetry() {
#if ENABLE_BME280
    t_airTemp  = slotAirTemp.ok  ? slotAirTemp.value  : NAN;
    t_humidity = slotHumidity.ok ? slotHumidity.value : NAN;
    t_pressure = slotPressure.ok ? slotPressure.value : NAN;
#endif
#if ENABLE_SOIL
    t_soilMoisture = slotSoil.ok ? slotSoil.value : NAN;
#endif
}

// ── Node lifecycle ────────────────────────────────────────────
extern AsyncWebServer server;  // defined in main.cpp

void setupNode() {
#if ENABLE_BME280
    setupBME280();
#endif
#if ENABLE_SOIL
    setupSoil();
#endif
#if ENABLE_RELAY
    setupRelay();
#endif
#if ENABLE_LCD
    setupLCD();
#endif
    setupMQTT();
    initWiFi();
    setupWebHandlers(server);
    setupSettingsHandler(server);
}

static GreenhouseHealth prevHealth = GH_OK;

void loopNode() {
    checkConnectivity();
    processSensors();
    syncTelemetry();
    processHealthRules();

    greenhouseHealth = evaluateGreenhouseHealth();
    if (greenhouseHealth != prevHealth) {
        publishAllStates();
        prevHealth = greenhouseHealth;
    }

#if ENABLE_RELAY
    loopRelay();
#endif
#if ENABLE_LCD
    loopLCD();
#endif

    mqttPublishTelemetry();
}