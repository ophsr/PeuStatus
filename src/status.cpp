#include "status.h"
#include <Preferences.h>

RoomStatus currentStatus = LIVRE;
Preferences statusPreferences;

void initStatus()
{
    statusPreferences.begin("peu-status", false);

    uint8_t savedStatus = statusPreferences.getUChar(
        "room-status",
        static_cast<uint8_t>(LIVRE)
    );

    if (savedStatus <= static_cast<uint8_t>(NAO_PERTURBE))
        currentStatus = static_cast<RoomStatus>(savedStatus);
}

bool setStatus(RoomStatus status)
{
    if (status == currentStatus)
        return false;

    currentStatus = status;
    statusPreferences.putUChar(
        "room-status",
        static_cast<uint8_t>(status)
    );
    return true;
}

const char *getStatusLabel()
{
    switch(currentStatus)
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
    switch (currentStatus)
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
