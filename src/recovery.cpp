#include "recovery.h"

#include <Arduino.h>

#include "device_config.h"
#include "display.h"
#include "managed_client.h"
#include "network.h"
#include "security.h"
#include "status.h"
#include "touch.h"

namespace
{
constexpr int BOOT_BUTTON_PIN = 0;
constexpr unsigned long WIFI_RESET_HOLD_MS = 3000;
constexpr unsigned long FACTORY_RESET_HOLD_MS = 8000;

bool pressed = false;
bool wifiNoticeShown = false;
bool factoryNoticeShown = false;
unsigned long pressedAt = 0;

void restoreStatusScreen()
{
    wifiNoticeShown = false;
    factoryNoticeShown = false;
    drawStatusScreen();
}
}

void initRecoveryButton()
{
    pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
    Serial.println("[Recuperacao] BOOT: 3s limpa Wi-Fi; 8s restaura tudo");
}

void loopRecoveryButton()
{
    bool down = digitalRead(BOOT_BUTTON_PIN) == LOW;

    if (down && !pressed)
    {
        pressed = true;
        pressedAt = millis();
        return;
    }

    if (down)
    {
        unsigned long held = millis() - pressedAt;
        if (held >= FACTORY_RESET_HOLD_MS && !factoryNoticeShown)
        {
            factoryNoticeShown = true;
            drawBootStage("RESTAURAR TUDO", "Solte o botao para confirmar");
        }
        else if (held >= WIFI_RESET_HOLD_MS && !wifiNoticeShown)
        {
            wifiNoticeShown = true;
            drawBootStage("LIMPAR WI-FI", "Continue ate 8s para restaurar");
        }
        return;
    }

    if (!pressed)
        return;

    unsigned long held = millis() - pressedAt;
    pressed = false;

    if (held >= FACTORY_RESET_HOLD_MS)
    {
        Serial.println("[Recuperacao] Restauracao completa solicitada");
        clearWifiCredentials();
        resetSecurityConfig();
        resetManagedConfig();
        resetDeviceConfig();
        resetStatusConfig();
        clearTouchCalibration();
        drawBootStage("RESTAURADO", "Reiniciando...");
        delay(800);
        ESP.restart();
    }
    else if (held >= WIFI_RESET_HOLD_MS)
    {
        Serial.println("[Recuperacao] Credenciais Wi-Fi removidas");
        clearWifiCredentials();
        drawBootStage("WI-FI REMOVIDO", "Reiniciando...");
        delay(800);
        ESP.restart();
    }
    else if (wifiNoticeShown || factoryNoticeShown)
    {
        restoreStatusScreen();
    }
}
