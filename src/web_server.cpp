#include "web_server.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <AsyncJson.h>
#include <ESPAsyncWebServer.h>
#include <Update.h>
#include <WiFi.h>
#include <atomic>
#include <esp_app_format.h>

#include "diagnostics.h"
#include "device_config.h"
#include "display.h"
#include "managed_client.h"
#include "product_mode.h"
#include "security.h"
#include "status.h"
#include "web.h"

namespace
{
AsyncWebServer server(80);
AsyncEventSource events("/events");
std::atomic<SystemAction> pendingAction{SystemAction::NONE};
std::atomic_uint32_t eventId{0};
std::atomic_bool otaBusy{false};
std::atomic_ulong otaLastActivity{0};
constexpr unsigned long OTA_UPLOAD_TIMEOUT_MS = 300000;
bool initialized = false;
bool running = false;
unsigned long lastDiagnosticEvent = 0;

struct OtaRequestContext
{
    bool authorized;
    bool owner;
    bool failed;
    bool headerValidated;
    uint16_t responseCode;
    uint8_t lastProgress;
    size_t bytesWritten;
};

bool hasValidProtection(AsyncWebServerRequest *request)
{
    return isAuthenticated(request) &&
           request->hasHeader("X-CSRF-Token") &&
           request->getHeader("X-CSRF-Token")->value() == csrfToken();
}

bool requireLocalAdministration(AsyncWebServerRequest *request)
{
    if (!requireProtectedRequest(request))
        return false;
    if (!isManagedMode())
        return true;

    request->send(
        403,
        "application/json",
        "{\"ok\":false,\"error\":\"Configuracao controlada pelo portal\"}");
    return false;
}

void sendJson(AsyncWebServerRequest *request, JsonDocument &document, int code = 200)
{
    String body;
    serializeJson(document, body);
    AsyncWebServerResponse *response =
        request->beginResponse(code, "application/json", body);
    response->addHeader("Cache-Control", "no-store");
    response->addHeader("X-Content-Type-Options", "nosniff");
    request->send(response);
}

void sendHtml(AsyncWebServerRequest *request, const char *html)
{
    AsyncWebServerResponse *response =
        request->beginResponse(200, "text/html; charset=utf-8", html);
    response->addHeader("Cache-Control", "no-store");
    response->addHeader("X-Content-Type-Options", "nosniff");
    response->addHeader("X-Frame-Options", "DENY");
    response->addHeader("Referrer-Policy", "no-referrer");
    response->addHeader(
        "Content-Security-Policy",
        "default-src 'self'; style-src 'unsafe-inline'; "
        "script-src 'unsafe-inline'; connect-src 'self'; "
        "img-src 'self' data:; object-src 'none'; frame-ancestors 'none'");
    request->send(response);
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

    SystemAction expected = SystemAction::NONE;
    if (!pendingAction.compare_exchange_strong(expected, action))
    {
        request->send(
            409,
            "application/json",
            "{\"ok\":false,\"error\":\"Outra acao esta em andamento\"}");
        return;
    }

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

    server.on("/login", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if (isAuthenticated(request))
        {
            AsyncWebServerResponse *response = request->beginResponse(302, "text/plain", "Ja autenticado");
            response->addHeader("Location", "/");
            response->addHeader("Cache-Control", "no-store");
            request->send(response);
            return;
        }
        sendHtml(request, login_html);
    });

    auto &loginPost = server.on(
        "/api/login",
        HTTP_POST,
        [](AsyncWebServerRequest *request, JsonVariant &json)
        {
            if (!json.is<JsonObject>() ||
                !json["user"].is<const char *>() ||
                !json["password"].is<const char *>())
            {
                request->send(400, "application/json", "{\"ok\":false,\"error\":\"JSON invalido\"}");
                return;
            }

            if (!validateAdminLogin(json["user"].as<String>(), json["password"].as<String>()))
            {
                request->send(401, "application/json", "{\"ok\":false,\"error\":\"Usuario ou senha invalidos\"}");
                return;
            }

            JsonDocument document;
            document["ok"] = true;
            document["csrf"] = csrfToken();
            String body;
            serializeJson(document, body);
            AsyncWebServerResponse *response = request->beginResponse(200, "application/json", body);
            response->addHeader("Cache-Control", "no-store");
            response->addHeader("X-Content-Type-Options", "nosniff");
            addSessionCookie(response);
            request->send(response);
        });
    loginPost.setMaxContentLength(160);

    server.on("/api/logout", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!requireProtectedRequest(request))
            return;
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", "{\"ok\":true}");
        response->addHeader("Cache-Control", "no-store");
        addLogoutCookie(response);
        request->send(response);
    });

    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if (!requireAuthentication(request))
            return;
        sendHtml(request, index_html);
    });

    server.on(
        "/settings",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            if (!requireAuthentication(request))
                return;
            sendHtml(request, settings_html);
        });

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
            if (!requireAuthentication(request))
                return;
            JsonDocument document;
            document["csrf"] = csrfToken();
            document["user"] = adminUser();
            document["default_password"] = isDefaultAdminPassword();
            sendJson(request, document);
        });

    auto &statusGet = server.on(
        "/api/status",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            if (!requireAuthentication(request))
                return;
            JsonDocument document;
            document["status"] = getStatusKey();
            document["label"] = getStatusLabel();
            sendJson(request, document);
        });

    auto &diagnosticsGet = server.on(
        "/api/diagnostics",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            if (!requireAuthentication(request))
                return;
            JsonDocument document;
            fillDiagnostics(document.to<JsonObject>());
            sendJson(request, document);
        });

    auto &configGet = server.on(
        "/api/config",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            if (!requireAuthentication(request))
                return;
            JsonDocument document;
            document["device_name"] = deviceName();
            document["hostname"] = deviceHostname();
            document["url"] = "http://" + deviceHostname() + ".local";
            document["product_mode"] = productModeName();
            document["local_admin_limited"] = isManagedMode();
            sendJson(request, document);
        });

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
            if (!requireLocalAdministration(request))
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

    auto &passwordPost = server.on(
        "/api/security/password",
        HTTP_POST,
        [](AsyncWebServerRequest *request, JsonVariant &json)
        {
            if (!requireProtectedRequest(request))
                return;

            if (!json.is<JsonObject>() ||
                !json["new_password"].is<const char *>())
            {
                request->send(
                    400,
                    "application/json",
                    "{\"ok\":false,\"error\":\"Nova senha ausente\"}");
                return;
            }

            String error;
            if (!setAdminPassword(json["new_password"].as<String>(), error))
            {
                JsonDocument document;
                document["ok"] = false;
                document["error"] = error;
                sendJson(request, document, 422);
                return;
            }

            JsonDocument document;
            document["ok"] = true;
            document["message"] = "Senha alterada; dispositivo reiniciando";
            sendJson(request, document);
            pendingAction.store(SystemAction::RESTART);
        });
    passwordPost.setMaxContentLength(128);

    auto &managedGet = server.on(
        "/api/managed",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            JsonDocument document;
            document["enabled"] = isManagedMode();
            document["configured"] = managedConfigured();
            document["linked"] = managedLinked();
            document["state"] = managedConnectionState();
            document["portal_url"] = managedPortalUrl();
            document["pairing_code"] = managedPairingCode();
            sendJson(request, document);
        });
    managedGet.setAuthentication(
        adminUser(),
        adminPassword(),
        AsyncAuthType::AUTH_DIGEST);

    auto &managedPost = server.on(
        "/api/managed",
        HTTP_POST,
        [](AsyncWebServerRequest *request, JsonVariant &json)
        {
            if (!requireProtectedRequest(request))
                return;
            if (!isManagedMode())
            {
                request->send(
                    404,
                    "application/json",
                    "{\"ok\":false,\"error\":\"Modo managed desativado\"}");
                return;
            }
            if (!json.is<JsonObject>() ||
                !json["portal_url"].is<const char *>() ||
                !json["ca_certificate"].is<const char *>())
            {
                request->send(
                    400,
                    "application/json",
                    "{\"ok\":false,\"error\":\"URL e certificado CA obrigatorios\"}");
                return;
            }

            String error;
            if (!configureManagedPortal(
                    json["portal_url"].as<String>(),
                    json["ca_certificate"].as<String>(),
                    error))
            {
                JsonDocument document;
                document["ok"] = false;
                document["error"] = error;
                sendJson(request, document, 422);
                return;
            }

            JsonDocument document;
            document["ok"] = true;
            document["pairing_code"] = managedPairingCode();
            document["message"] = "Portal salvo; aguardando vinculo";
            sendJson(request, document);
        });
    managedPost.setMaxContentLength(6144);

    server.on(
        "/api/managed/unlink",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!requireProtectedRequest(request))
                return;
            if (!isManagedMode())
            {
                request->send(404);
                return;
            }
            resetManagedLink();
            JsonDocument document;
            document["ok"] = true;
            document["pairing_code"] = managedPairingCode();
            sendJson(request, document);
        });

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
            if (!requireLocalAdministration(request))
                return;

            OtaRequestContext *context =
                static_cast<OtaRequestContext *>(request->_tempObject);
            bool ok =
                context &&
                context->authorized &&
                context->owner &&
                !context->failed &&
                !Update.hasError();
            Serial.printf("[OTA Web] Request handler: auth=%d owner=%d failed=%d error=%d\n",
                context ? context->authorized : 0,
                context ? context->owner : 0,
                context ? context->failed : 0,
                Update.hasError());
            request->send(
                ok ? 200 : (context && context->responseCode
                    ? context->responseCode
                    : 500),
                "application/json",
                ok
                    ? "{\"ok\":true,\"message\":\"Firmware instalado\"}"
                    : "{\"ok\":false,\"error\":\"Falha na atualizacao\"}");

            if (ok)
                pendingAction.store(SystemAction::RESTART);
        },
        [](AsyncWebServerRequest *request,
           const String &filename,
           size_t index,
           uint8_t *data,
           size_t len,
           bool final)
        {
            if (index == 0)
            {
                OtaRequestContext *context =
                    static_cast<OtaRequestContext *>(
                        calloc(1, sizeof(OtaRequestContext)));
                request->_tempObject = context;

                if (!context)
                    return;

                context->authorized =
                    !isManagedMode() && hasValidProtection(request);
                context->responseCode = 500;
                context->lastProgress = 255;
                bool expected = false;
                otaLastActivity.store(millis());
                context->owner =
                    context->authorized &&
                    otaBusy.compare_exchange_strong(expected, true);
                context->failed = !context->owner;

                if (!context->owner)
                {
                    Serial.println("[OTA Web] Upload rejeitado: OTA ocupada ou sem autorizacao");
                    return;
                }

                Serial.printf("[OTA Web] Recebendo %s\n", filename.c_str());
                String lowerFilename = filename;
                lowerFilename.toLowerCase();
                size_t maximumSize = ESP.getFreeSketchSpace();
                if (!lowerFilename.endsWith(".bin"))
                {
                    context->failed = true;
                    context->responseCode = 422;
                    Serial.println("[OTA Web] Arquivo rejeitado: extensao invalida");
                }
                else if (request->contentLength() > maximumSize + 4096)
                {
                    context->failed = true;
                    context->responseCode = 413;
                    Serial.println("[OTA Web] Arquivo rejeitado: tamanho excedido");
                }
                else
                {
                    context->failed = !Update.begin(maximumSize);
                }

                if (context->failed)
                {
                    if (!context->responseCode || context->responseCode == 500)
                        Serial.println("[OTA Web] Update.begin falhou");
                    otaBusy.store(false);
                    return;
                }

                drawOtaProgress(0);
            }

            OtaRequestContext *context =
                static_cast<OtaRequestContext *>(request->_tempObject);
            if (!context || !context->owner)
                return;

            otaLastActivity.store(millis());
            if (!context->failed && !context->headerValidated)
            {
                if (len < sizeof(esp_image_header_t))
                {
                    context->failed = true;
                    context->responseCode = 422;
                }
                else
                {
                    const esp_image_header_t *header =
                        reinterpret_cast<const esp_image_header_t *>(data);
                    context->headerValidated =
                        header->magic == ESP_IMAGE_HEADER_MAGIC &&
                        header->chip_id == ESP_CHIP_ID_ESP32S3;
                    if (!context->headerValidated)
                    {
                        context->failed = true;
                        context->responseCode = 422;
                        Serial.println("[OTA Web] Imagem nao pertence ao ESP32-S3");
                    }
                }
            }

            if (!context->failed && Update.write(data, len) != len)
            {
                context->failed = true;
                Serial.println("[OTA Web] Falha ao gravar chunk OTA");
            }
            else if (!context->failed)
            {
                context->bytesWritten += len;
            }

            size_t total = request->contentLength();
            if (total && !context->failed)
            {
                uint8_t progress = min(
                    static_cast<size_t>(100),
                    (index + len) * 100 / total);
                if (progress != context->lastProgress)
                {
                    context->lastProgress = progress;
                    drawOtaProgress(progress);
                }
            }

            if (final)
            {
                if (!context->failed && context->bytesWritten > 0)
                {
                    bool ok = Update.end(true);
                    context->failed = !ok;
                    Serial.printf("[OTA Web] Update.end %s\n", ok ? "sucesso" : "falhou");
                }
                if (context->failed)
                    Update.abort();
                otaBusy.store(false);
            }
        });

    events.authorizeConnect([](AsyncWebServerRequest *request)
    {
        return isAuthenticated(request);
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
    const unsigned long lastOtaActivity = otaLastActivity.load();
    if (otaBusy.load() &&
        lastOtaActivity != 0 &&
        millis() - lastOtaActivity > OTA_UPLOAD_TIMEOUT_MS)
    {
        Serial.println("[OTA Web] Upload interrompido por timeout");
        Update.abort();
        otaBusy.store(false);
    }

    if (!running || millis() - lastDiagnosticEvent < 5000)
        return;

    lastDiagnosticEvent = millis();
    events.send(diagnosticsEventJson(), "diagnostics", ++eventId, 3000);
}

SystemAction takeSystemAction()
{
    return pendingAction.exchange(SystemAction::NONE);
}

void broadcastStatusUpdate()
{
    broadcastStatus();
}
