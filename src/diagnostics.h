#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

#define PEU_FIRMWARE_VERSION "2.0.0"

const char *resetReasonText();
void fillDiagnostics(JsonObject object);

