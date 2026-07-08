#include "diagnostics.h"

#include <WiFi.h>
#include <esp_system.h>

#include "device_config.h"
#include "managed_client.h"
#include "product_mode.h"

const char *resetReasonText()
{
    switch (esp_reset_reason())
    {
        case ESP_RST_POWERON: return "Energia ligada";
        case ESP_RST_SW: return "Reinicio por software";
        case ESP_RST_PANIC: return "Falha critica";
        case ESP_RST_INT_WDT: return "Watchdog";
        case ESP_RST_TASK_WDT: return "Watchdog de tarefa";
        case ESP_RST_BROWNOUT: return "Tensao baixa";
        case ESP_RST_DEEPSLEEP: return "Deep sleep";
        default: return "Outro";
    }
}

void fillDiagnostics(JsonObject object)
{
    object["device_name"] = deviceName();
    object["hostname"] = deviceHostname();
    object["device_id"] = WiFi.macAddress();
    object["version"] = PEU_FIRMWARE_VERSION;
    object["product_mode"] = productModeName();
    object["uptime_ms"] = millis();
    object["free_heap"] = ESP.getFreeHeap();
    object["min_free_heap"] = ESP.getMinFreeHeap();
    object["psram_free"] = ESP.getFreePsram();
    object["rssi"] = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
    object["ip"] = WiFi.localIP().toString();
    object["ssid"] = WiFi.SSID();
    object["wifi_connected"] = WiFi.status() == WL_CONNECTED;
    object["reset_reason"] = resetReasonText();
    if (isManagedMode())
        fillManagedDiagnostics(object["managed"].to<JsonObject>());
}
