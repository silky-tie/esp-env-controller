# Botanicode Firmware

## Project Structure

```
greenhouse/
├── main.cpp                    ← setup() + loop() only.
├── appGlobals.h                ← Shared types, externs, enums
│
├── config/
│   ├── credentials.h           ← WiFi / MQTT credentials
│   ├── pins.h                  ← All pin assignments
│   └── timings.h               ← All timing constants
│
├── sensors/
│   ├── SensorRegistry.h/.cpp   ← Sensor slot system + supervisor loop
│   ├── sensor_BME280.h/.cpp    ← BME280 driver (temp/hum/pressure)
│   └── sensor_soil.h/.cpp      ← Soil moisture (analog) — STUBBED
│
├── health/
│   ├── HealthMonitor.h/.cpp    ← Rule engine: sensor fault → health state
│   └── GreenhouseHealth.h/.cpp ← High-level greenhouse health aggregation
│
├── outputs/
│   ├── relay/
│   │   └── relay.h/.cpp        ← Relay/solenoid control
│   └── lcd/
│       └── lcd.h/.cpp          
│
└── service/
    ├── events/
    │   └── events.h            ← Event enum + eventToString()
    ├── mqtt/
    │   └── mqtt.h/.cpp         ← MQTT publish/subscribe
    └── web/
        ├── webpage.h/.cpp      ← AsyncWebServer handler
        └── htmlTemplate.h      ← Inline HTML
```

## Adding a New Sensor (pattern)

1. Create `sensors/sensor_MYNAME.h/.cpp`
2. Implement `setupMYNAME()`, `readMYNAME(SensorSlot&)`
3. In `main.cpp`: add a `SensorSlot` to `sensorSlots[]`
4. Optionally add a `HealthRule` to `healthRules[]`
5. Nothing else changes.

## Adding a link to webpage (e.g. Grafana) without hardcoding
1. Add to config/appConfig.h in AppConfig struct
    char grafanaUrl[128];
2. appConfig.cpp
    In cfgDefaults():
    ```cppstrlcpy(cfg.grafanaUrl, "http://192.168.1.x:3000/d/espbotanic-v1", sizeof(cfg.grafanaUrl));```
    In cfgLoad():
    ```cppprefs.getString("grafana_url", cfg.grafanaUrl, sizeof(cfg.grafanaUrl));```
    In cfgSave():
    ```cppprefs.putString("grafana_url", cfg.grafanaUrl);```
3. service/web/settingsPage.cpp
    For the box to input the link:
    ```
    <h3>Links</h3>
    <div class="field"><label>Grafana URL</label>
     <input type="text" name="grafana_url" value="%GRAFANA_URL%" maxlength="127"
         placeholder="http://192.168.1.x:3000/d/espbotanic-v1"></div>
    ```

    In handleSettingsGet():
    ```cpphtml.replace("%GRAFANA_URL%", String(appCfg.grafanaUrl));```
    In handleSettingsSave():
    ```cppString gurl = getS("grafana_url");
    if (gurl.length()) strlcpy(appCfg.grafanaUrl, gurl.c_str(), sizeof(appCfg.grafanaUrl));```

4. service/web/htmlTemplate.h
    In location 
    ```<a href="%GRAFANA_URL%" target="_blank" class="settings-link">Grafana &#8599;</a>```
5. And then to manage the URL in service/web/webpage.cpp
    in handleDashboard():
    ```html.replace("%GRAFANA_URL%", String(appCfg.grafanaUrl));```

