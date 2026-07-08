#include "managed_client.h"

#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <ctype.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "device_config.h"
#include "diagnostics.h"
#include "display.h"
#include "product_mode.h"
#include "status.h"
#include "web_server.h"

namespace
{
#ifdef PEU_MODE_MANAGED
Preferences preferences;
SemaphoreHandle_t configMutex = nullptr;
String portalUrl;
String caCertificate;
String deviceToken;
String pairingCode;
std::atomic_bool configured{false};
std::atomic_bool linked{false};
std::atomic_bool taskStarted{false};
std::atomic_ulong lastSuccess{0};
std::atomic<const char *> connectionState{"not_configured"};

constexpr unsigned long ENROLL_INTERVAL_MS = 15000;
constexpr unsigned long HEARTBEAT_INTERVAL_MS = 30000;
constexpr unsigned long COMMAND_INTERVAL_MS = 5000;
constexpr int HTTP_TIMEOUT_MS = 7000;

String createPairingCode()
{
    const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    String result;
    result.reserve(8);
    for (int index = 0; index < 8; ++index)
        result += alphabet[esp_random() % (sizeof(alphabet) - 1)];
    return result;
}

String deviceId()
{
    String id = WiFi.macAddress();
    id.replace(":", "");
    id.toLowerCase();
    return id;
}

bool snapshotConfig(String &url, String &ca, String &token)
{
    if (!configured.load())
        return false;

    xSemaphoreTake(configMutex, portMAX_DELAY);
    url = portalUrl;
    ca = caCertificate;
    token = deviceToken;
    xSemaphoreGive(configMutex);
    return true;
}

bool beginSecureRequest(
    WiFiClientSecure &client,
    HTTPClient &http,
    const String &url,
    const String &ca,
    const String &token)
{
    client.setCACert(ca.c_str());
    client.setHandshakeTimeout(7);
    if (!http.begin(client, url))
        return false;
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Accept", "application/json");
    if (token.length())
        http.addHeader("Authorization", "Bearer " + token);
    return true;
}

String serializeDocument(JsonDocument &document)
{
    String body;
    serializeJson(document, body);
    return body;
}

bool enroll()
{
    String url;
    String ca;
    String token;
    if (!snapshotConfig(url, ca, token) || token.length())
        return false;

    connectionState.store("pairing");
    WiFiClientSecure client;
    HTTPClient http;
    if (!beginSecureRequest(
            client, http, url + "/api/v1/devices/enroll", ca, ""))
        return false;

    JsonDocument request;
    request["device_id"] = deviceId();
    request["pairing_code"] = pairingCode;
    request["firmware_version"] = PEU_FIRMWARE_VERSION;
    request["product_mode"] = productModeName();
    int code = http.POST(serializeDocument(request));
    String response = code > 0 ? http.getString() : "";
    http.end();

    if (code == 202 || code == 404)
        return false;
    if (code != 200)
    {
        connectionState.store("error");
        return false;
    }

    JsonDocument document;
    if (response.length() > 2048 ||
        deserializeJson(document, response) ||
        !document["device_token"].is<const char *>())
    {
        connectionState.store("error");
        return false;
    }

    String newToken = document["device_token"].as<String>();
    if (newToken.length() < 24 || newToken.length() > 256)
    {
        connectionState.store("error");
        return false;
    }

    xSemaphoreTake(configMutex, portMAX_DELAY);
    deviceToken = newToken;
    if (preferences.putString("token", deviceToken) != deviceToken.length())
    {
        deviceToken = "";
        connectionState.store("error");
        xSemaphoreGive(configMutex);
        return false;
    }
    linked.store(true);
    xSemaphoreGive(configMutex);
    connectionState.store("online");
    lastSuccess.store(millis());
    Serial.println("[Managed] Dispositivo vinculado ao portal");
    return true;
}

bool sendHeartbeat()
{
    String url;
    String ca;
    String token;
    if (!snapshotConfig(url, ca, token) || !token.length())
        return false;

    WiFiClientSecure client;
    HTTPClient http;
    if (!beginSecureRequest(
            client, http, url + "/api/v1/devices/" + deviceId() + "/heartbeat",
            ca, token))
    {
        connectionState.store("offline");
        return false;
    }

    JsonDocument request;
    request["schema_version"] = 1;
    request["status"] = getStatusKey();
    fillDiagnostics(request["diagnostics"].to<JsonObject>());
    int code = http.POST(serializeDocument(request));
    http.end();

    if (code == 200 || code == 204)
    {
        connectionState.store("online");
        lastSuccess.store(millis());
        return true;
    }
    if (code == 401 || code == 403)
    {
        resetManagedLink();
        return false;
    }
    connectionState.store("offline");
    return false;
}

bool acknowledgeCommand(
    const String &commandId,
    const char *result,
    const String &message)
{
    String url;
    String ca;
    String token;
    if (!snapshotConfig(url, ca, token) || !token.length())
        return false;

    WiFiClientSecure client;
    HTTPClient http;
    String endpoint = url + "/api/v1/devices/" + deviceId() +
                      "/commands/" + commandId + "/ack";
    if (!beginSecureRequest(client, http, endpoint, ca, token))
        return false;

    JsonDocument request;
    request["result"] = result;
    request["message"] = message;
    int code = http.POST(serializeDocument(request));
    http.end();
    return code == 200 || code == 204;
}

void runManagedUpdate(const String &firmwareUrl, const String &token)
{
    String url;
    String ca;
    String ignored;
    if (!snapshotConfig(url, ca, ignored) ||
        !firmwareUrl.startsWith(url + "/"))
    {
        Serial.println("[Managed] URL OTA fora do portal configurado");
        return;
    }

    WiFiClientSecure client;
    client.setCACert(ca.c_str());
    HTTPUpdate updater(HTTP_TIMEOUT_MS);
    updater.rebootOnUpdate(true);
    updater.onStart([]()
    {
        drawOtaProgress(0);
    });
    updater.onProgress([](int current, int total)
    {
        drawOtaProgress(total > 0 ? current * 100 / total : 0);
    });
    updater.onError([](int error)
    {
        Serial.printf("[Managed] Falha OTA: %d\n", error);
        drawBootStage("FALHA OTA", String(error));
    });
    updater.update(
        client,
        firmwareUrl,
        PEU_FIRMWARE_VERSION,
        [token](HTTPClient *http)
        {
            http->addHeader("Authorization", "Bearer " + token);
        });
}

void applyCommand(JsonObject command)
{
    String id = command["id"] | "";
    String type = command["type"] | "";
    JsonObject payload = command["payload"].as<JsonObject>();
    if (!id.length() || id.length() > 80)
        return;
    for (size_t index = 0; index < id.length(); ++index)
    {
        char character = id[index];
        if (!isalnum(static_cast<unsigned char>(character)) &&
            character != '-' && character != '_')
            return;
    }

    if (type == "set_status")
    {
        RoomStatus status;
        if (!parseStatusKey(payload["status"] | "", status))
        {
            acknowledgeCommand(id, "rejected", "status invalido");
            return;
        }
        bool changed = setStatus(status);
        if (changed)
        {
            drawStatusScreen();
            broadcastStatusUpdate();
        }
        acknowledgeCommand(id, "completed", changed ? "status alterado" : "sem mudanca");
    }
    else if (type == "set_name")
    {
        String error;
        if (!setDeviceName(payload["name"] | "", error))
        {
            acknowledgeCommand(id, "rejected", error);
            return;
        }
        drawStatusScreen();
        if (acknowledgeCommand(id, "completed", "nome alterado; reiniciando"))
        {
            delay(300);
            ESP.restart();
        }
    }
    else if (type == "restart")
    {
        if (acknowledgeCommand(id, "completed", "reiniciando"))
        {
            delay(300);
            ESP.restart();
        }
    }
    else if (type == "update_firmware")
    {
        String firmwareUrl = payload["url"] | "";
        String base;
        String ca;
        String token;
        snapshotConfig(base, ca, token);
        if (!firmwareUrl.startsWith(base + "/"))
        {
            acknowledgeCommand(id, "rejected", "URL OTA invalida");
            return;
        }
        if (acknowledgeCommand(id, "accepted", "atualizacao iniciada"))
            runManagedUpdate(firmwareUrl, token);
    }
    else
    {
        acknowledgeCommand(id, "rejected", "comando desconhecido");
    }
}

bool pollCommands()
{
    String url;
    String ca;
    String token;
    if (!snapshotConfig(url, ca, token) || !token.length())
        return false;

    WiFiClientSecure client;
    HTTPClient http;
    String endpoint = url + "/api/v1/devices/" + deviceId() +
                      "/commands?limit=5";
    if (!beginSecureRequest(client, http, endpoint, ca, token))
        return false;

    int code = http.GET();
    String response = code > 0 ? http.getString() : "";
    http.end();
    if (code == 401 || code == 403)
    {
        resetManagedLink();
        return false;
    }
    if (code != 200 || response.length() > 8192)
        return false;

    JsonDocument document;
    if (deserializeJson(document, response))
        return false;
    JsonArray commands = document["commands"].as<JsonArray>();
    for (JsonObject command : commands)
        applyCommand(command);
    return true;
}

void managedTask(void *)
{
    unsigned long lastEnroll = 0;
    unsigned long lastHeartbeat = 0;
    unsigned long lastCommands = 0;

    while (true)
    {
        unsigned long now = millis();
        if (WiFi.status() == WL_CONNECTED && configured.load())
        {
            if (!linked.load() && now - lastEnroll >= ENROLL_INTERVAL_MS)
            {
                lastEnroll = now;
                enroll();
            }
            else if (linked.load())
            {
                if (now - lastHeartbeat >= HEARTBEAT_INTERVAL_MS)
                {
                    lastHeartbeat = now;
                    sendHeartbeat();
                }
                if (now - lastCommands >= COMMAND_INTERVAL_MS)
                {
                    lastCommands = now;
                    pollCommands();
                }
            }
        }
        else if (WiFi.status() != WL_CONNECTED)
        {
            connectionState.store("offline");
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
#endif
}

void initManagedClient()
{
#ifdef PEU_MODE_MANAGED
    configMutex = xSemaphoreCreateMutex();
    preferences.begin("peu-managed", false);
    portalUrl = preferences.getString("url", "");
    caCertificate = preferences.getString("ca", "");
    deviceToken = preferences.getString("token", "");
    pairingCode = preferences.getString("pair-code", "");
    if (!pairingCode.length())
    {
        pairingCode = createPairingCode();
        preferences.putString("pair-code", pairingCode);
    }
    configured.store(
        portalUrl.startsWith("https://") &&
        caCertificate.indexOf("BEGIN CERTIFICATE") >= 0);
    linked.store(configured.load() && deviceToken.length() >= 24);
    connectionState.store(
        !configured.load() ? "not_configured" :
        linked.load() ? "offline" : "pairing");
    Serial.printf(
        "[Managed] %s | pareamento %s\n",
        connectionState.load(),
        pairingCode.c_str());
#endif
}

void loopManagedClient()
{
#ifdef PEU_MODE_MANAGED
    bool expected = false;
    if (configured.load() &&
        taskStarted.compare_exchange_strong(expected, true))
    {
        BaseType_t created = xTaskCreatePinnedToCore(
            managedTask,
            "peu-managed",
            12288,
            nullptr,
            1,
            nullptr,
            0);
        if (created != pdPASS)
        {
            taskStarted.store(false);
            connectionState.store("error");
            Serial.println("[Managed] Falha ao iniciar tarefa");
        }
    }
#endif
}

bool managedConfigured()
{
#ifdef PEU_MODE_MANAGED
    return configured.load();
#else
    return false;
#endif
}

bool managedLinked()
{
#ifdef PEU_MODE_MANAGED
    return linked.load();
#else
    return false;
#endif
}

String managedPortalUrl()
{
#ifdef PEU_MODE_MANAGED
    if (!configMutex)
        return portalUrl;
    xSemaphoreTake(configMutex, portMAX_DELAY);
    String value = portalUrl;
    xSemaphoreGive(configMutex);
    return value;
#else
    return "";
#endif
}

String managedPairingCode()
{
#ifdef PEU_MODE_MANAGED
    if (!configMutex)
        return pairingCode;
    xSemaphoreTake(configMutex, portMAX_DELAY);
    String value = pairingCode;
    xSemaphoreGive(configMutex);
    return value;
#else
    return "";
#endif
}

const char *managedConnectionState()
{
#ifdef PEU_MODE_MANAGED
    return connectionState.load();
#else
    return "disabled";
#endif
}

void fillManagedDiagnostics(JsonObject object)
{
    object["configured"] = managedConfigured();
    object["linked"] = managedLinked();
    object["state"] = managedConnectionState();
#ifdef PEU_MODE_MANAGED
    object["last_success_ms"] = lastSuccess.load();
#endif
}

bool configureManagedPortal(
    const String &newPortalUrl,
    const String &newCaCertificate,
    String &error)
{
#ifdef PEU_MODE_MANAGED
    String cleanUrl = newPortalUrl;
    cleanUrl.trim();
    while (cleanUrl.endsWith("/"))
        cleanUrl.remove(cleanUrl.length() - 1);
    if (!cleanUrl.startsWith("https://") || cleanUrl.length() > 180)
    {
        error = "Informe uma URL HTTPS valida";
        return false;
    }
    if (newCaCertificate.indexOf("-----BEGIN CERTIFICATE-----") < 0 ||
        newCaCertificate.indexOf("-----END CERTIFICATE-----") < 0 ||
        newCaCertificate.length() > 3500)
    {
        error = "Certificado CA PEM invalido";
        return false;
    }

    xSemaphoreTake(configMutex, portMAX_DELAY);
    portalUrl = cleanUrl;
    caCertificate = newCaCertificate;
    deviceToken = "";
    size_t savedUrl = preferences.putString("url", portalUrl);
    size_t savedCa = preferences.putString("ca", caCertificate);
    if (savedUrl != portalUrl.length() ||
        savedCa != caCertificate.length())
    {
        preferences.remove("url");
        preferences.remove("ca");
        portalUrl = "";
        caCertificate = "";
        configured.store(false);
        linked.store(false);
        connectionState.store("not_configured");
        xSemaphoreGive(configMutex);
        error = "Nao foi possivel salvar o certificado na NVS";
        return false;
    }
    preferences.remove("token");
    configured.store(true);
    linked.store(false);
    connectionState.store("pairing");
    xSemaphoreGive(configMutex);
    return true;
#else
    error = "Disponivel somente no firmware managed";
    return false;
#endif
}

void resetManagedLink()
{
#ifdef PEU_MODE_MANAGED
    xSemaphoreTake(configMutex, portMAX_DELAY);
    deviceToken = "";
    preferences.remove("token");
    linked.store(false);
    connectionState.store(configured.load() ? "pairing" : "not_configured");
    xSemaphoreGive(configMutex);
#endif
}

void resetManagedConfig()
{
#ifdef PEU_MODE_MANAGED
    if (!configMutex)
        return;
    xSemaphoreTake(configMutex, portMAX_DELAY);
    preferences.clear();
    portalUrl = "";
    caCertificate = "";
    deviceToken = "";
    pairingCode = createPairingCode();
    preferences.putString("pair-code", pairingCode);
    configured.store(false);
    linked.store(false);
    connectionState.store("not_configured");
    xSemaphoreGive(configMutex);
#endif
}
