#pragma once
#include <Arduino.h>

void initDeviceConfig();
String deviceName();
String deviceHostname();
bool setDeviceName(const String &name, String &error);
void resetDeviceConfig();
