#pragma once

enum RoomStatus {
    LIVRE,
    REUNIAO,
    AUSENTE,
    NAO_PERTURBE
};

extern RoomStatus currentStatus;

void initStatus();
void setStatus(RoomStatus status);
#include <string>

std::string getStatusString();
