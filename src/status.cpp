#include "status.h"
#include <Preferences.h>
#include <string>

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

void setStatus(RoomStatus status)
{
    currentStatus = status;
    statusPreferences.putUChar(
        "room-status",
        static_cast<uint8_t>(status)
    );
}

std::string getStatusString()
{
    switch(currentStatus)
    {
        case LIVRE:
            return "Disponível";

        case REUNIAO:
            return "Em reunião";

        case AUSENTE:
            return "Ausente";

        case NAO_PERTURBE:
            return "Não Perturbe";
    }

    return "Disponível";
}
