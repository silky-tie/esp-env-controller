#pragma once
#include <Arduino.h>

struct DailyStats {
    uint32_t sampleCount;

    //temperature
    float avgDayTempC;
    float avgNightTempC;
    float maxTempC;
    float minTempC;

    //light
    float daylightHours;    //lux > 10
    float sunlightHours;    //lux > 10000

    //humidity
    float avgHumidityPct;

    //water
    // float waterLitres;

    //meta
    uint32_t date;
    bool valid;
};

void dailyStatsInit();
void dailyStatsUpdate(float tempC, float humidity, float lux);
void dailyStatsReset();
void midnightReset();
DailyStats dailyStatsGet();
String dailyStatsJson();
String dailyStatsLiveJson();
