#pragma once
#include <Arduino.h>

void initDisplay();
void drawStatusScreen();
void drawBootStage(const String &title, const String &detail);
void drawWifiSetupScreen(const String &apPassword);
void drawOtaProgress(unsigned int progress);
void drawTouchCalibration(unsigned int step, int16_t x, int16_t y);
void drawTouchStatusMenu();
