#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

void initManagedClient();
void loopManagedClient();
bool managedConfigured();
bool managedLinked();
String managedPortalUrl();
String managedPairingCode();
const char *managedConnectionState();
void fillManagedDiagnostics(JsonObject object);
bool configureManagedPortal(
    const String &portalUrl,
    const String &caCertificate,
    String &error);
void resetManagedLink();
void resetManagedConfig();
