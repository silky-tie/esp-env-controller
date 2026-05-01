#include "sensor_DS18B20.h"
#include "config/pins.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

static OneWire           oneWire(ONE_WIRE_BUS);
static DallasTemperature ds(&oneWire);

void ds18Setup() {
    ds.begin();
    ds.setResolution(12);
    ds.setWaitForConversion(false);  // non-blocking — don't hang loop()
    Serial.printf("[DS18B20] %d device(s) on bus\n", ds.getDeviceCount());
}

bool ds18ReadByAddr(SensorSlot& slot, const uint8_t addr[8]) {
    DeviceAddress da;
    memcpy(da, addr, 8);

    ds.requestTemperaturesByAddress(da);
    delay(750);
    float t = ds.getTempC(da);

    if (t == DEVICE_DISCONNECTED_C || isnan(t) || t < -55.0f || t > 125.0f)
        return false;

    slot.value = t;
    return true;
}

uint8_t ds18ScanBus(uint8_t addrs[][8], uint8_t maxDevices) {
    ds.begin();   // re-enumerate
    uint8_t found = 0;
    uint8_t count = ds.getDeviceCount();
    for (uint8_t i = 0; i < count && i < maxDevices; i++) {
        DeviceAddress da;
        if (ds.getAddress(da, i))
            memcpy(addrs[found++], da, 8);
    }
    return found;
}

void ds18AddrToStr(const uint8_t addr[8], char* out, size_t outLen) {
    snprintf(out, outLen,
        "%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X",
        addr[0], addr[1], addr[2], addr[3],
        addr[4], addr[5], addr[6], addr[7]);
}

bool ds18StrToAddr(const char* str, uint8_t addr[8]) {
    unsigned int b[8];
    if (sscanf(str, "%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X",
               &b[0],&b[1],&b[2],&b[3],&b[4],&b[5],&b[6],&b[7]) != 8)
        return false;
    for (int i = 0; i < 8; i++) addr[i] = (uint8_t)b[i];
    return true;
}