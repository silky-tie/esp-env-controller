#pragma once
#include <ESPAsyncWebServer.h>

// Settings page — accessible from the running dashboard at /settings
// Allows editing thresholds and zone names without reflashing or entering AP mode.
// Saves to NVS on POST. Distinct from the first-run setup portal.

void setupSettingsHandler(AsyncWebServer& server);