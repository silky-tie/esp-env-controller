#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>
#include "config/appConfig.h"
#include "service/task/taskManager.h"


// ── Proxy server details  ───────────────────────────────────────────
// GET http://proxy-server:8766/tasks
// Returns pre-filtered, pre-sorted minimal JSON array:
// [{"id":2,"title":"...","due":"21 Jun 2026","days":-2,
//   "state":"overdue","repeat":7,"priority":"low"}, ...]
//
// All heavy lifting (Vikunja fetch, label filter, date math,
// sorting) done on server. ESP32 just parses a small array.

#define PROXY_TIMEOUT_MS 4000

//debug
extern char     g_vikunjaLastError[96];
extern char     g_vikunjaLastHost[48];
extern uint16_t g_vikunjaLastPort;
extern uint32_t g_vikunjaLastFetchMs;
extern uint16_t g_vikunjaLastHttpCode;
extern uint16_t g_vikunjaLastBodyLen;
extern uint8_t  g_vikunjaLastCount;

void vikunjaSetError(const char* msg);

//debug end

static void parseHostPort(const char* hp, char* host, size_t hl, uint16_t* port) {
    const char* colon = strchr(hp, ':');
    if (colon) {
        size_t len = min((size_t)(colon - hp), hl - 1);
        memcpy(host, hp, len);
        host[len] = '\0';
        *port = (uint16_t)atoi(colon + 1);
    } else {
        strlcpy(host, hp, hl);
        *port = 8766;
    }
}

static TaskState stateFromStr(const char* s) {
    if (strcmp(s, "critical") == 0) return TaskState::CRITICAL;
    if (strcmp(s, "overdue")  == 0) return TaskState::OVERDUE;
    if (strcmp(s, "due")      == 0) return TaskState::DUE;
    return TaskState::PENDING;
}

inline bool vikunjaFetchTasks() {
    g_vikunjaLastFetchMs = millis();
    g_vikunjaLastHttpCode = 0;
    g_vikunjaLastBodyLen = 0;
    g_vikunjaLastCount = 0;
    vikunjaSetError("fetch started");

    if (WiFi.status() != WL_CONNECTED) {
        vikunjaSetError("wifi not connected");
        return false;
    }

    if (appCfg.vikunjaHost[0] == '\0') {
        vikunjaSetError("proxy host not configured");
        return false;
    }

    char host[48];
    uint16_t port;
    parseHostPort(appCfg.vikunjaHost, host, sizeof(host), &port);

    strlcpy(g_vikunjaLastHost, host, sizeof(g_vikunjaLastHost));
    g_vikunjaLastPort = port;

    WiFiClient client;
    client.setTimeout(PROXY_TIMEOUT_MS / 1000); // seconds, not ms, in many Arduino APIs

    vikunjaSetError("connecting");

    if (!client.connect(host, port)) {
        vikunjaSetError("proxy connect failed");
        client.stop();
        return false;
    }

    vikunjaSetError("connected");

    client.printf(
        "GET /tasks HTTP/1.1\r\n"
        "Host: %s:%u\r\n"
        "Accept: application/json\r\n"
        "Connection: close\r\n"
        "\r\n",
        host,
        port
    );

    vikunjaSetError("request sent");

    String statusLine = client.readStringUntil('\n');
    statusLine.trim();

    if (!statusLine.length()) {
        vikunjaSetError("empty status line");
        client.stop();
        return false;
    }

    int code = 0;
    sscanf(statusLine.c_str(), "HTTP/%*s %d", &code);
    g_vikunjaLastHttpCode = code;

    if (code != 200) {
        vikunjaSetError("http status not 200");
        client.stop();
        return false;
    }

    vikunjaSetError("headers");

    uint32_t start = millis();
    while (millis() - start < PROXY_TIMEOUT_MS) {
        String line = client.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) break;
        delay(0);
    }

    vikunjaSetError("reading body");

    String body;
    start = millis();

    while (millis() - start < PROXY_TIMEOUT_MS) {
        while (client.available()) {
            body += (char)client.read();
            start = millis();
        }

        if (!client.connected()) break;
        delay(1);
    }

    client.stop();

    g_vikunjaLastBodyLen = body.length();

    if (!body.length()) {
        vikunjaSetError("empty response body");
        return false;
    }

    vikunjaSetError("parsing json");

    StaticJsonDocument<2048> doc;
    DeserializationError err = deserializeJson(doc, body);

    if (err) {
        vikunjaSetError(err.c_str());
        return false;
    }

    JsonArray arr = doc.as<JsonArray>();
    VikunjaTask tasks[VIKUNJA_MAX_TASKS];
    uint8_t count = 0;

    for (JsonObject t : arr) {
        if (count >= VIKUNJA_MAX_TASKS) break;

        VikunjaTask& vt = tasks[count];
        vt.id           = t["id"] | 0;
        vt.daysUntilDue = t["days"] | (int32_t)INT32_MAX;
        vt.repeatDays   = t["repeat"] | 0;
        vt.priority     = 0;
        vt.done         = false;
        vt.state        = stateFromStr(t["state"] | "pending");

        strlcpy(vt.title,   t["title"] | "", sizeof(vt.title));
        strlcpy(vt.dueDate, t["due"]   | "", sizeof(vt.dueDate));

        const char* pri = t["priority"] | "low";
        if (strcmp(pri, "high") == 0) {
            vt.priority = 4;
        } else if (strcmp(pri, "medium") == 0) {
            vt.priority = 2;
        } else {
            vt.priority = 0;
        }

        count++;
    }

    vikunjaCacheSet(tasks, count);
    g_vikunjaLastCount = count;
    vikunjaSetError("ok");

    return true;
}


// PATCH /api/v1/tasks/{id} — direct to Vikunja
// vikunjaProjectId field reused to store Vikunja port
// vikunjaHost still stores rowieston proxy — separate
// direct Vikunja address for PATCH. Store as "ip:port" in secrets.
#include "secrets.h"
// secrets.h must also define:
//   #define VIKUNJA_DIRECT_HOST "192.168.1.104"
//   #define VIKUNJA_DIRECT_PORT  3456


inline bool vikunjaMarkDone(uint32_t taskId) {
    if (!taskId) return false;
 
    // Read repeat fields from cache — already fetched by vikunjaFetchTasks()
    uint32_t repeatAfter = 0;
    uint8_t  repeatMode  = 0;
    for (uint8_t i = 0; i < vikunjaCacheCount(); i++) {
        VikunjaTask t = vikunjaCacheGet(i);
        if (t.id == taskId) {
            repeatAfter = (uint32_t)t.repeatDays * 86400;
            repeatMode  = 2;  // tasks are set to repeat_mode 2 (from completion)
            break;
        }
    }
 
    char path[48];
    snprintf(path, sizeof(path), "/api/v1/tasks/%u", taskId);
 
    char payload[96];
    snprintf(payload, sizeof(payload),
        "{\"done\":true,\"repeat_after\":%u,\"repeat_mode\":%u}",
        repeatAfter, repeatMode);
 
    WiFiClient client;
    client.setTimeout(PROXY_TIMEOUT_MS);
    if (!client.connect(VIKUNJA_DIRECT_HOST, VIKUNJA_DIRECT_PORT)) {
        Serial.println("[Vikunja] markDone: connect failed");
        return false;
    }
 
    client.printf(
        "POST %s HTTP/1.1\r\n"
        "Host: " VIKUNJA_DIRECT_HOST "\r\n"
        "Authorization: Bearer " VIKUNJA_API_TOKEN "\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        path, (int)strlen(payload), payload
    );
 
    String statusLine = client.readStringUntil('\n');
    client.stop();
 
    int code = 0;
    sscanf(statusLine.c_str(), "HTTP/%*s %d", &code);
    Serial.printf("[Vikunja] POST task %u repeat_after=%u mode=%u → HTTP %d\n",
                  taskId, repeatAfter, repeatMode, code);
    return (code == 200);
}
