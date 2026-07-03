#pragma once
#include <Arduino.h>

void initDeviceConfig();
const String &deviceName();
const String &deviceHostname();
bool setDeviceName(const String &name, String &error);
void resetDeviceConfig();
