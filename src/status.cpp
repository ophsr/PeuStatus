#include "status.h"
#include <string>

RoomStatus currentStatus = LIVRE;

void setStatus(RoomStatus status)
{
    currentStatus = status;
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