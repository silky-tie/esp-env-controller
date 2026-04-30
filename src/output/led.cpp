#include <Arduino.h>

#include "config/pins.h"

void setupLEDc() {
  // pinMode(LED_RED, OUTPUT);
  // pinMode(LED_GREEN, OUTPUT);
  // pinMode(LED_YELLOW, OUTPUT);
  
  ledcSetup(0, 5000, 8); // channel, freq, resolution
  ledcSetup(1, 5000, 8);
  ledcSetup(2, 5000, 8);

  ledcAttachPin(LED_RED, 0);   // PWM channel 0
  ledcAttachPin(LED_GREEN, 1); // PWM channel 1
  ledcAttachPin(LED_YELLOW, 2);

  // pinMode(BUZZER_PIN, OUTPUT);
  ledcSetup(3, 2000, 8);// PWM channel 3
  ledcAttachPin(BUZZER_PIN, 3); // PWM channel 3
}

void ledSolidGreen() {
  ledcWrite(0, 0);    // red off
  ledcWrite(2, 0);    // yellow off
  ledcWrite(1, 255);  // green on
}

void ledSolidAmber() {
  ledcWrite(0, 0);    // red off
  ledcWrite(2, 255);    // yellow on
  ledcWrite(1, 0);  // green off
}

void ledBlinkRedFade() {
    static int brightness = 0;
    static int fadeAmount = 3;
    static unsigned long lastUpdate = 0;

    if (millis() - lastUpdate >= 10) {
      lastUpdate = millis();

      brightness += fadeAmount;
      if (brightness <= 0 || brightness >= 255) {
        fadeAmount = -fadeAmount;
      }

      ledcWrite(0, brightness); // red
      ledcWrite(1, 0);          // green off
      ledcWrite(2, 0);    // yellow off
    }
}

void ledBlinkYellowFade() {
    static int brightness = 0;
    static int fadeAmount = 25;
    static unsigned long lastUpdate = 0;

    if (millis() - lastUpdate >= 10) {
      lastUpdate = millis();

      brightness += fadeAmount;
      if (brightness <= 0 || brightness >= 255) {
        fadeAmount = -fadeAmount;
      }

      ledcWrite(2, brightness); // yellow
      ledcWrite(1, 0);          // green off
      ledcWrite(0, 0);          // red off
    }
}

void ledFlashRed() {
    static int brightness = 0;
    static int fadeAmount = 50;
    static unsigned long lastUpdate = 0;

    if (millis() - lastUpdate >= 5) {
      lastUpdate = millis();

      brightness += fadeAmount;
      if (brightness <= 0 || brightness >= 255) {
        fadeAmount = -fadeAmount;
      }

      ledcWrite(0, brightness); // red
      ledcWrite(1, 0);          // green off
      ledcWrite(2, 0);          // yellow off
    }    
}


void ledStartUp() {
  static bool on = false;
  static unsigned long lastToggle = 0;

  if (millis() - lastToggle >= 250) {  // 2 Hz blink
    lastToggle = millis();
    on = !on;

    ledcWrite(0, 0);              // red off
    ledcWrite(1, 0);              // green off
    ledcWrite(2, on ? 255 : 0);   // yellow blink
  }
}