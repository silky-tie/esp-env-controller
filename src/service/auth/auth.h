#pragma once

#include <ESPAsyncWebServer.h>

bool requireAdmin(AsyncWebServerRequest *req);
bool requireTaskAccess(AsyncWebServerRequest *req);
