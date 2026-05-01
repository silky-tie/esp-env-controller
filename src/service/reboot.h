// src/service/reboot.h
#pragma once
#include <Arduino.h>
void scheduleReboot(uint32_t delayMs = 500);
void rebootLoopCheck();   // call from both loopSetupPortal() and loopNode()