#pragma once
#include <Arduino.h>

class AsyncWebServerRequest;

void initSecurity();
const String &adminUser();
const String &adminPassword();
const String &csrfToken();
bool requireAuthentication(AsyncWebServerRequest *request);
bool requireProtectedRequest(AsyncWebServerRequest *request);

