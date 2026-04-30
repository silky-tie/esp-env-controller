#include "healthMonitor.h"
#include "service/mqtt.h"
#include <Arduino.h>
#include <math.h>

bool evaluatePersistentFault(PersistentFault& fault, bool rawOK, const char* detail) {
    uint32_t now = millis();

    if (!rawOK) {
        if (fault.since == 0) fault.since = now;

        if (!fault.active && (now - fault.since >= fault.minDurationMs)) {
            fault.active = true;
            fault.detail = detail;
        }
    } else {
        fault.since  = 0;
        fault.active = false;
        fault.detail = nullptr;
    }

    return !fault.active;
}

void processHealthRules() {
    for (size_t i = 0; i < healthRuleCount; i++) {
        HealthRule& rule = healthRules[i];

        // ── Sensor gate ──────────────────────────────────────
        // If this rule depends on a sensor slot, skip if sensor is bad.
        // Clear any pending fault so stale state doesn't latch.
        if (rule.slot && !rule.slot->ok) {
            rule.fault->since  = 0;
            rule.fault->active = false;
            *rule.lastState    = true;  // treat as "ok" while sensor is bad
            continue;
        }

        float val   = *rule.value;
        bool  rawOK = rule.checkFn(val);

        // Build detail string for event payload
        const char* detail = nullptr;
        if (isnan(val))            detail = "nan";
        else if (val > rule.paramMax) detail = "high";
        else if (val < rule.paramMin) detail = "low";

        bool okNow = evaluatePersistentFault(*rule.fault, rawOK, detail);

        // ── Edge detection → publish event ───────────────────
        if (*rule.lastState && !okNow) {
            mqttPublishEvent((GHEventType)rule.faultEvent, detail);
        } else if (!*rule.lastState && okNow) {
            mqttPublishEvent((GHEventType)rule.recoverEvent, nullptr);
        }

        *rule.lastState = okNow;
    }
}