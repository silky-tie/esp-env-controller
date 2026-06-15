#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config/appConfig.h"

// ── Soil Auto-Water Engine ────────────────────────────────────
//  Runs per zone. Watches soil moisture and environmental
//  conditions, submits jobs to wateringQueue when dry.
//
//  State machine per zone:
//    IDLE     — checking conditions each cycle
//    WATERING — job submitted, waiting for queue to complete it
//    SOAKING  — post-water cooldown (soil absorbing)
//
//  Zone role check: only WATER zones are auto-watered here.
//  MIST zones are handled exclusively by mistController.

void soilAutoWaterUpdate();   // call from loopNode() every loop
void soilAutoWaterDailyReset();

// Status for dashboard/MQTT — returns state string per zone
const char* soilAutoWaterStateStr(uint8_t zoneIdx);