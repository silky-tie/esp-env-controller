#pragma once
#include "appGlobals.h"

void setupBH1750();
bool readBH1750(SensorSlot& slot);   // slot.value = lux
bool validateBH1750(float val);

enum class LuxLevel : uint8_t {
    UNKNOWN     = 0,
    NIGHT       = 1, 
    OVERCAST    = 2, 
    SUNNY       = 3
};

inline LuxLevel classifyLux(float lux) {
    if (isnan(lux) || lux < 0) return LuxLevel::UNKNOWN;
    if (lux < 10) return LuxLevel::NIGHT;
    if (lux < 5000) return LuxLevel::OVERCAST;
    return LuxLevel::SUNNY;
}

inline const char* luxLevelStr(LuxLevel l) {
    switch (l) {
        case LuxLevel::NIGHT: return "Night";
        case LuxLevel::OVERCAST: return "Overcast";
        case LuxLevel::SUNNY: return "Sunny";
        default: return "Unknown";
    }
}

