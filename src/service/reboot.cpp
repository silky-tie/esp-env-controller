#include "reboot.h"

static bool      s_doReboot  = false;   // deferred reboot flag
static uint32_t  s_rebootAt  = 0;

void scheduleReboot(uint32_t delayMs) {
    s_rebootAt = millis() + delayMs;
    s_doReboot = true;
}
void rebootLoopCheck() {
    if (s_doReboot && millis() >= s_rebootAt) {
        Serial.println("[Reboot] Rebooting...");
        ESP.restart();
    }
}