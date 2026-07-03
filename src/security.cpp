#include "security.h"

#include <ESPAsyncWebServer.h>
#include <Preferences.h>
#include <esp_system.h>

namespace
{
String password;
String token;
const String username = "admin";
const String defaultPassword = "peustatus";
Preferences preferences;

String hex32(uint32_t value)
{
    char output[9];
    snprintf(output, sizeof(output), "%08lX", static_cast<unsigned long>(value));
    return String(output);
}
}

void initSecurity()
{
    preferences.begin("peu-security", false);
    password = preferences.getString("password", defaultPassword);

    token = hex32(esp_random()) + hex32(esp_random()) +
            hex32(esp_random()) + hex32(esp_random());
}

const String &adminUser()
{
    return username;
}

const String &adminPassword()
{
    return password;
}

const String &csrfToken()
{
    return token;
}

bool isDefaultAdminPassword()
{
    return password == defaultPassword;
}

bool setAdminPassword(const String &newPassword, String &error)
{
    String cleaned = newPassword;
    cleaned.trim();

    if (cleaned.length() < 8 || cleaned.length() > 32)
    {
        error = "A senha deve ter entre 8 e 32 caracteres";
        return false;
    }

    for (size_t index = 0; index < cleaned.length(); ++index)
    {
        unsigned char character = cleaned[index];
        if (character < 33 || character > 126)
        {
            error = "Use apenas caracteres ASCII sem espacos";
            return false;
        }
    }

    if (cleaned == password)
    {
        error = "A nova senha deve ser diferente da atual";
        return false;
    }

    password = cleaned;
    preferences.putString("password", password);
    token = hex32(esp_random()) + hex32(esp_random()) +
            hex32(esp_random()) + hex32(esp_random());
    return true;
}

void resetSecurityConfig()
{
    preferences.remove("password");
    password = defaultPassword;
}

bool requireAuthentication(AsyncWebServerRequest *request)
{
    if (request->authenticate(
            username.c_str(),
            password.c_str(),
            "Peu Status"))
        return true;

    request->requestAuthentication("Peu Status", true);
    return false;
}

bool requireProtectedRequest(AsyncWebServerRequest *request)
{
    if (!requireAuthentication(request))
        return false;

    if (!request->hasHeader("X-CSRF-Token") ||
        request->getHeader("X-CSRF-Token")->value() != token)
    {
        request->send(
            403,
            "application/json",
            "{\"ok\":false,\"error\":\"Token de seguranca invalido\"}");
        return false;
    }

    return true;
}
