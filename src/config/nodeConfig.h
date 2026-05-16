#pragma once
#include "appGlobals.h"

// ═══════════════════════════════════════════════════════════════
//  nodeConfig.h / .cpp
//  Everything you touch when configuring THIS node:
//    - enable flags
//    - thresholds
//    - sensor slots
//    - health rules
//    - MQTT state descriptors
//
//  main.cpp just calls setupNode() and loopNode().
// ═══════════════════════════════════════════════════════════════

// ── Phase bring-up flags ─────────────────────────────────────
//  Enable one at a time. Compile, flash, verify, then enable next.
#define ENABLE_BME280   true
#define ENABLE_DS18     true  
#define ENABLE_SOIL     true  
#define ENABLE_RELAY    true 
#define ENABLE_LCD      false
#define ENABLE_BH1750   true
#define ENABLE_FLOW     true

// ── Node lifecycle ────────────────────────────────────────────
void setupNode();   // called once from setup()
void loopNode();    // called every loop()

void dailyStatsLoop();

// ── faults for webpage handling ───────────────────────────────────
extern PersistentFault soilFaults[CFG_MAX_ZONES];
extern PersistentFault faultAirTemp;
extern PersistentFault faultHumidity;
