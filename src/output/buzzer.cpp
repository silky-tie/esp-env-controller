#include <pitches.h>
#include <Arduino.h>

#include "output/buzzer.h"




 //Buzzer control
unsigned long toneLastChange = 0;
uint8_t toneCycle = 0;


  // notes in the start melody:
  int startMelody[] = {
    NOTE_C4, NOTE_G3, NOTE_G3, NOTE_A3, NOTE_G3, 0, NOTE_B3, NOTE_C4
  };// note durations: 4 = quarter note, 8 = eighth note, etc.:
  int startNoteDuration[] = {
    4, 8, 8, 4, 4, 4, 4, 4
  };
  void playTone(int freq, int durationMs) {
    if (freq == 0) {
      ledcWriteTone(3, 0);
      delay(durationMs);
      return;
    }

    ledcWriteTone(3, freq);
    delay(durationMs);
    ledcWriteTone(3, 0);
  }
  void startMelodyFn (){
    if (systemStart){
    // for (int thisNote = 0; thisNote < 8; thisNote++) {
    //   // to calculate the note duration, take one second divided by the note type.
    //   //e.g. quarter note = 1000 / 4, eighth note = 1000/8, etc.
    //   int noteDuration = 1000 / startNoteDuration[thisNote];
    //   tone(BUZZER_PIN, startMelody[thisNote], noteDuration);
    //   // to distinguish the notes, set a minimum time between them.
    //   // the note's duration + 30% seems to work well:
    //   int pauseBetweenNotes = noteDuration * 1.30;
    //   delay(pauseBetweenNotes);
    //   // stop the tone playing:
    //   noTone(BUZZER_PIN);

    for (int i = 0; i < 8; i++) {
      int noteDuration = 1000 / startNoteDuration[i];
      playTone(startMelody[i], noteDuration);
      delay(noteDuration * 0.3);
    }

    ledcWriteTone(3, 0); // ensure buzzer is OFF

  }
  }
  
  void alarmSingleTone (){
    //alarm buzzer here - 1s tone

    int alarmFrequency = 1000;
    int noteDuration = 2;
    int durationMS = 1000/noteDuration;

    playTone(alarmFrequency, durationMS);

    ledcWriteTone(3,0);
  }

  // pattern tuning
const uint8_t TONE_REPEAT = 2;
const uint16_t TONE_LEN = 200;
const uint16_t TONE_GAP_MS = 50;
const int HIGH_TONE = 1800;
const int LOW_TONE  = 900;

void alarmTwoTone() {

  unsigned long now = millis();

  switch (twoToneState) {

    case TONE_IDLE:
      if (!twoToneRequested) return;

      // Start the pattern
      toneCycle = 0;
      twoToneState = TONE_HIGH;
      toneLastChange = now;
      ledcWriteTone(3, HIGH_TONE);
      break;

    case TONE_HIGH:
      if (now - toneLastChange >= TONE_LEN) {
        twoToneState = TONE_LOW;
        toneLastChange = now;
        ledcWriteTone(3, LOW_TONE);
      }
      break;

    case TONE_LOW:
      if (now - toneLastChange >= TONE_LEN) {
        twoToneState = TONE_GAP;
        toneLastChange = now;
        ledcWriteTone(3, 0);
      }
      break;

    case TONE_GAP:
      if (now - toneLastChange >= TONE_GAP_MS) {
        toneCycle++;
        if (toneCycle >= TONE_REPEAT) {
          // Finished
          twoToneState = TONE_IDLE;
          twoToneRequested = false;
          ledcWriteTone(3, 0);
        } else {
          // Next cycle
          twoToneState = TONE_HIGH;
          toneLastChange = now;
          ledcWriteTone(3, HIGH_TONE);
        }
      }
      break;
  }
}

