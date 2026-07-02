#pragma once
#include <Arduino.h>

enum RoomStatus {
    LIVRE,
    REUNIAO,
    AUSENTE,
    NAO_PERTURBE
};

extern RoomStatus currentStatus;

void initStatus();
bool setStatus(RoomStatus status);
const char *getStatusLabel();
const char *getStatusKey();
bool parseStatusKey(const String &key, RoomStatus &status);
