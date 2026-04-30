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

## Phase 1 Bring-Up Order

1. **BME280 only** — Set `ENABLE_SOIL false` in main.cpp. Flash and check WebSerial + webpage.
2. **Add soil sensor** — Set `ENABLE_SOIL true`. One new file, one new health rule.
3. **Add relay** — Already wired, just enable `ENABLE_RELAY true`.
4. **Add LCD** — Phase 2. Set `ENABLE_LCD true`.

## Adding a New Sensor (pattern)

1. Create `sensors/sensor_MYNAME.h/.cpp`
2. Implement `setupMYNAME()`, `readMYNAME(SensorSlot&)`
3. In `main.cpp`: add a `SensorSlot` to `sensorSlots[]`
4. Optionally add a `HealthRule` to `healthRules[]`
5. Nothing else changes.