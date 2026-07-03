#pragma once
#include <Arduino.h>

enum RoomStatus {
    LIVRE,
    REUNIAO,
    AUSENTE,
    NAO_PERTURBE
};

void initStatus();
RoomStatus getCurrentStatus();
bool setStatus(RoomStatus status);
void resetStatusConfig();
const char *getStatusLabel();
const char *getStatusKey();
bool parseStatusKey(const String &key, RoomStatus &status);
