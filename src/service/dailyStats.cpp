#include "dailyStats.h"
#include "mqtt.h"
#include "output/mistController.h"
#include "sensors/sensor_flow.h"
#include <math.h>
#include <Preferences.h>

//sample every 60s = 1440 samples/day
#define SAMPLE_INTERVAL_MS 60000UL
#define EXPECTED_SAMPLES 1440
#define luxDayThreshold 10.0f

static DailyStats s_stats;
static Preferences s_prefs;

static bool     s_midnightArmed   = false;
static uint32_t s_midnightArmedAt = 0;

//accumulators
static float    s_dayTempSum     = 0;
static float    s_dayTempCount   = 0;
static float    s_nightTempSum   = 0;
static float    s_nightTempCount = 0;
static float    s_humSum         = 0;
static float    s_humCount       = 0;
static float    s_daylightMins   = 0;
static float    s_sunlightMins   = 0;
static uint32_t s_totalSamples   = 0;
static float    s_maxTempC       = -999.0f;
static float    s_minTempC       =  999.0f;

static float    s_ext_dayTempSum     = 0;
static float    s_ext_dayTempCount   = 0;
static float    s_ext_nightTempSum   = 0;
static float    s_ext_nightTempCount = 0;
static float    s_ext_maxTempC       = -999.0f;
static float    s_ext_minTempC       =  999.0f;

static uint32_t s_lastSampleMS   = 0;
static uint8_t  s_accumDay       = 255;

void dailyStatsInit() {
    // Initialise to safe defaults first
    s_dayTempSum = s_dayTempCount = 0;
    s_nightTempSum = s_nightTempCount = 0;
    s_humSum = s_humCount = 0;
    s_daylightMins = s_sunlightMins = 0;
    s_totalSamples = 0;
    s_maxTempC = -999.0f;
    s_minTempC =  999.0f;
    s_ext_dayTempSum = s_ext_dayTempCount = 0;
    s_ext_nightTempSum = s_ext_nightTempCount = 0;
    s_ext_maxTempC = -999.0f;
    s_ext_minTempC =  999.0f;
    s_accumDay = 255;
    s_lastSampleMS = 0;

    dailyStatsLoad();  // overwrite with saved values if valid
}

void dailyStatsUpdate(float tempC, float humidity, float lux, float extTempC) {
    if (millis() - s_lastSampleMS < SAMPLE_INTERVAL_MS) return;
    struct tm ti;
    if (getLocalTime(&ti) && ti.tm_year > 120) {
        if (s_accumDay == 255) s_accumDay = ti.tm_mday;
    }

    s_lastSampleMS = millis();
    s_totalSamples++;

    //periodic save
    static uint32_t s_lastSaveMS = 0;
    if (millis() - s_lastSaveMS >= 1800000UL) {  // 30 minutes
        dailyStatsSave();
        s_lastSaveMS = millis();
    }

    //temperature
    if (!isnan(tempC)) {
        bool isDay = (!isnan(lux) && lux > luxDayThreshold);
        if (isDay) { s_dayTempSum += tempC; s_dayTempCount++; }
        else { s_nightTempSum += tempC; s_nightTempCount++; }
        if (tempC > s_maxTempC) s_maxTempC = tempC;
        if (tempC < s_minTempC) s_minTempC = tempC;
    }

    if (!isnan(extTempC)) {
        bool isDay = (!isnan(lux) && lux > luxDayThreshold);
        if (isDay) { s_ext_dayTempSum += extTempC; s_ext_dayTempCount++; }
        else { s_ext_nightTempSum += extTempC; s_ext_nightTempCount++; }
        if (extTempC > s_ext_maxTempC) s_ext_maxTempC = extTempC;
        if (extTempC < s_ext_minTempC) s_ext_minTempC = extTempC;
    }

    // humidity
    if (!isnan(humidity)) { s_humSum += humidity; s_humCount++; }

    // light
    if (!isnan(lux)) {
        if (lux > luxDayThreshold) s_daylightMins++;
        if (lux > 10000.0f) s_sunlightMins++;
    }


}

void dailyStatsClearAccumulators() {

    // reset accumulators
    s_dayTempSum = s_dayTempCount = 0;
    s_nightTempSum = s_nightTempCount = 0;
    s_humSum = s_humCount = 0;
    s_daylightMins = s_sunlightMins = 0;
    s_totalSamples = 0;
    s_ext_dayTempSum = s_ext_dayTempCount = 0;
    s_ext_nightTempSum = s_ext_nightTempCount = 0;
    s_maxTempC = -999.0f;
    s_minTempC =  999.0f;
    s_ext_maxTempC = -999.0f;
    s_ext_minTempC =  999.0f;
    
    // flow
    mistControllerDailyReset();
    flowResetDaily();

    s_prefs.begin("dailystats", false);
    s_prefs.clear();
    s_prefs.end();
}

void endDayStatsCalc()
{
    s_stats.avgDayTempC = s_dayTempCount > 0 ? s_dayTempSum / s_dayTempCount : NAN;
    s_stats.avgNightTempC = s_nightTempCount > 0 ? s_nightTempSum / s_nightTempCount : NAN;
    s_stats.avgHumidityPct = s_humCount > 0 ? s_humSum / s_humCount : NAN;
    s_stats.daylightHours = s_daylightMins / 60.0f;
    s_stats.sunlightHours = s_sunlightMins / 60.0f;

    // ── Copy max/min before accumulators are cleared ──────────
    s_stats.maxTempC    = (s_maxTempC    <= -990.0f) ? NAN : s_maxTempC;
    s_stats.minTempC    = (s_minTempC    >=  990.0f) ? NAN : s_minTempC;
    s_stats.maxExtTempC = (s_ext_maxTempC <= -990.0f) ? NAN : s_ext_maxTempC;
    s_stats.minExtTempC = (s_ext_minTempC >=  990.0f) ? NAN : s_ext_minTempC;

    s_stats.avgExtDayTempC = s_ext_dayTempCount > 0 ? s_ext_dayTempSum / s_ext_dayTempCount : NAN;
    s_stats.avgExtNightTempC = s_ext_nightTempCount > 0 ? s_ext_nightTempSum / s_ext_nightTempCount : NAN;

    s_stats.waterLitres = flowGetDailyLitres();

    s_stats.sampleCount = s_totalSamples;
    s_stats.valid = (s_totalSamples >= (EXPECTED_SAMPLES * 0.8f));
}

DailyStats dailyStatsGet() { return s_stats; }

String dailyStatsJson() {
    auto f = [](float v, int dp=1) -> String {
        return isnan(v) ? "null" : String(v, dp);
    };
    String j = "{";
    j += "\"avg_day_temp\":"   + f(s_stats.avgDayTempC)   + ",";
    j += "\"avg_night_temp\":" + f(s_stats.avgNightTempC)  + ",";
    j += "\"max_temp\":" + (s_stats.maxTempC <= -990.0f ? String("null") : f(s_stats.maxTempC)) + ",";
    j += "\"min_temp\":" + (s_stats.minTempC >= 990.0f  ? String("null") : f(s_stats.minTempC)) + ",";
    j += "\"avg_humidity\":"   + f(s_stats.avgHumidityPct,0) + ",";
    j += "\"daylight_hrs\":"   + f(s_stats.daylightHours)  + ",";
    j += "\"sunlight_hrs\":"   + f(s_stats.sunlightHours)  + ",";
    j += "\"avg_ext_day_temp\":"   + f(s_stats.avgExtDayTempC)   + ",";
    j += "\"avg_ext_night_temp\":" + f(s_stats.avgExtNightTempC)  + ",";
    j += "\"max_ext_temp\":" + (s_stats.maxExtTempC <= -990.0f ? String("null") : f(s_stats.maxExtTempC)) + ",";
    j += "\"min_ext_temp\":" + (s_stats.minExtTempC >= 990.0f  ? String("null") : f(s_stats.minExtTempC)) + ",";

    j += "\"water_litres\":"   + f(s_stats.waterLitres, 2) + ",";
    
    j += "\"samples\":"        + String(s_stats.sampleCount)    + ",";
    j += "\"valid\":"          + String(s_stats.valid ? "true" : "false");
    j += "}";
    return j;
}

String dailyStatsLiveJson() {
    auto f = [](float v, int dp=1) -> String {
        return isnan(v) ? "null" : String(v, dp);
    };

    // Compute live averages from accumulators without touching s_stats
    float liveAvgDay  = s_dayTempCount  > 0 ? s_dayTempSum  / s_dayTempCount  : NAN;
    float liveAvgNight= s_nightTempCount> 0 ? s_nightTempSum/ s_nightTempCount : NAN;
    float liveAvgHum  = s_humCount      > 0 ? s_humSum      / s_humCount       : NAN;
    float liveAvgExtDay = s_ext_dayTempCount > 0 ? s_ext_dayTempSum / s_ext_dayTempCount : NAN;
    float liveAvgExtNight = s_ext_nightTempCount > 0 ? s_ext_nightTempSum / s_ext_nightTempCount : NAN;
    
    String j = "{";
    j += "\"avg_day_temp\":"   + f(liveAvgDay)              + ",";
    j += "\"avg_night_temp\":" + f(liveAvgNight)            + ",";
    j += "\"max_temp\":" + (s_maxTempC <= -990.0f ? String("null") : f(s_maxTempC)) + ",";
    j += "\"min_temp\":" + (s_minTempC >= 990.0f  ? String("null") : f(s_minTempC)) + ",";

    j += "\"avg_ext_day_temp\":"   + f(liveAvgExtDay)              + ",";
    j += "\"avg_ext_night_temp\":" + f(liveAvgExtNight)            + ",";
    j += "\"max_ext_temp\":" + (s_ext_maxTempC <= -990.0f ? String("null") : f(s_ext_maxTempC)) + ",";
    j += "\"min_ext_temp\":" + (s_ext_minTempC >= 990.0f  ? String("null") : f(s_ext_minTempC)) + ",";
    
    j += "\"avg_humidity\":"   + f(liveAvgHum, 0)           + ",";
    j += "\"daylight_hrs\":"   + f(s_daylightMins / 60.0f)  + ",";
    j += "\"sunlight_hrs\":"   + f(s_sunlightMins / 60.0f)  + ",";
    j += "\"water_litres\":"   + f(flowGetDailyLitres(), 2) + ",";
    j += "\"samples\":"        + String(s_totalSamples)      + ",";
    j += "\"valid\":"          + String(s_totalSamples >= (EXPECTED_SAMPLES * 0.8f) ? "true" : "false");
    j += "}";
    return j;
}

void midnightReset() {
    struct tm ti;
    if (!getLocalTime(&ti) || ti.tm_year <= 120) return;
    if (s_accumDay == 255) return;

    bool isMidnight = (ti.tm_hour == 0 && ti.tm_min == 0);

    // Arm when midnight first detected
    if (isMidnight && !s_midnightArmed) {
        s_midnightArmed   = true;
        s_midnightArmedAt = millis();
        return;  // wait for hysteresis
    }

    // Disarm when clock moves past 00:00
    if (!isMidnight) {
        s_midnightArmed = false;
        return;
    }

    // Still at midnight — check hysteresis (15s confirmed)
    if (s_midnightArmed &&
        millis() - s_midnightArmedAt >= 15000 &&
        ti.tm_mday != s_accumDay) {

        endDayStatsCalc();

        if (s_stats.sampleCount > 100) {
            String statsJson = dailyStatsJson();
            // Non-retained — prevents replay on MQTT reconnect
            mqttPublishDaily(TOPIC_DAILY, statsJson.c_str());
        }

        dailyStatsClearAccumulators();
        s_accumDay    = ti.tm_mday;
        s_midnightArmed = false;
        dailyStatsSave();
    }
}

void dailyStatsSave() {
    s_prefs.begin("dailystats", false);
    s_prefs.putFloat("dts",  s_dayTempSum);
    s_prefs.putFloat("dtc",  s_dayTempCount);
    s_prefs.putFloat("nts",  s_nightTempSum);
    s_prefs.putFloat("ntc",  s_nightTempCount);
    s_prefs.putFloat("hs",   s_humSum);
    s_prefs.putFloat("hc",   s_humCount);
    s_prefs.putFloat("dlm",  s_daylightMins);
    s_prefs.putFloat("slm",  s_sunlightMins);
    s_prefs.putUInt("ts",    s_totalSamples);
    s_prefs.putFloat("max",  s_maxTempC);
    s_prefs.putFloat("min",  s_minTempC);
    s_prefs.putFloat("ext_dts",  s_ext_dayTempSum);
    s_prefs.putFloat("ext_dtc",  s_ext_dayTempCount);
    s_prefs.putFloat("ext_nts",  s_ext_nightTempSum);
    s_prefs.putFloat("ext_ntc",  s_ext_nightTempCount);
    s_prefs.putFloat("ext_max",  s_ext_maxTempC);
    s_prefs.putFloat("ext_min",  s_ext_minTempC);

    s_prefs.putUChar("day",  s_accumDay);
    s_prefs.putUInt("lsms",  (uint32_t)(millis() / 1000)); // save uptime-seconds not ms
    flowSaveToPrefs(s_prefs);
    s_prefs.end();
}

void dailyStatsLoad() {
     s_prefs.begin("dailystats", true);  // read-only

    // Check if any data was ever saved
    if (!s_prefs.isKey("ts")) {
        s_prefs.end();
        Serial.println("[Daily] NVS: no saved data");
        return;
    }

    uint8_t savedDay = s_prefs.getUChar("day", 255);

    // Check if day has changed since last save
    struct tm ti;
    if (getLocalTime(&ti) && ti.tm_year > 120) {
        if (savedDay != 255 && ti.tm_mday != savedDay) {
            s_prefs.end();
            Serial.println("[Daily] NVS: day changed — starting fresh");
            return;  // don't load stale data
        }
    }

    s_dayTempSum    = s_prefs.getFloat("dts",  0);
    s_dayTempCount  = s_prefs.getFloat("dtc",  0);
    s_nightTempSum  = s_prefs.getFloat("nts",  0);
    s_nightTempCount= s_prefs.getFloat("ntc",  0);
    s_humSum        = s_prefs.getFloat("hs",   0);
    s_humCount      = s_prefs.getFloat("hc",   0);
    s_daylightMins  = s_prefs.getFloat("dlm",  0);
    s_sunlightMins  = s_prefs.getFloat("slm",  0);
    s_totalSamples  = s_prefs.getUInt("ts",    0);
    s_maxTempC      = s_prefs.getFloat("max",  -999.0f);
    s_minTempC      = s_prefs.getFloat("min",   999.0f);
    s_ext_dayTempSum    = s_prefs.getFloat("ext_dts",  0);
    s_ext_dayTempCount  = s_prefs.getFloat("ext_dtc",  0);
    s_ext_nightTempSum  = s_prefs.getFloat("ext_nts",  0);
    s_ext_nightTempCount= s_prefs.getFloat("ext_ntc",  0);
    s_ext_maxTempC      = s_prefs.getFloat("ext_max",  -999.0f);
    s_ext_minTempC      = s_prefs.getFloat("ext_min",   999.0f);

    flowLoadFromPrefs(s_prefs);

    s_accumDay      = savedDay;
    s_prefs.end();

    Serial.printf("[Daily] NVS: loaded %d samples for day %d\n",
        s_totalSamples, s_accumDay);
}

void dailyStatsLoop()
{
    dailyStatsUpdate(
        t_airTemp,
        t_humidity,
        t_lux,
        t_extTemp
    );

    midnightReset();
}