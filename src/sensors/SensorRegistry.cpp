#include "SensorRegistry.h"
#include <Arduino.h>

void processSensors() {
    uint32_t now = millis();

    for (size_t i = 0; i < sensorSlotCount; i++) {
        SensorSlot& s = *sensorSlots[i];

        if (now - s.lastReadMs >= s.pollIntervalMs) {
            bool success = s.readFn(s);

            if (success) {
                s.ok = true;
                s.lastReadMs = now;
            } else {
                s.ok = false;
                // Don't update lastReadMs — retry next cycle
            }
        }
    }
}