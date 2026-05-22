#include "sparkline.h"
#include <Preferences.h>

// ─────────────────────────────────────────────
//  RTC_DATA_ATTR — survives soft reset
//  Does NOT survive power cycle (acceptable)
// ─────────────────────────────────────────────
RTC_DATA_ATTR static float s_tempData[SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_humData [SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_extData [SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_soilData[4][SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_luxData [SPARKLINE_POINTS];
RTC_DATA_ATTR static float s_presData[SPARKLINE_POINTS];

RTC_DATA_ATTR static uint16_t s_tempHead;  RTC_DATA_ATTR static uint16_t s_tempCount;
RTC_DATA_ATTR static uint16_t s_humHead;   RTC_DATA_ATTR static uint16_t s_humCount;
RTC_DATA_ATTR static uint16_t s_extHead;   RTC_DATA_ATTR static uint16_t s_extCount;
RTC_DATA_ATTR static uint16_t s_luxHead;   RTC_DATA_ATTR static uint16_t s_luxCount;
RTC_DATA_ATTR static uint16_t s_presHead;  RTC_DATA_ATTR static uint16_t s_presCount;
RTC_DATA_ATTR static uint16_t s_soilHead[4];
RTC_DATA_ATTR static uint16_t s_soilCount[4];

// ── Buffer instances pointing at RTC arrays ───────────────────
// Note: head/count are NOT in RTC — they reset on reboot and
// the buffer refills. The data array is preserved but head=0
// means we start overwriting from the beginning which is fine.

RTC_DATA_ATTR static uint32_t s_sparkMagic;
#define SPARK_MAGIC 0x5A4B0000UL   // arbitrary sentinel

static Preferences s_sparkPrefs;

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

void sparkInit() {
    if (s_sparkMagic != SPARK_MAGIC) {
        // First power-on — zero everything
        memset(s_tempData, 0, sizeof(s_tempData));
        memset(s_humData,  0, sizeof(s_humData));
        memset(s_extData,  0, sizeof(s_extData));
        memset(s_luxData,  0, sizeof(s_luxData));
        memset(s_presData, 0, sizeof(s_presData));
        memset(s_soilData, 0, sizeof(s_soilData));
        s_tempHead  = s_tempCount  = 0;
        s_humHead   = s_humCount   = 0;
        s_extHead   = s_extCount   = 0;
        s_luxHead   = s_luxCount   = 0;
        s_presHead  = s_presCount  = 0;
        for (int i = 0; i < 4; i++) s_soilHead[i] = s_soilCount[i] = 0;
        s_sparkMagic = SPARK_MAGIC;
    }

    // Point SparkBuffer instances at RTC arrays and RTC head/count
    sparkTemp.data     = s_tempData;
    sparkTemp.head     = &s_tempHead;
    sparkTemp.count    = &s_tempCount;

    sparkHumidity.data  = s_humData;
    sparkHumidity.head  = &s_humHead;
    sparkHumidity.count = &s_humCount;

    sparkExtTemp.data   = s_extData;
    sparkExtTemp.head   = &s_extHead;
    sparkExtTemp.count  = &s_extCount;

    sparkLux.data       = s_luxData;
    sparkLux.head       = &s_luxHead;
    sparkLux.count      = &s_luxCount;

    sparkPressure.data  = s_presData;
    sparkPressure.head  = &s_presHead;
    sparkPressure.count = &s_presCount;

    for (int i = 0; i < 4; i++) {
        sparkSoil[i].data  = s_soilData[i];
        sparkSoil[i].head  = &s_soilHead[i];
        sparkSoil[i].count = &s_soilCount[i];
    }

    // Load from NVS
    sparkLoadFromNVS();
}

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

void sparkSaveToNVS() {
    // Only save head/count metadata + data arrays
    // Split across two namespaces to stay under NVS value size limits (4000 bytes max per value)
    s_sparkPrefs.begin("spark_meta", false);
    s_sparkPrefs.putUShort("th",  s_tempHead);   s_sparkPrefs.putUShort("tc",  s_tempCount);
    s_sparkPrefs.putUShort("hh",  s_humHead);    s_sparkPrefs.putUShort("hc",  s_humCount);
    s_sparkPrefs.putUShort("eh",  s_extHead);    s_sparkPrefs.putUShort("ec",  s_extCount);
    s_sparkPrefs.putUShort("lh",  s_luxHead);    s_sparkPrefs.putUShort("lc",  s_luxCount);
    s_sparkPrefs.putUShort("ph",  s_presHead);   s_sparkPrefs.putUShort("pc",  s_presCount);
    for (int i = 0; i < 4; i++) {
        s_sparkPrefs.putUShort(("sh" + String(i)).c_str(), s_soilHead[i]);
        s_sparkPrefs.putUShort(("sc" + String(i)).c_str(), s_soilCount[i]);
    }
    s_sparkPrefs.putUInt("magic", SPARK_MAGIC);
    s_sparkPrefs.end();

    // Data arrays — each buffer is 480 × 4 = 1920 bytes, within NVS 4000 byte limit
    s_sparkPrefs.begin("spark_data", false);
    s_sparkPrefs.putBytes("td",  s_tempData,  sizeof(s_tempData));
    s_sparkPrefs.putBytes("hd",  s_humData,   sizeof(s_humData));
    s_sparkPrefs.putBytes("ed",  s_extData,   sizeof(s_extData));
    s_sparkPrefs.putBytes("ld",  s_luxData,   sizeof(s_luxData));
    s_sparkPrefs.putBytes("pd",  s_presData,  sizeof(s_presData));
    for (int i = 0; i < 4; i++)
        s_sparkPrefs.putBytes(("sd" + String(i)).c_str(), s_soilData[i], sizeof(s_soilData[i]));
    s_sparkPrefs.end();

    Serial.println("[Spark] Saved to NVS");
}

void sparkLoadFromNVS() {
    s_sparkPrefs.begin("spark_meta", true);
    uint32_t magic = s_sparkPrefs.getUInt("magic", 0);
    if (magic != SPARK_MAGIC) {
        s_sparkPrefs.end();
        Serial.println("[Spark] NVS: no valid data");
        return;
    }
    s_tempHead  = s_sparkPrefs.getUShort("th", 0);  s_tempCount  = s_sparkPrefs.getUShort("tc", 0);
    s_humHead   = s_sparkPrefs.getUShort("hh", 0);  s_humCount   = s_sparkPrefs.getUShort("hc", 0);
    s_extHead   = s_sparkPrefs.getUShort("eh", 0);  s_extCount   = s_sparkPrefs.getUShort("ec", 0);
    s_luxHead   = s_sparkPrefs.getUShort("lh", 0);  s_luxCount   = s_sparkPrefs.getUShort("lc", 0);
    s_presHead  = s_sparkPrefs.getUShort("ph", 0);  s_presCount  = s_sparkPrefs.getUShort("pc", 0);
    for (int i = 0; i < 4; i++) {
        s_soilHead[i]  = s_sparkPrefs.getUShort(("sh" + String(i)).c_str(), 0);
        s_soilCount[i] = s_sparkPrefs.getUShort(("sc" + String(i)).c_str(), 0);
    }
    s_sparkPrefs.end();

    s_sparkPrefs.begin("spark_data", true);
    s_sparkPrefs.getBytes("td",  s_tempData,  sizeof(s_tempData));
    s_sparkPrefs.getBytes("hd",  s_humData,   sizeof(s_humData));
    s_sparkPrefs.getBytes("ed",  s_extData,   sizeof(s_extData));
    s_sparkPrefs.getBytes("ld",  s_luxData,   sizeof(s_luxData));
    s_sparkPrefs.getBytes("pd",  s_presData,  sizeof(s_presData));
    for (int i = 0; i < 4; i++)
        s_sparkPrefs.getBytes(("sd" + String(i)).c_str(), s_soilData[i], sizeof(s_soilData[i]));
    s_sparkPrefs.end();

    Serial.printf("[Spark] NVS: loaded — temp %d points\n", s_tempCount);
}

void sparkClearNVS() {
    s_sparkPrefs.begin("spark_meta", false);
    s_sparkPrefs.clear();
    s_sparkPrefs.end();
    s_sparkPrefs.begin("spark_data", false);
    s_sparkPrefs.clear();
    s_sparkPrefs.end();
    Serial.println("[Spark] NVS cleared");
}