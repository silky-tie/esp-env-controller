#pragma once
#include "appGlobals.h"
#include <stdint.h>

// ── DS18B20 — multi-sensor, single OneWire bus ────────────────
//  All probes share ONE_WIRE_BUS pin (defined in pins.h).
//  Each probe is identified by its 64-bit ROM address.
//
//  Workflow to add a probe:
//    1. Wire it up, go to Settings → DS18B20 Scan
//    2. Note the address shown
//    3. Assign it to External Temp or a zone

void    ds18Setup();

// Read by ROM address — used by slot readFns
bool    ds18ReadByAddr(SensorSlot& slot, const uint8_t addr[8]);

// Scan bus — fills addrs[maxDevices][8], returns count found
uint8_t ds18ScanBus(uint8_t addrs[][8], uint8_t maxDevices);

// Address formatting helpers
void    ds18AddrToStr(const uint8_t addr[8], char* out, size_t outLen);
bool    ds18StrToAddr(const char* str, uint8_t addr[8]);

// Check whether an address is all-zero (unassigned)
inline bool ds18AddrIsEmpty(const uint8_t addr[8]) {
    for (int i = 0; i < 8; i++) if (addr[i]) return false;
    return true;
}