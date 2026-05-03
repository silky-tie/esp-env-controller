#include "sparkline.h"

// ─────────────────────────────────────────────
//  RTC_DATA_ATTR — survives soft reset / OTA reboot
//  Does NOT survive power cycle (acceptable)
// ─────────────────────────────────────────────
RTC_DATA_ATTR static float s_tempData[SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_humData [SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_extData [SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_soilData[4][SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_luxData [SPARKLINE_POINTS];

// ── Buffer instances pointing at RTC arrays ───────────────────
// Note: head/count are NOT in RTC — they reset on reboot and
// the buffer refills. The data array is preserved but head=0
// means we start overwriting from the beginning which is fine.
SparkBuffer sparkTemp;
SparkBuffer sparkHumidity;
SparkBuffer sparkExtTemp;
SparkBuffer sparkSoil[4];
SparkBuffer sparkLux;
SparkBuffer sparkPressure;

// ─────────────────────────────────────────────
//  Push rate gate — 120s default
// ─────────────────────────────────────────────
#define SPARK_PUSH_MS 120000UL

void sparkPush(float airTemp, float humidity, float extTemp,
               float* soilArr, uint8_t soilCount, float lux, float pressure) {

    static uint32_t lastPush = 0;
    if (millis() - lastPush < SPARK_PUSH_MS) return;
    lastPush = millis();

    sparkTemp.push(airTemp);
    sparkHumidity.push(humidity);
    sparkExtTemp.push(extTemp);
    sparkLux.push(lux);
    sparkPressure.push(pressure);

    for (uint8_t i = 0; i < soilCount && i < 4; i++)
        sparkSoil[i].push(soilArr[i]);
}