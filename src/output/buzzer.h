#pragma once

enum TwoToneState {
    TONE_IDLE,
    TONE_HIGH,
    TONE_LOW,
    TONE_GAP
};
extern bool systemStart;
extern bool twoToneRequested;
extern TwoToneState twoToneState;

void playTone();
void startMelodyFn();
void alarmSingleTone ();
void alarmTwoTone();




