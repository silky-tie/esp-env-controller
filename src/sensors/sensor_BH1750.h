#pragma once
#include "appGlobals.h"

void setupBH1750();
bool readBH1750(SensorSlot& slot);   // slot.value = lux
bool validateBH1750(float val);