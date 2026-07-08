#include <Arduino.h>
#include <WiFi.h>
#include <esp_system.h>

#include "diagnostics.h"
#include "device_config.h"
#include "display.h"
#include "managed_client.h"
#include "network.h"
#include "product_mode.h"
#include "recovery.h"
#include "security.h"
#include "status.h"
#include "status_led.h"
#include "touch.h"
#include "web_server.h"

namespace
{
void performPendingAction()
{
  switch (takeSystemAction())
  {
    case SystemAction::OPEN_WIFI_PORTAL:
      delay(750);
      stopWebServer();
      Serial.println("[Sistema] Abrindo portal Wi-Fi sob demanda");
      openConfigurationPortal();
      startWebServer();
      drawStatusScreen();
      break;

    case SystemAction::CLEAR_WIFI:
      delay(750);
      Serial.println("[Sistema] Apagando somente as credenciais Wi-Fi");
      clearWifiCredentials();
      ESP.restart();
      break;

    case SystemAction::RESTART:
      delay(750);
      Serial.println("[Sistema] Reiniciando");
      ESP.restart();
      break;

    case SystemAction::NONE:
      break;
  }
}
}

void setup()
{
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("========== PEU STATUS ==========");

  initDisplay();
  drawBootStage("INICIANDO", "Preparando o sistema...");

  initSecurity();
  initDeviceConfig();
  initStatus();
  initStatusLed();
  initManagedClient();
  initTouch();
  initRecoveryButton();

  Serial.printf("[Boot] Firmware: %s\n", PEU_FIRMWARE_VERSION);
  Serial.printf("[Boot] Modo: %s\n", productModeName());
  Serial.printf(
      "[Boot] Dispositivo: %s (%s.local)\n",
      deviceName().c_str(),
      deviceHostname().c_str());
  Serial.printf("[Boot] Reset: %s\n", resetReasonText());
  Serial.printf(
      "[Boot] Flash: %u MB | PSRAM: %u MB | Heap: %u bytes\n",
      ESP.getFlashChipSize() / (1024 * 1024),
      ESP.getPsramSize() / (1024 * 1024),
      ESP.getFreeHeap());
  Serial.printf("[Seguranca] Usuario: %s\n", adminUser().c_str());
  Serial.printf(
      "[Seguranca] Senha: %s\n",
      isDefaultAdminPassword() ? "padrao (recomenda-se alterar)" : "personalizada");
  Serial.printf("[NVS] Status: %s\n", getStatusLabel());

  if (!beginNetwork())
  {
    Serial.println("[ERRO] Configuracao Wi-Fi cancelada; reiniciando");
    drawBootStage("SEM REDE", "Reiniciando...");
    delay(2000);
    ESP.restart();
  }

  drawBootStage("SERVIDOR", "Iniciando servicos...");
  initWebServer();
  startWebServer();
  drawStatusScreen();

  Serial.printf("[HTTP] http://%s\n", WiFi.localIP().toString().c_str());
  Serial.printf("[HTTP] http://%s.local\n", deviceHostname().c_str());
  Serial.printf("[Boot] Pronto em %lu ms\n", millis());
}

void loop()
{
  loopNetwork();
  loopManagedClient();
  loopWebServer();
  loopTouch();
  loopRecoveryButton();
  performPendingAction();

  if (consumeRecoveryPortalRequest())
  {
    stopWebServer();
    drawBootStage("SEM WI-FI", "Abrindo portal de recuperacao...");
    openConfigurationPortal();
    startWebServer();
    drawStatusScreen();
  }

  if (consumeNetworkChanged())
    drawStatusScreen();
}
