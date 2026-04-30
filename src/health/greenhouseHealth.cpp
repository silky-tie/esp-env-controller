#include "greenhouseHealth.h"
#include <WiFi.h>
#include "appGlobals.h"

// ── Externals from main.cpp ───────────────────────────────────
// These faults are defined in nodeConfig.cpp so they live alongside the
// sensors and rules they relate to. Add new ones here as you expand.
extern PersistentFault faultAirTemp;
extern PersistentFault faultHumidity;



// Phase 2: uncomment as added
// extern PersistentFault faultSoilDry;



// ─────────────────────────────────────────────────────────────

GreenhouseHealth evaluateGreenhouseHealth() {

    // ── System-level errors first (connectivity) ──────────────
    if (WiFi.status() != WL_CONNECTED || !mqttClient.connected()) {
        return GH_SYSTEM_ERROR;
    }

    // ── ERROR-level conditions ────────────────────────────────
    // Temperature out of range is an error
    if (faultAirTemp.active)   return GH_ERROR;

    // Humidity critically high (mould) or critically low
    if (faultHumidity.active)  return GH_ERROR;

    // Phase 2:
    // if (faultSoilDry.active)   return GH_ERROR;

    // ── WARNING-level conditions ─────────────────────────────
    // (placeholder for future sensors)
    // e.g. if (faultSoilLow.active)  return GH_WARNING;

    return GH_OK;
}

const char* ghHealthStr(GreenhouseHealth h) {
    switch (h) {
        case GH_OK:           return "OK";
        case GH_WARNING:      return "WARNING";
        case GH_ERROR:        return "ERROR";
        case GH_SYSTEM_ERROR: return "SYSTEM_ERROR";
        default:              return "UNKNOWN";
    }
}