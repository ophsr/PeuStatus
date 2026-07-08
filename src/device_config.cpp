#include "device_config.h"

#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace
{
Preferences preferences;
String configuredName = "Peu Status";
String configuredHostname = "peu-status";
SemaphoreHandle_t configMutex = nullptr;

String makeHostname(const String &name)
{
    String result;
    result.reserve(32);

    for (size_t index = 0; index < name.length() && result.length() < 31; ++index)
    {
        char character = tolower(static_cast<unsigned char>(name[index]));

        if ((character >= 'a' && character <= 'z') ||
            (character >= '0' && character <= '9'))
        {
            result += character;
        }
        else if ((character == ' ' || character == '-' || character == '_') &&
                 result.length() && !result.endsWith("-"))
        {
            result += '-';
        }
    }

    while (result.endsWith("-"))
        result.remove(result.length() - 1);

    return result.length() ? result : "peu-status";
}
}

void initDeviceConfig()
{
    configMutex = xSemaphoreCreateMutex();
    preferences.begin("peu-config", false);
    configuredName = preferences.getString("name", "Peu Status");
    configuredHostname = makeHostname(configuredName);
}

String deviceName()
{
    if (configMutex)
        xSemaphoreTake(configMutex, portMAX_DELAY);
    String value = configuredName;
    if (configMutex)
        xSemaphoreGive(configMutex);
    return value;
}

String deviceHostname()
{
    if (configMutex)
        xSemaphoreTake(configMutex, portMAX_DELAY);
    String value = configuredHostname;
    if (configMutex)
        xSemaphoreGive(configMutex);
    return value;
}

bool setDeviceName(const String &name, String &error)
{
    String cleaned = name;
    cleaned.trim();

    if (cleaned.length() < 2 || cleaned.length() > 32)
    {
        error = "O nome deve ter entre 2 e 32 caracteres";
        return false;
    }

    for (size_t index = 0; index < cleaned.length(); ++index)
    {
        unsigned char character = cleaned[index];
        if (character < 32 || character == '<' || character == '>')
        {
            error = "O nome contem caracteres invalidos";
            return false;
        }
    }

    if (configMutex)
        xSemaphoreTake(configMutex, portMAX_DELAY);
    configuredName = cleaned;
    configuredHostname = makeHostname(cleaned);
    preferences.putString("name", configuredName);
    if (configMutex)
        xSemaphoreGive(configMutex);
    return true;
}

void resetDeviceConfig()
{
    if (configMutex)
        xSemaphoreTake(configMutex, portMAX_DELAY);
    preferences.remove("name");
    configuredName = "Peu Status";
    configuredHostname = "peu-status";
    if (configMutex)
        xSemaphoreGive(configMutex);
}
