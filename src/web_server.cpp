#include "web_server.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <AsyncJson.h>
#include <ESPAsyncWebServer.h>
#include <Update.h>
#include <WiFi.h>

#include "diagnostics.h"
#include "device_config.h"
#include "display.h"
#include "security.h"
#include "status.h"
#include "web.h"

namespace
{
AsyncWebServer server(80);
AsyncEventSource events("/events");
volatile SystemAction pendingAction = SystemAction::NONE;
bool initialized = false;
bool running = false;
bool updateFailed = false;
uint32_t eventId = 0;
unsigned long lastDiagnosticEvent = 0;

bool hasValidProtection(AsyncWebServerRequest *request)
{
    return request->authenticate(
               adminUser().c_str(),
               adminPassword().c_str(),
               "Peu Status") &&
           request->hasHeader("X-CSRF-Token") &&
           request->getHeader("X-CSRF-Token")->value() == csrfToken();
}

void sendJson(AsyncWebServerRequest *request, JsonDocument &document, int code = 200)
{
    String body;
    serializeJson(document, body);
    request->send(code, "application/json", body);
}

String statusEventJson()
{
    JsonDocument document;
    document["status"] = getStatusKey();
    document["label"] = getStatusLabel();
    String output;
    serializeJson(document, output);
    return output;
}

String diagnosticsEventJson()
{
    JsonDocument document;
    fillDiagnostics(document.to<JsonObject>());
    String output;
    serializeJson(document, output);
    return output;
}

void broadcastStatus()
{
    events.send(statusEventJson(), "status", ++eventId, 3000);
}

void scheduleAction(
    AsyncWebServerRequest *request,
    SystemAction action,
    const char *message)
{
    if (!requireProtectedRequest(request))
        return;

    if (pendingAction != SystemAction::NONE)
    {
        request->send(
            409,
            "application/json",
            "{\"ok\":false,\"error\":\"Outra acao esta em andamento\"}");
        return;
    }

    pendingAction = action;
    JsonDocument document;
    document["ok"] = true;
    document["message"] = message;
    sendJson(request, document);
}
}

void initWebServer()
{
    if (initialized)
        return;

    initialized = true;

    auto &root = server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        request->send(200, "text/html; charset=utf-8", index_html);
    });
    root.setAuthentication(
        adminUser(),
        adminPassword(),
        AsyncAuthType::AUTH_DIGEST);

    auto &settingsPage = server.on(
        "/settings",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            request->send(200, "text/html; charset=utf-8", settings_html);
        });
    settingsPage.setAuthentication(
        adminUser(),
        adminPassword(),
        AsyncAuthType::AUTH_DIGEST);

    // Endpoint público, somente leitura, para centrais e aplicativos futuros.
    server.on("/status", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        JsonDocument document;
        document["schema_version"] = 1;
        document["status"] = getStatusKey();
        document["status_label"] = getStatusLabel();
        fillDiagnostics(document.as<JsonObject>());

        String body;
        serializeJson(document, body);
        AsyncWebServerResponse *response = request->beginResponse(
            200,
            "application/json",
            body);
        response->addHeader("Access-Control-Allow-Origin", "*");
        response->addHeader("Cache-Control", "no-store");
        request->send(response);
    });

    auto &securityRoute = server.on(
        "/api/security",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            JsonDocument document;
            document["csrf"] = csrfToken();
            document["user"] = adminUser();
            sendJson(request, document);
        });
    securityRoute.setAuthentication(
        adminUser(),
        adminPassword(),
        AsyncAuthType::AUTH_DIGEST);

    auto &statusGet = server.on(
        "/api/status",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            JsonDocument document;
            document["status"] = getStatusKey();
            document["label"] = getStatusLabel();
            sendJson(request, document);
        });
    statusGet.setAuthentication(
        adminUser(),
        adminPassword(),
        AsyncAuthType::AUTH_DIGEST);

    auto &diagnosticsGet = server.on(
        "/api/diagnostics",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            JsonDocument document;
            fillDiagnostics(document.to<JsonObject>());
            sendJson(request, document);
        });
    diagnosticsGet.setAuthentication(
        adminUser(),
        adminPassword(),
        AsyncAuthType::AUTH_DIGEST);

    auto &configGet = server.on(
        "/api/config",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            JsonDocument document;
            document["device_name"] = deviceName();
            document["hostname"] = deviceHostname();
            document["url"] = "http://" + deviceHostname() + ".local";
            sendJson(request, document);
        });
    configGet.setAuthentication(
        adminUser(),
        adminPassword(),
        AsyncAuthType::AUTH_DIGEST);

    auto &statusPost = server.on(
        "/api/status",
        HTTP_POST,
        [](AsyncWebServerRequest *request, JsonVariant &json)
        {
            if (!requireProtectedRequest(request))
                return;

            if (!json.is<JsonObject>() || !json["status"].is<const char *>())
            {
                request->send(
                    400,
                    "application/json",
                    "{\"ok\":false,\"error\":\"JSON invalido\"}");
                return;
            }

            RoomStatus nextStatus;
            if (!parseStatusKey(json["status"].as<String>(), nextStatus))
            {
                request->send(
                    422,
                    "application/json",
                    "{\"ok\":false,\"error\":\"Status invalido\"}");
                return;
            }

            bool changed = setStatus(nextStatus);
            if (changed)
            {
                Serial.printf("[Status] Alterado para %s\n", getStatusLabel());
                drawStatusScreen();
                broadcastStatus();
            }

            JsonDocument document;
            document["ok"] = true;
            document["changed"] = changed;
            document["status"] = getStatusKey();
            sendJson(request, document);
        });
    statusPost.setMaxContentLength(256);

    auto &configPost = server.on(
        "/api/config",
        HTTP_POST,
        [](AsyncWebServerRequest *request, JsonVariant &json)
        {
            if (!requireProtectedRequest(request))
                return;

            if (!json.is<JsonObject>() || !json["device_name"].is<const char *>())
            {
                request->send(
                    400,
                    "application/json",
                    "{\"ok\":false,\"error\":\"Nome ausente\"}");
                return;
            }

            String error;
            if (!setDeviceName(json["device_name"].as<String>(), error))
            {
                JsonDocument document;
                document["ok"] = false;
                document["error"] = error;
                sendJson(request, document, 422);
                return;
            }

            JsonDocument document;
            document["ok"] = true;
            document["device_name"] = deviceName();
            document["hostname"] = deviceHostname();
            document["restart_required"] = true;
            sendJson(request, document);
        });
    configPost.setMaxContentLength(192);

    server.on(
        "/api/wifi/portal",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            scheduleAction(
                request,
                SystemAction::OPEN_WIFI_PORTAL,
                "Portal Wi-Fi sera aberto");
        });

    server.on(
        "/api/wifi/clear",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            scheduleAction(
                request,
                SystemAction::CLEAR_WIFI,
                "Credenciais removidas; reiniciando");
        });

    server.on(
        "/api/restart",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            scheduleAction(
                request,
                SystemAction::RESTART,
                "Dispositivo sera reiniciado");
        });

    server.on(
        "/api/ota",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!requireProtectedRequest(request))
                return;

            bool ok = !updateFailed && !Update.hasError();
            request->send(
                ok ? 200 : 500,
                "application/json",
                ok
                    ? "{\"ok\":true,\"message\":\"Firmware instalado\"}"
                    : "{\"ok\":false,\"error\":\"Falha na atualizacao\"}");

            if (ok)
                pendingAction = SystemAction::RESTART;
        },
        [](AsyncWebServerRequest *request,
           const String &filename,
           size_t index,
           uint8_t *data,
           size_t len,
           bool final)
        {
            if (!hasValidProtection(request))
                return;

            if (index == 0)
            {
                Serial.printf("[OTA Web] Recebendo %s\n", filename.c_str());
                updateFailed = !Update.begin(UPDATE_SIZE_UNKNOWN);
                drawOtaProgress(0);
            }

            if (!updateFailed && Update.write(data, len) != len)
                updateFailed = true;

            size_t total = request->contentLength();
            if (total)
                drawOtaProgress((index + len) * 100 / total);

            if (final && !updateFailed)
                updateFailed = !Update.end(true);
        });

    events.authorizeConnect([](AsyncWebServerRequest *request)
    {
        return request->authenticate(
            adminUser().c_str(),
            adminPassword().c_str(),
            "Peu Status");
    });
    events.onConnect([](AsyncEventSourceClient *client)
    {
        client->send(statusEventJson(), "status", ++eventId, 3000);
        client->send(diagnosticsEventJson(), "diagnostics", ++eventId, 3000);
    });
    server.addHandler(&events);

    server.onNotFound([](AsyncWebServerRequest *request)
    {
        if (!requireAuthentication(request))
            return;
        request->send(404, "application/json", "{\"error\":\"Nao encontrado\"}");
    });
}

void startWebServer()
{
    if (running)
        return;
    server.begin();
    running = true;
    Serial.println("[HTTP] Servidor iniciado na porta 80");
}

void stopWebServer()
{
    if (!running)
        return;
    events.close();
    server.end();
    running = false;
    Serial.println("[HTTP] Servidor interrompido");
}

void loopWebServer()
{
    if (!running || millis() - lastDiagnosticEvent < 5000)
        return;

    lastDiagnosticEvent = millis();
    events.send(diagnosticsEventJson(), "diagnostics", ++eventId, 3000);
}

SystemAction takeSystemAction()
{
    SystemAction action = pendingAction;
    pendingAction = SystemAction::NONE;
    return action;
}

void broadcastStatusUpdate()
{
    broadcastStatus();
}
