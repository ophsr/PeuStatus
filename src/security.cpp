#include "security.h"

#include <ESPAsyncWebServer.h>
#include <Preferences.h>
#include <esp_system.h>

namespace
{
String password;
String csrf;
String session;
const String username = "admin";
const String defaultPassword = "peustatus";
constexpr const char *SESSION_COOKIE = "PEU_SESSION";
Preferences preferences;

String hex32(uint32_t value)
{
    char output[9];
    snprintf(output, sizeof(output), "%08lX", static_cast<unsigned long>(value));
    return String(output);
}

String randomToken()
{
    return hex32(esp_random()) + hex32(esp_random()) +
           hex32(esp_random()) + hex32(esp_random());
}

String cookieValue(AsyncWebServerRequest *request, const char *name)
{
    if (!request->hasHeader("Cookie"))
        return "";

    String cookies = request->getHeader("Cookie")->value();
    String prefix = String(name) + "=";
    int start = cookies.indexOf(prefix);
    if (start < 0)
        return "";

    start += prefix.length();
    int end = cookies.indexOf(';', start);
    if (end < 0)
        end = cookies.length();

    String value = cookies.substring(start, end);
    value.trim();
    return value;
}

void redirectToLogin(AsyncWebServerRequest *request)
{
    AsyncWebServerResponse *response = request->beginResponse(302, "text/plain", "Login necessario");
    response->addHeader("Location", "/login");
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
}
}

void initSecurity()
{
    preferences.begin("peu-security", false);
    password = preferences.getString("password", defaultPassword);
    csrf = randomToken();
    session = randomToken();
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
    return csrf;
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
    csrf = randomToken();
    session = randomToken();
    return true;
}

void resetSecurityConfig()
{
    preferences.remove("password");
    password = defaultPassword;
    csrf = randomToken();
    session = randomToken();
}

bool validateAdminLogin(const String &user, const String &pass)
{
    return user == username && pass == password;
}

bool isAuthenticated(AsyncWebServerRequest *request)
{
    String value = cookieValue(request, SESSION_COOKIE);
    return session.length() > 0 && value == session;
}

void addSessionCookie(AsyncWebServerResponse *response)
{
    String cookie = String(SESSION_COOKIE) + "=" + session +
                    "; Path=/; HttpOnly; SameSite=Strict; Max-Age=604800";
    response->addHeader("Set-Cookie", cookie);
}

void addLogoutCookie(AsyncWebServerResponse *response)
{
    session = randomToken();
    csrf = randomToken();
    response->addHeader(
        "Set-Cookie",
        String(SESSION_COOKIE) + "=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");
}

bool requireAuthentication(AsyncWebServerRequest *request)
{
    if (isAuthenticated(request))
        return true;

    const bool wantsHtml =
        request->method() == HTTP_GET &&
        (!request->hasHeader("Accept") ||
         request->getHeader("Accept")->value().indexOf("text/html") >= 0);

    if (wantsHtml)
    {
        redirectToLogin(request);
    }
    else
    {
        request->send(
            401,
            "application/json",
            "{\"ok\":false,\"error\":\"Login necessario\"}");
    }
    return false;
}

bool requireProtectedRequest(AsyncWebServerRequest *request)
{
    if (!requireAuthentication(request))
        return false;

    if (!request->hasHeader("X-CSRF-Token") ||
        request->getHeader("X-CSRF-Token")->value() != csrf)
    {
        request->send(
            403,
            "application/json",
            "{\"ok\":false,\"error\":\"Token de seguranca invalido\"}");
        return false;
    }

    return true;
}
