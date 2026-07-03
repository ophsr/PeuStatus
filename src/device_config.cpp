#include "device_config.h"

#include <Preferences.h>

namespace
{
Preferences preferences;
String configuredName = "Peu Status";
String configuredHostname = "peu-status";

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
    preferences.begin("peu-config", false);
    configuredName = preferences.getString("name", "Peu Status");
    configuredHostname = makeHostname(configuredName);
}

const String &deviceName()
{
    return configuredName;
}

const String &deviceHostname()
{
    return configuredHostname;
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

    configuredName = cleaned;
    configuredHostname = makeHostname(cleaned);
    preferences.putString("name", configuredName);
    return true;
}

void resetDeviceConfig()
{
    preferences.remove("name");
    configuredName = "Peu Status";
    configuredHostname = "peu-status";
}
