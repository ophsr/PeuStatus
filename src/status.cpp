#include "status.h"
#include "status_led.h"
#include <Preferences.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace
{
std::atomic<RoomStatus> currentStatus{LIVRE};
Preferences statusPreferences;
SemaphoreHandle_t statusMutex = nullptr;
}

void initStatus()
{
    statusMutex = xSemaphoreCreateMutex();
    statusPreferences.begin("peu-status", false);

    uint8_t savedStatus = statusPreferences.getUChar(
        "room-status",
        static_cast<uint8_t>(LIVRE)
    );

    if (savedStatus <= static_cast<uint8_t>(NAO_PERTURBE))
        currentStatus.store(static_cast<RoomStatus>(savedStatus));
}

RoomStatus getCurrentStatus()
{
    return currentStatus.load();
}

bool setStatus(RoomStatus status)
{
    if (statusMutex)
        xSemaphoreTake(statusMutex, portMAX_DELAY);

    if (status == currentStatus.load())
    {
        if (statusMutex)
            xSemaphoreGive(statusMutex);
        return false;
    }

    currentStatus.store(status);
    updateStatusLed();
    statusPreferences.putUChar(
        "room-status",
        static_cast<uint8_t>(status)
    );

    if (statusMutex)
        xSemaphoreGive(statusMutex);
    return true;
}

void resetStatusConfig()
{
    if (statusMutex)
        xSemaphoreTake(statusMutex, portMAX_DELAY);
    statusPreferences.remove("room-status");
    currentStatus.store(LIVRE);
    updateStatusLed();
    if (statusMutex)
        xSemaphoreGive(statusMutex);
}

const char *getStatusLabel()
{
    switch(getCurrentStatus())
    {
        case LIVRE:
            return "Disponivel";

        case REUNIAO:
            return "Em reuniao";

        case AUSENTE:
            return "Ausente";

        case NAO_PERTURBE:
            return "Nao perturbe";
    }

    return "Disponivel";
}

const char *getStatusKey()
{
    switch (getCurrentStatus())
    {
        case LIVRE: return "livre";
        case REUNIAO: return "reuniao";
        case AUSENTE: return "ausente";
        case NAO_PERTURBE: return "nao_perturbe";
    }
    return "livre";
}

bool parseStatusKey(const String &key, RoomStatus &status)
{
    if (key == "livre") status = LIVRE;
    else if (key == "reuniao") status = REUNIAO;
    else if (key == "ausente") status = AUSENTE;
    else if (key == "nao_perturbe") status = NAO_PERTURBE;
    else return false;
    return true;
}
