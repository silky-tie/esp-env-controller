#include "dailyStats.h"
#include <math.h>
#include "mqtt.h"

//sample every 60s = 1440 samples/day
#define SAMPLE_INTERVAL_MS 60000UL
#define EXPECTED_SAMPLES 1440

static DailyStats s_stats;

//accumulators
//accumulators to RTC memory:
RTC_DATA_ATTR static float    s_dayTempSum    = 0;
RTC_DATA_ATTR static float    s_dayTempCount  = 0;
RTC_DATA_ATTR static float    s_nightTempSum  = 0;
RTC_DATA_ATTR static float    s_nightTempCount= 0;
RTC_DATA_ATTR static float    s_humSum        = 0;
RTC_DATA_ATTR static float    s_humCount      = 0;
RTC_DATA_ATTR static float    s_daylightMins  = 0;
RTC_DATA_ATTR static float    s_sunlightMins  = 0;
RTC_DATA_ATTR static uint32_t s_totalSamples  = 0;
RTC_DATA_ATTR static float    s_maxTempC      = -999.0f;
RTC_DATA_ATTR static float    s_minTempC      =  999.0f;
RTC_DATA_ATTR static uint32_t s_lastSampleMS  = 0;
RTC_DATA_ATTR static uint8_t s_accumDay = 255; 

void dailyStatsInit() {
    struct tm ti;
    if (getLocalTime(&ti) && s_accumDay != 255 && ti.tm_mday != s_accumDay) {
        Serial.println("[Daily] Day changed across reboot — resetting");
        dailyStatsReset();
        s_accumDay = ti.tm_mday;
    }
}

void dailyStatsUpdate(float tempC, float humidity, float lux) {
    if (millis() - s_lastSampleMS < SAMPLE_INTERVAL_MS) return;
    struct tm ti;
    if (getLocalTime(&ti)) {
        if (s_accumDay == 255) s_accumDay = ti.tm_mday;
        if (ti.tm_mday != s_accumDay) {
            // Day has changed since last sample, so reset stats for new day
            dailyStatsReset();
            s_accumDay = ti.tm_mday;
        }
    }

    s_lastSampleMS = millis();
    s_totalSamples++;

    //temperature
    if (!isnan(tempC)) {
        bool isDay = (!isnan(lux) && lux > 10.0f);
        if (isDay) { s_dayTempSum += tempC; s_dayTempCount++; }
        else { s_nightTempSum += tempC; s_nightTempCount++; }
        if (tempC > s_maxTempC) s_maxTempC = tempC;
        if (tempC < s_minTempC) s_minTempC = tempC;
    }

    // humidity
    if (!isnan(humidity)) { s_humSum += humidity; s_humCount++; }

    // light
    if (!isnan(lux)) {
        if (lux > 10.0f) s_daylightMins++;
        if (lux > 10000.0f) s_sunlightMins++;
    }
}

void dailyStatsReset() {
    // finalise before reset
    s_stats.avgDayTempC = s_dayTempCount > 0 ? s_dayTempSum / s_dayTempCount : NAN;
    s_stats.avgNightTempC = s_nightTempCount > 0 ? s_nightTempSum / s_nightTempCount : NAN;
    s_stats.avgHumidityPct = s_humCount > 0 ? s_humSum / s_humCount : NAN;
    s_stats.daylightHours = s_daylightMins / 60.0f;
    s_stats.sunlightHours = s_sunlightMins / 60.0f;
    s_stats.sampleCount = s_totalSamples;
    s_stats.valid = (s_totalSamples >= (EXPECTED_SAMPLES * 0.8f));

    // reset accumulators
    s_dayTempSum = s_dayTempCount = 0;
    s_nightTempSum = s_nightTempCount = 0;
    s_humSum = s_humCount = 0;
    s_daylightMins = s_sunlightMins = 0;
    s_totalSamples = 0;
    s_stats.maxTempC = s_maxTempC;
    s_stats.minTempC = s_minTempC;
    s_maxTempC = -999.0f;
    s_minTempC =  999.0f;
    
    // flow
    //flowResetDaily();
}

DailyStats dailyStatsGet() { return s_stats; }

String dailyStatsJson() {
    auto f = [](float v, int dp=1) -> String {
        return isnan(v) ? "null" : String(v, dp);
    };
    String j = "{";
    j += "\"avg_day_temp\":"   + f(s_stats.avgDayTempC)   + ",";
    j += "\"avg_night_temp\":" + f(s_stats.avgNightTempC)  + ",";
    j += "\"max_temp\":"       + (s_maxTempC <= -990.0f ? String("null") : f(s_maxTempC)) + ",";
    j += "\"min_temp\":"       + (s_minTempC >= 990.0f  ? String("null") : f(s_minTempC)) + ",";
    j += "\"avg_humidity\":"   + f(s_stats.avgHumidityPct,0) + ",";
    j += "\"daylight_hrs\":"   + f(s_stats.daylightHours)  + ",";
    j += "\"sunlight_hrs\":"   + f(s_stats.sunlightHours)  + ",";

    //j += "\"water_litres\":"   + f(s_stats.waterLitres, 2) + ",";
    
    j += "\"samples\":"        + String(s_stats.sampleCount)    + ",";
    j += "\"valid\":"          + String(s_stats.valid ? "true" : "false");
    j += "}";
    return j;
}

// Add to dailyStats.cpp:
String dailyStatsLiveJson() {
    auto f = [](float v, int dp=1) -> String {
        return isnan(v) ? "null" : String(v, dp);
    };

    // Compute live averages from accumulators without touching s_stats
    float liveAvgDay  = s_dayTempCount  > 0 ? s_dayTempSum  / s_dayTempCount  : NAN;
    float liveAvgNight= s_nightTempCount> 0 ? s_nightTempSum/ s_nightTempCount : NAN;
    float liveAvgHum  = s_humCount      > 0 ? s_humSum      / s_humCount       : NAN;

    String j = "{";
    j += "\"avg_day_temp\":"   + f(liveAvgDay)              + ",";
    j += "\"avg_night_temp\":" + f(liveAvgNight)            + ",";
    j += "\"max_temp\":" + (s_maxTempC <= -990.0f ? String("null") : f(s_maxTempC)) + ",";
    j += "\"min_temp\":" + (s_minTempC >= 990.0f  ? String("null") : f(s_minTempC)) + ",";
    
    j += "\"avg_humidity\":"   + f(liveAvgHum, 0)           + ",";
    j += "\"daylight_hrs\":"   + f(s_daylightMins / 60.0f)  + ",";
    j += "\"sunlight_hrs\":"   + f(s_sunlightMins / 60.0f)  + ",";
    j += "\"samples\":"        + String(s_totalSamples)      + ",";
    j += "\"valid\":"          + String(s_totalSamples >= (EXPECTED_SAMPLES * 0.8f) ? "true" : "false");
    j += "}";
    return j;
}

void midnightReset() {
    static bool s_midnightDone = false;
    struct tm ti;
    if (getLocalTime(&ti)) {
        bool isMidnight = (ti.tm_hour == 23 && ti.tm_min == 59);

        if (isMidnight && !s_midnightDone) {
            //s_stats.waterLitres = flowGetDailyLitres(); 
            dailyStatsReset();
            //flowResetDaily();
            
            if (s_stats.sampleCount > 10) {
            String statsJson = dailyStatsJson();
            mqttPublishState(TOPIC_DAILY, statsJson.c_str());
            }
            s_midnightDone = true;
        }
    if (!isMidnight) s_midnightDone = false;
    }
}