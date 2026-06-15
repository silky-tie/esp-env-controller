#pragma once
#include "appGlobals.h"
#include "config/appConfig.h"

// ── Multi-zone relay control ──────────────────────────────────
//  Each zone can have an independent relay on its own pin.
//  Pins are configured from ZoneConfig at boot via relaySetup().
//
//  Safety: each relay has an independent RELAY_MAX_ON_MS cutoff.

void relaySetup (uint8_t zoneIdx, uint8_t pin);
void relaySetOn (uint8_t zoneIdx, const char* reason = "manual");
void relaySetOff(uint8_t zoneIdx, const char* reason = "manual");
void relayLoopAll();

bool        relayIsOnByZone    (uint8_t zoneIdx);
const char* relayStateStrByZone(uint8_t zoneIdx);
bool        relayLeakFault();
bool        relayFlowFault(uint8_t zoneIdx);

void relayPauseWateringMist(uint32_t durationMS);
void relayPauseWateringMistDefault();
bool relayPauseActive();
uint32_t relayPauseRemainingMs();

// ── Zone-0 aliases — keeps legacy webpage/mqtt code unchanged ─
inline void        setupRelay   ()                   { /* called via relaySetup(0, pin) in nodeConfig */ }
inline void        relayOn      (const char* r="manual") { relaySetOn (0, r); }
inline void        relayOff     (const char* r="manual") { relaySetOff(0, r); }
inline void        loopRelay    ()                   { relayLoopAll(); }
inline bool        relayIsOn    ()                   { return relayIsOnByZone(0); }
inline const char* relayStateStr()                   { return relayStateStrByZone(0); }