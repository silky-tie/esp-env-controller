#pragma once

// ── Sensors ───────────────────────────────────────────
#define PIN_BME280_SDA      21      // I2C SDA (ESP32 default)
#define PIN_BME280_SCL      22      // I2C SCL (ESP32 default)
#define PIN_FLOW_METRE      33      // Flow metre input (input-only pin)
#define PIN_SOIL_MOISTURE   32      // ADC input (input-only pin)
#define ONE_WIRE_BUS        25       

// ── Outputs ───────────────────────────────────────────
#define PIN_RELAY_WATER     19      // Relay / solenoid for watering

// ── LCD Screen ────────────────────────────────────────
#define PIN_LCD_SDA     21    // shared I2C bus with BME280
#define PIN_LCD_SCL     22
#define LCD_I2C_ADDR    0x27  // common — try 0x3F if blank
#define PIN_BTN_1       34    // skip / scroll forward (input-only pin)
#define PIN_BTN_2       35    // confirm / action (input-only pin)





#define LED_RED   5
#define LED_GREEN 13
#define LED_YELLOW 26

//BUZZER
#define BUZZER_PIN 14

//Button
#define BUTTON_PIN 34