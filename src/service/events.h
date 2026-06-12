#pragma once

// ── Event types ───────────────────────────────────────────────
// Add new events here; eventToString() is the only other place to touch.
enum GHEventType {
    EVT_BOOT,

    // Sensor faults
    EVT_SENSOR_FAULT,
    EVT_SENSOR_RECOVERED,

    // Health events
    EVT_ENV_STATE_CHANGE,
    EVT_TEMP_FAULT,
    EVT_TEMP_RECOVERED,
    EVT_HUMIDITY_FAULT,
    EVT_HUMIDITY_RECOVERED,
    EVT_SOIL_DRY_FAULT,
    EVT_SOIL_DRY_RECOVERED,

    // Relay / watering
    EVT_RELAY_ON,
    EVT_RELAY_OFF,
    EVT_RELAY_SAFETY_CUTOFF,    // max-on timeout tripped
    EVT_MIST_BURST_START,
    EVT_MIST_BURST_END,
    EVT_MIST_DAILY_CAP,
    EVT_FLOW_FAULT,
    EVT_FLOW_RECOVERED,
    EVT_LEAK_FAULT,
    EVT_LEAK_RECOVERED,

    // Scheduled watering
    EVT_WATERING_START,
    EVT_WATERING_COMPLETE,
    EVT_WATERING_ABORTED,
    EVT_WATERING_SKIPPED,    // soil check passed — no water needed
    EVT_WATERING_CAPPED,

    // Connectivity
    EVT_WIFI_LOST,
    EVT_MQTT_LOST,

    // Tasks
    EVT_TASK_DUE,
    EVT_TASK_OVERDUE,
    EVT_TASK_CRITICAL,
    EVT_TASK_DONE,

    EVT_UNKNOWN
};

inline const char* eventToString(GHEventType evt) {
    switch (evt) {
        case EVT_BOOT:                  return "boot";
        case EVT_ENV_STATE_CHANGE:      return "env_state_change";
        case EVT_SENSOR_FAULT:          return "sensor_fault";
        case EVT_SENSOR_RECOVERED:      return "sensor_recovered";
        case EVT_TEMP_FAULT:            return "temp_fault";
        case EVT_TEMP_RECOVERED:        return "temp_recovered";
        case EVT_HUMIDITY_FAULT:        return "humidity_fault";
        case EVT_HUMIDITY_RECOVERED:    return "humidity_recovered";
        case EVT_SOIL_DRY_FAULT:        return "soil_dry_fault";
        case EVT_SOIL_DRY_RECOVERED:    return "soil_dry_recovered";
        case EVT_RELAY_ON:              return "relay_on";
        case EVT_RELAY_OFF:             return "relay_off";
        case EVT_RELAY_SAFETY_CUTOFF:   return "relay_safety_cutoff";
        case EVT_FLOW_FAULT:            return "flow_fault";
        case EVT_FLOW_RECOVERED:        return "flow_recovered";
        case EVT_LEAK_FAULT:            return "leak_detected";
        case EVT_LEAK_RECOVERED:        return "leak_recovered";
        case EVT_WATERING_START:        return "watering_start";
        case EVT_WATERING_COMPLETE:     return "watering_complete";
        case EVT_WATERING_ABORTED:      return "watering_aborted";
        case EVT_WATERING_SKIPPED:      return "watering_skipped";
        case EVT_WATERING_CAPPED:       return "watering_capped";
        case EVT_WIFI_LOST:             return "wifi_lost";
        case EVT_MQTT_LOST:             return "mqtt_lost";
        case EVT_TASK_DUE:              return "task_due";
        case EVT_TASK_OVERDUE:          return "task_overdue";
        case EVT_TASK_CRITICAL:         return "task_critical";
        case EVT_TASK_DONE:             return "task_done";
        default:                        return "unknown";
    }
}