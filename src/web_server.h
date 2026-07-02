#pragma once

enum class SystemAction
{
    NONE,
    OPEN_WIFI_PORTAL,
    CLEAR_WIFI,
    RESTART
};

void initWebServer();
void startWebServer();
void stopWebServer();
void loopWebServer();
SystemAction takeSystemAction();
void broadcastStatusUpdate();
