#include "lcd.h"
#include "config/pins.h"
#include "config/appConfig.h"
#include "appGlobals.h"
#include "sensors/sensor_BH1750.h"
#include "output/relay.h"
#include "output/wateringQueue.h"
#include "health/envController.h"
#include <LiquidCrystal_I2C.h>
#include <Wire.h>

// ── Hardware ──────────────────────────────────────────────────
static LiquidCrystal_I2C lcd(LCD_I2C_ADDR, 16, 2);

// ── Page definitions ──────────────────────────────────────────
enum class LcdPage : uint8_t {
    INDOOR,         // Air temp + humidity
    OUTDOOR,        // Ext temp + lux level
    ENV_STATE,      // Environment state + pressure
    ZONE_0,         // Zone 0 — soil or humidity
    ZONE_1,
    ZONE_2,
    ZONE_3,
    PAGE_COUNT
};

// How long each page shows before auto-advancing (ms)
static const uint32_t PAGE_DWELL_MS = 4000;

// ── State ─────────────────────────────────────────────────────
static LcdPage   s_page          = LcdPage::INDOOR;
static uint32_t  s_pageEnteredAt = 0;
static bool      s_dirty         = true;   // force redraw on next loop

// Confirmation dialog state
enum class LcdDialog : uint8_t { NONE, WATER_CONFIRM };
static LcdDialog s_dialog       = LcdDialog::NONE;
static uint8_t   s_dialogZone   = 0;

// ── Button state ──────────────────────────────────────────────
struct BtnState {
    bool     last     = HIGH;
    uint32_t downAt   = 0;
};
static BtnState s_btn1, s_btn2;

enum class BtnEvt : uint8_t { NONE, SHORT, LONG };

static BtnEvt readBtn(BtnState& b, uint8_t pin) {
    bool cur = digitalRead(pin);
    BtnEvt evt = BtnEvt::NONE;

    if (b.last == HIGH && cur == LOW)       b.downAt = millis();   // pressed
    if (b.last == LOW  && cur == HIGH) {    // released
        uint32_t dur = millis() - b.downAt;
        if      (dur >= 1500) evt = BtnEvt::LONG;
        else if (dur >= 60)   evt = BtnEvt::SHORT;
    }
    b.last = cur;
    return evt;
}

// ── Page helpers ──────────────────────────────────────────────
static void fmtTemp(char* buf, float v) {
    if (isnan(v)) snprintf(buf, 8, "  ---");
    else          snprintf(buf, 8, "%5.1f", v);
}

static void fmtPct(char* buf, float v) {
    if (isnan(v)) snprintf(buf, 6, "---");
    else          snprintf(buf, 6, "%3.0f%%", v);
}

// Right-pad string to width w
static String pad(String s, uint8_t w) {
    while (s.length() < w) s += ' ';
    return s.substring(0, w);
}

// ── Render a page ─────────────────────────────────────────────
static void renderPage(LcdPage p) {
    char r1[17], r2[17];   // 16 chars + null

    switch (p) {

    case LcdPage::INDOOR: {
        char t[8], h[6];
        fmtTemp(t, t_airTemp);
        fmtPct(h, t_humidity);
        snprintf(r1, sizeof(r1), "Indoor  %s%cC", t, 0xDF);  // 0xDF = degree symbol
        snprintf(r2, sizeof(r2), "Humidity    %s", h);
        break;
    }

    case LcdPage::OUTDOOR: {
        char t[8];
        fmtTemp(t, t_extTemp);
        // Lux level string, capped to 8 chars
        const char* ll = luxLevelStr((LuxLevel)t_luxLevel);
        snprintf(r1, sizeof(r1), "Outdoor %s%cC", t, 0xDF);
        snprintf(r2, sizeof(r2), "Light %-10s", ll);
        break;
    }

    case LcdPage::ENV_STATE: {
        // env state from envController
        extern GHEnvState envGetState();
        const char* es = envStateStr(envGetState());
        char p[7]; snprintf(p, sizeof(p), "%4.0f", isnan(t_pressure) ? 0 : t_pressure);
        snprintf(r1, sizeof(r1), "State %-10s", es);
        snprintf(r2, sizeof(r2), "Press  %shPa", p);
        break;
    }

    case LcdPage::ZONE_0:
    case LcdPage::ZONE_1:
    case LcdPage::ZONE_2:
    case LcdPage::ZONE_3: {
        uint8_t zi = (uint8_t)p - (uint8_t)LcdPage::ZONE_0;
        if (!appCfg.zones[zi].relayEnabled && !appCfg.zones[zi].soilEnabled) {
            snprintf(r1, sizeof(r1), "Zone %d", zi + 1);
            snprintf(r2, sizeof(r2), "Not configured  ");
            break;
        }
        // Zone name
        const char* nm = strlen(appCfg.zones[zi].name)
                       ? appCfg.zones[zi].name : "Zone ";
        snprintf(r1, sizeof(r1), "%-11s %s", nm,
                 relayStateStrByZone(zi));

        // Second line — soil or humidity depending on role
        if (appCfg.zones[zi].role == ZoneRole::MIST) {
            char h[6]; fmtPct(h, t_humidity);
            snprintf(r2, sizeof(r2), "Humidity    %s", h);
        } else if (appCfg.zones[zi].soilEnabled) {
            char s[6]; fmtPct(s, t_soilMoisture[zi]);
            snprintf(r2, sizeof(r2), "Soil        %s", s);
        } else {
            snprintf(r2, sizeof(r2), "Relay only      ");
        }
        break;
    }

    default:
        snprintf(r1, sizeof(r1), "ESP-Botanic     ");
        snprintf(r2, sizeof(r2), "                ");
        break;
    }

    lcd.setCursor(0, 0); lcd.print(r1);
    lcd.setCursor(0, 1); lcd.print(r2);
}

static void renderDialog(LcdDialog d) {
    if (d == LcdDialog::WATER_CONFIRM) {
        const char* nm = strlen(appCfg.zones[s_dialogZone].name)
                       ? appCfg.zones[s_dialogZone].name : "Zone";
        char r1[17], r2[17];
        snprintf(r1, sizeof(r1), "Water %-10s", nm);
        snprintf(r2, sizeof(r2), "[1]Yes    [2]No ");
        lcd.setCursor(0, 0); lcd.print(r1);
        lcd.setCursor(0, 1); lcd.print(r2);
    }
}

// ── Advance to next visible page ──────────────────────────────
static LcdPage nextPage(LcdPage cur) {
    uint8_t n = (uint8_t)cur;
    for (uint8_t attempt = 0; attempt < (uint8_t)LcdPage::PAGE_COUNT; attempt++) {
        n = (n + 1) % (uint8_t)LcdPage::PAGE_COUNT;
        // Skip zone pages for unconfigured zones
        if (n >= (uint8_t)LcdPage::ZONE_0 && n <= (uint8_t)LcdPage::ZONE_3) {
            uint8_t zi = n - (uint8_t)LcdPage::ZONE_0;
            if (!appCfg.zones[zi].relayEnabled && !appCfg.zones[zi].soilEnabled)
                continue;
        }
        return (LcdPage)n;
    }
    return LcdPage::INDOOR;
}

// ── Check if current page is a zone page ──────────────────────
static int8_t pageZoneIdx(LcdPage p) {
    if (p >= LcdPage::ZONE_0 && p <= LcdPage::ZONE_3)
        return (int8_t)p - (int8_t)LcdPage::ZONE_0;
    return -1;
}

// ── Public API ────────────────────────────────────────────────
bool lcdSetup() {
    pinMode(PIN_BTN_1, INPUT_PULLUP);
    pinMode(PIN_BTN_2, INPUT_PULLUP);

    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.setCursor(0, 0); lcd.print("ESP-Botanic");
    lcd.setCursor(0, 1); lcd.print("Starting...");

    s_pageEnteredAt = millis();
    Serial.println("[LCD] OK");
    return true;
}

void loopLCD() {
    uint32_t now = millis();

    // ── Read buttons ─────────────────────────────────────────
    BtnEvt e1 = readBtn(s_btn1, PIN_BTN_1);
    BtnEvt e2 = readBtn(s_btn2, PIN_BTN_2);

    // ── Dialog active ─────────────────────────────────────────
    if (s_dialog != LcdDialog::NONE) {
        if (e1 == BtnEvt::SHORT) {
            // Confirm — start watering
            relaySetOn(s_dialogZone, "lcd_manual");
            s_dialog  = LcdDialog::NONE;
            s_dirty   = true;
        }
        if (e2 == BtnEvt::SHORT) {
            // Cancel
            s_dialog  = LcdDialog::NONE;
            s_dirty   = true;
        }
        if (s_dirty) { renderDialog(s_dialog); s_dirty = false; }
        // Dialogs also time out after 10s with no input
        if (now - s_pageEnteredAt > 10000) {
            s_dialog = LcdDialog::NONE;
            s_dirty  = true;
        }
        return;
    }

    // ── Normal navigation ─────────────────────────────────────

    // Button 2 — skip to next page immediately
    if (e2 == BtnEvt::SHORT) {
        s_page          = nextPage(s_page);
        s_pageEnteredAt = now;
        s_dirty         = true;
    }

    // Button 1 on a zone page — offer water/action
    if (e1 == BtnEvt::SHORT) {
        int8_t zi = pageZoneIdx(s_page);
        if (zi >= 0 && appCfg.zones[zi].relayEnabled) {
            if (relayIsOnByZone(zi)) {
                // Relay is on — offer to stop
                relaySetOff(zi, "lcd_manual");
                s_dirty = true;
            } else {
                // Relay is off — offer to start
                s_dialogZone    = (uint8_t)zi;
                s_dialog        = LcdDialog::WATER_CONFIRM;
                s_pageEnteredAt = now;
                s_dirty         = true;
            }
        }
    }

    // Long press button 1 — force redraw / return to page 1
    if (e1 == BtnEvt::LONG) {
        s_page          = LcdPage::INDOOR;
        s_pageEnteredAt = now;
        s_dirty         = true;
    }

    // Auto-advance on dwell timeout
    if (now - s_pageEnteredAt >= PAGE_DWELL_MS) {
        s_page          = nextPage(s_page);
        s_pageEnteredAt = now;
        s_dirty         = true;
    }

    // Redraw if needed
    if (s_dirty) {
        renderPage(s_page);
        s_dirty = false;
    }

    // Live sensor values change — refresh display every second
    // without resetting the dwell timer
    static uint32_t s_lastRefresh = 0;
    if (now - s_lastRefresh >= 1000) {
        renderPage(s_page);
        s_lastRefresh = now;
    }
}

void lcdNotifyWateringStart(uint8_t zone) {
    // Jump to the zone page so user sees it start
    if (zone < 4) {
        s_page          = (LcdPage)((uint8_t)LcdPage::ZONE_0 + zone);
        s_pageEnteredAt = millis();
        s_dirty         = true;
    }
}

void lcdNotifyWateringEnd(uint8_t zone) {
    s_dirty = true;   // refresh current page to show relay OFF
}