#include "network.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <atomic>

#include "display.h"
#include "device_config.h"
#include "security.h"

namespace
{
WiFiManager wifiManager;
std::atomic_bool networkChanged{false};
std::atomic_bool recoveryPortalRequested{false};
std::atomic_ulong disconnectedSince{0};
unsigned long lastReconnectAttempt = 0;
constexpr unsigned long RECONNECT_INTERVAL_MS = 15000;
constexpr unsigned long RECOVERY_PORTAL_DELAY_MS = 120000;

void wifiEvent(WiFiEvent_t event)
{
    switch (event)
    {
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            Serial.printf(
                "[WiFi] Conectado: %s | IP %s | RSSI %d dBm\n",
                WiFi.SSID().c_str(),
                WiFi.localIP().toString().c_str(),
                WiFi.RSSI());
            networkChanged.store(true);
            disconnectedSince.store(0);
            recoveryPortalRequested.store(false);
            break;

        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            Serial.println("[WiFi] Desconectado; tentando reconectar");
            {
                unsigned long expected = 0;
                disconnectedSince.compare_exchange_strong(expected, millis());
            }
            networkChanged.store(true);
            break;

        default:
            break;
    }
}

void portalCallback(WiFiManager *manager)
{
    Serial.printf(
        "[Setup] Portal %s em http://192.168.4.1\n",
        manager->getConfigPortalSSID().c_str());
    drawWifiSetupScreen(adminPassword());
}

void startLocalServices()
{
    MDNS.end();
    if (MDNS.begin(deviceHostname().c_str()))
    {
        MDNS.addService("http", "tcp", 80);
        Serial.printf("[mDNS] http://%s.local\n", deviceHostname().c_str());
    }

    ArduinoOTA.setHostname(deviceHostname().c_str());
    ArduinoOTA.setPassword(adminPassword().c_str());
    ArduinoOTA.setMdnsEnabled(false);
    ArduinoOTA.onStart([]()
    {
        Serial.println("[OTA] Atualizacao iniciada");
        drawOtaProgress(0);
    });
    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total)
    {
        static unsigned int lastPercent = 101;
        unsigned int percent = total ? progress * 100 / total : 0;
        if (percent != lastPercent)
        {
            lastPercent = percent;
            drawOtaProgress(percent);
        }
    });
    ArduinoOTA.onEnd([]()
    {
        Serial.println("[OTA] Atualizacao concluida");
    });
    ArduinoOTA.onError([](ota_error_t error)
    {
        Serial.printf("[OTA] Erro %u\n", error);
        drawBootStage("FALHA OTA", String(error));
    });
    ArduinoOTA.begin();
}
}

bool beginNetwork()
{
    WiFi.onEvent(wifiEvent);
    WiFi.setAutoReconnect(true);

    wifiManager.setHostname(deviceHostname().c_str());
    wifiManager.setAPCallback(portalCallback);
    wifiManager.setTitle("Peu Status");
    wifiManager.setClass("invert");
    wifiManager.setDebugOutput(false);

    drawBootStage("CONECTANDO", "Procurando rede salva...");
    Serial.println("[WiFi] Procurando credenciais salvas");

    String portalName = deviceHostname() + "-setup";
    bool connected = wifiManager.autoConnect(
        portalName.c_str(),
        adminPassword().c_str());

    if (connected)
        startLocalServices();

    return connected;
}

bool openConfigurationPortal()
{
    drawWifiSetupScreen(adminPassword());
    String portalName = deviceHostname() + "-setup";
    bool connected = wifiManager.startConfigPortal(
        portalName.c_str(),
        adminPassword().c_str());

    if (connected)
        startLocalServices();

    networkChanged.store(true);
    return connected;
}

void clearWifiCredentials()
{
    wifiManager.resetSettings();
}

void loopNetwork()
{
    ArduinoOTA.handle();

    unsigned long disconnectedAt = disconnectedSince.load();
    if (WiFi.status() == WL_CONNECTED || disconnectedAt == 0)
        return;

    unsigned long now = millis();
    if (now - lastReconnectAttempt >= RECONNECT_INTERVAL_MS)
    {
        lastReconnectAttempt = now;
        Serial.println("[WiFi] Nova tentativa de reconexao");
        WiFi.reconnect();
    }

    if (!recoveryPortalRequested.load() &&
        now - disconnectedAt >= RECOVERY_PORTAL_DELAY_MS)
    {
        recoveryPortalRequested.store(true);
        Serial.println("[WiFi] Sem conexao por 2 minutos; solicitando portal");
    }
}

bool consumeRecoveryPortalRequest()
{
    bool requested = recoveryPortalRequested.exchange(false);
    if (requested)
        disconnectedSince.store(millis());
    return requested;
}

bool consumeNetworkChanged()
{
    return networkChanged.exchange(false);
}
