#pragma once

enum RoomStatus {
    LIVRE,
    REUNIAO,
    AUSENTE,
    NAO_PERTURBE
};

extern RoomStatus currentStatus;

void setStatus(RoomStatus status);
#include <string>

std::string getStatusString();