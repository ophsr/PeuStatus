#include "security.h"

#include <ESPAsyncWebServer.h>
#include <esp_system.h>

namespace
{
String password;
String token;
const String username = "admin";

String hex32(uint32_t value)
{
    char output[9];
    snprintf(output, sizeof(output), "%08lX", static_cast<unsigned long>(value));
    return String(output);
}
}

void initSecurity()
{
    // Credencial simples para um painel local. A autenticação Digest evita
    // transmitir a senha diretamente e o token CSRF protege ações mutáveis.
    password = "peustatus";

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
