#pragma once
#include <Arduino.h>

struct DailyStats {
    uint32_t sampleCount;

    //temperature
    float avgDayTempC;
    float avgNightTempC;
    float maxTempC;
    float minTempC;

    //external temperature
    float avgExtDayTempC;
    float avgExtNightTempC;
    float maxExtTempC;
    float minExtTempC;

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

bool dailyStatsRtcValid();  // returns true if RTC data survived

void dailyStatsInit();
void dailyStatsUpdate(float tempC, float humidity, float lux);
void dailyStatsReset();
void endDayStatsCalc();
void midnightReset();

void dailyStatsSave();
void dailyStatsLoad();
void dailyStatsLoop();

DailyStats dailyStatsGet();
String dailyStatsJson();
String dailyStatsLiveJson();