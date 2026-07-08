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
    WiFiManagerParameter portalInfo(
        "<div class='peu-card'>"
        "<strong>Peu Status</strong>"
        "<p>Escolha sua rede Wi-Fi, digite a senha e aguarde o dispositivo reiniciar conectado.</p>"
        "<small>Depois acesse o painel pelo IP exibido na tela ou por <b>http://peu-status.local</b>.</small>"
        "</div>");

    constexpr const char *WIFI_MANAGER_HEAD =
        "<style>"
        ":root{color-scheme:dark;--bg:#090d18;--panel:#141b2ecc;--line:#ffffff18;--text:#f7f8fc;--muted:#9ba7bf;--accent:#8b70ff;--danger:#ff5964}"
        "*{box-sizing:border-box}"
        "body{min-height:100vh;margin:0;padding:18px;color:var(--text);font:15px Inter,system-ui,-apple-system,Segoe UI,sans-serif;background:radial-gradient(circle at 10% 5%,#7c5cff35,transparent 32%),radial-gradient(circle at 90% 85%,#14b8a626,transparent 28%),var(--bg)}"
        "body.invert{background:radial-gradient(circle at 10% 5%,#7c5cff35,transparent 32%),radial-gradient(circle at 90% 85%,#14b8a626,transparent 28%),var(--bg);color:var(--text)}"
        "h1,h2,h3{letter-spacing:-.04em;color:var(--text)}"
        "h1:before{content:'P';display:inline-grid;place-items:center;width:42px;height:42px;margin-right:12px;border-radius:14px;background:linear-gradient(145deg,#aa98ff,#7050ed);box-shadow:0 10px 28px #7557f066;color:#fff;font-weight:900}"
        "a{color:#c9c2ff;text-decoration:none}"
        "button,.button,input[type=submit]{min-height:44px;padding:12px 15px;color:#fff!important;font:inherit;font-weight:800;border:1px solid #ffffff22!important;border-radius:13px!important;background:linear-gradient(135deg,#8b70ff,#5f8cff)!important;box-shadow:0 12px 30px #6b63ff30;cursor:pointer}"
        "input,select{width:100%;min-height:44px;margin:6px 0 14px;padding:12px 14px;color:var(--text);font:inherit;border:1px solid var(--line);border-radius:12px;background:#ffffff09;outline:0}"
        "input:focus,select:focus{border-color:var(--accent);box-shadow:0 0 0 3px #8b70ff22}"
        "label{display:block;margin-top:10px;color:#cdd5e8;font-weight:700}"
        "div,form{max-width:720px}"
        ".msg,.q{border:1px solid var(--line);border-radius:14px;background:#ffffff08;color:var(--text)}"
        ".peu-card{margin:16px 0 18px;padding:16px;border:1px solid var(--line);border-radius:18px;background:var(--panel);box-shadow:0 18px 55px #0005}"
        ".peu-card strong{display:block;margin-bottom:6px;color:#fff;font-size:18px;letter-spacing:-.03em}"
        ".peu-card p{margin:0 0 8px;color:var(--muted);line-height:1.55}"
        ".peu-card small{color:#7d89a3;line-height:1.45}"
        "@media(max-width:620px){body{padding:14px}h1:before{width:38px;height:38px}}"
        "</style>";

    bool portalInfoAdded = false;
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

    void configureWifiManager()
    {
        wifiManager.setHostname(deviceHostname().c_str());
        wifiManager.setAPCallback(portalCallback);
        wifiManager.setTitle("Peu Status");
        wifiManager.setClass("invert");
        wifiManager.setCustomHeadElement(WIFI_MANAGER_HEAD);
        wifiManager.setDebugOutput(false);

        if (!portalInfoAdded)
        {
            wifiManager.addParameter(&portalInfo);
            portalInfoAdded = true;
        }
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
        drawOtaProgress(0); });
        ArduinoOTA.onProgress([](unsigned int progress, unsigned int total)
                              {
        static unsigned int lastPercent = 101;
        unsigned int percent = total ? progress * 100 / total : 0;
        if (percent != lastPercent)
        {
            lastPercent = percent;
            drawOtaProgress(percent);
        } });
        ArduinoOTA.onEnd([]()
                         { Serial.println("[OTA] Atualizacao concluida"); });
        ArduinoOTA.onError([](ota_error_t error)
                           {
        Serial.printf("[OTA] Erro %u\n", error);
        drawBootStage("FALHA OTA", String(error)); });
        ArduinoOTA.begin();
    }
}

bool beginNetwork()
{
    WiFi.onEvent(wifiEvent);
    WiFi.setAutoReconnect(true);

    configureWifiManager();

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
    configureWifiManager();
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
