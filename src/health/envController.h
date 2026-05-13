#pragma once
#include <cstdint>

enum class GHEnvState : uint8_t {
    NIGHT_IDLE,
    MORNING_WARMUP,
    COOL,
    OPTIMAL,
    STRESS_HEAT,
    STRESS_HUMID,
    STRESS_COLD,
    STRESS_DRY
};

const char* envStateStr(GHEnvState s);
void envControllerUpdate();
GHEnvState envGetState();