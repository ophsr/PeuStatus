#include "network.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WiFiManager.h>

#include "display.h"
#include "device_config.h"
#include "security.h"

namespace
{
WiFiManager wifiManager;
volatile bool networkChanged = false;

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
            networkChanged = true;
            break;

        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            Serial.println("[WiFi] Desconectado; tentando reconectar");
            networkChanged = true;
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
        unsigned int percent = total ? progress * 100 / total : 0;
        drawOtaProgress(percent);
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

    networkChanged = true;
    return connected;
}

void clearWifiCredentials()
{
    wifiManager.resetSettings();
}

void loopNetwork()
{
    ArduinoOTA.handle();
}

bool consumeNetworkChanged()
{
    bool changed = networkChanged;
    networkChanged = false;
    return changed;
}
