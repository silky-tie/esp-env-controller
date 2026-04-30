#pragma once
#include <ESPAsyncWebServer.h>

// ═══════════════════════════════════════════════════════════════
//  Setup Portal
//
//  Runs when appCfg.configured == false (first boot or after reset).
//  Starts the ESP32 as a WiFi Access Point "GreenGuard-Setup".
//  Serves a captive portal at 192.168.4.1 with three pages:
//
//    /          — welcome + WiFi scan + credential entry
//    /settings  — thresholds + zones + MQTT
//    /save      — POST handler, saves to NVS, reboots into STA mode
//
//  Completely separate from the normal dashboard (webpage.h).
//  Once configured == true, this portal is never started again
//  unless cfgErase() is called (e.g. factory reset button hold).
// ═══════════════════════════════════════════════════════════════

void startSetupPortal(AsyncWebServer& server);
void loopSetupPortal();   // handles AP client loop — call every loop()

bool setupPortalActive();