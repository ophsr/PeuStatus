#include <WiFi.h>
#include <WiFiManager.h>
#include "ESPAsyncWebServer.h"
#include <ArduinoJson.h>
#include <esp_system.h>

#include "display.h"
#include "status.h"
#include "web.h"

AsyncWebServer server(80);

namespace
{
void logWifiEvent(WiFiEvent_t event)
{
  switch (event)
  {
    case ARDUINO_EVENT_WIFI_STA_START:
      Serial.println("[WiFi] Estacao iniciada");
      break;

    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      Serial.println("[WiFi] Associado ao ponto de acesso");
      break;

    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.printf(
          "[WiFi] IP recebido: %s | RSSI: %d dBm\n",
          WiFi.localIP().toString().c_str(),
          WiFi.RSSI());
      break;

    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println("[WiFi] Desconectado; reconexao automatica ativa");
      break;

    case ARDUINO_EVENT_WIFI_AP_START:
      Serial.printf(
          "[WiFi] Portal iniciado em http://%s\n",
          WiFi.softAPIP().toString().c_str());
      break;

    case ARDUINO_EVENT_WIFI_AP_STOP:
      Serial.println("[WiFi] Portal encerrado");
      break;

    default:
      break;
  }
}

void onConfigMode(WiFiManager *manager)
{
  Serial.println("[Setup] Nenhuma rede salva respondeu");
  Serial.printf(
      "[Setup] Conecte em \"%s\" com a senha \"peustatus\"\n",
      manager->getConfigPortalSSID().c_str());
  Serial.println("[Setup] Abra http://192.168.4.1");
  drawWifiSetupScreen();
}
}

void setup()
{
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("========== PEU STATUS ==========");
  Serial.printf("[Boot] Motivo do reset: %d\n", esp_reset_reason());
  Serial.printf(
      "[Boot] Flash: %u MB | PSRAM: %u MB | Heap livre: %u bytes\n",
      ESP.getFlashChipSize() / (1024 * 1024),
      ESP.getPsramSize() / (1024 * 1024),
      ESP.getFreeHeap());

  Serial.println("[Display] Inicializando ILI9341...");
  initDisplay();
  Serial.println("[Display] Pronto");

  Serial.println("[NVS] Restaurando status salvo...");
  initStatus();
  Serial.printf("[NVS] Status restaurado: %s\n", getStatusString().c_str());
  drawWifiConnectingScreen();

  WiFi.onEvent(logWifiEvent);

  WiFiManager wifiManager;
  wifiManager.setHostname("peu-status");
  wifiManager.setAPCallback(onConfigMode);
  wifiManager.setTitle("Peu Status");
  wifiManager.setClass("invert");
  wifiManager.setDebugOutput(false);

  Serial.println("[WiFi] Procurando credenciais salvas...");
  if (!wifiManager.autoConnect("Peu-Status-Setup", "peustatus"))
  {
    Serial.println("[ERRO] Falha ao configurar o Wi-Fi. Reiniciando...");
    delay(2000);
    ESP.restart();
  }

  WiFi.setAutoReconnect(true);
  Serial.printf("[WiFi] SSID: %s\n", WiFi.SSID().c_str());
  Serial.printf("[WiFi] IP: %s\n", WiFi.localIP().toString().c_str());
  Serial.printf("[WiFi] Sinal: %d dBm\n", WiFi.RSSI());
  drawStatusScreen();

  server.on(
      "/",
      HTTP_GET,
      [](AsyncWebServerRequest *request)
      {
        Serial.println("[HTTP] GET /");
        request->send(200, "text/html", index_html);
      });

  server.on(
      "/api/status",
      HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request,
         uint8_t *data,
         size_t len,
         size_t index,
         size_t total)
      {
        // A mensagem JSON deste endpoint é pequena e chega em um único bloco.
        if (index != 0 || len != total)
        {
          Serial.println("[HTTP] POST /api/status rejeitado: corpo fragmentado");
          request->send(
              413,
              "application/json",
              "{\"ok\":false,\"error\":\"Requisicao muito grande\"}");
          return;
        }

        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, data, len);

        if (error || !doc["status"].is<const char *>())
        {
          Serial.println("[HTTP] POST /api/status rejeitado: JSON invalido");
          request->send(
              400,
              "application/json",
              "{\"ok\":false,\"error\":\"JSON invalido\"}");
          return;
        }

        String status = doc["status"].as<String>();

        if (status == "livre")
          setStatus(LIVRE);
        else if (status == "reuniao")
          setStatus(REUNIAO);
        else if (status == "ausente")
          setStatus(AUSENTE);
        else if (status == "nao_perturbe")
          setStatus(NAO_PERTURBE);
        else
        {
          Serial.printf("[HTTP] Status desconhecido: %s\n", status.c_str());
          request->send(
              422,
              "application/json",
              "{\"ok\":false,\"error\":\"Status invalido\"}");
          return;
        }

        Serial.printf("[Status] Alterado para: %s\n", getStatusString().c_str());
        drawStatusScreen();
        request->send(200, "application/json", "{\"ok\":true}");
      });

  Serial.println("[HTTP] Iniciando servidor na porta 80...");
  server.begin();

  Serial.print("[HTTP] Peu Status disponivel em: http://");
  Serial.println(WiFi.localIP());
  Serial.printf("[Boot] Inicializacao concluida em %lu ms\n", millis());
}

void loop()
{
  static wl_status_t previousWifiStatus = WiFi.status();
  static unsigned long lastWifiCheck = 0;

  if (millis() - lastWifiCheck >= 3000)
  {
    lastWifiCheck = millis();
    wl_status_t currentWifiStatus = WiFi.status();

    if (currentWifiStatus != previousWifiStatus)
    {
      previousWifiStatus = currentWifiStatus;
      Serial.printf("[WiFi] Estado alterado para: %d\n", currentWifiStatus);
      drawStatusScreen();
    }
  }
}
