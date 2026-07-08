#pragma once
#include <Arduino.h>

class AsyncWebServerRequest;
class AsyncWebServerResponse;

void initSecurity();
const String &adminUser();
const String &adminPassword();
const String &csrfToken();
bool isDefaultAdminPassword();
bool setAdminPassword(const String &newPassword, String &error);
void resetSecurityConfig();
bool validateAdminLogin(const String &user, const String &pass);
bool isAuthenticated(AsyncWebServerRequest *request);
void addSessionCookie(AsyncWebServerResponse *response);
void addLogoutCookie(AsyncWebServerResponse *response);
bool requireAuthentication(AsyncWebServerRequest *request);
bool requireProtectedRequest(AsyncWebServerRequest *request);
