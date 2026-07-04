#include "status_led.h"

#include <Arduino.h>
#include <esp32-hal-rgb-led.h>

#include "status.h"

#ifndef PEU_RGB_LED_PIN
#define PEU_RGB_LED_PIN 48
#endif

namespace
{
constexpr uint8_t BRIGHTNESS = 24;

void setColor(uint8_t red, uint8_t green, uint8_t blue)
{
    neopixelWrite(PEU_RGB_LED_PIN, red, green, blue);
}
}

void initStatusLed()
{
    pinMode(PEU_RGB_LED_PIN, OUTPUT);
    updateStatusLed();
    Serial.printf("[LED] RGB no GPIO%d\n", PEU_RGB_LED_PIN);
}

void updateStatusLed()
{
    switch (getCurrentStatus())
    {
        case LIVRE:
            setColor(0, BRIGHTNESS, 4);
            break;

        case REUNIAO:
            setColor(BRIGHTNESS, 0, 0);
            break;

        case AUSENTE:
            setColor(BRIGHTNESS, BRIGHTNESS / 2, 0);
            break;

        case NAO_PERTURBE:
            setColor(0, 4, BRIGHTNESS);
            break;
    }
}

void turnOffStatusLed()
{
    setColor(0, 0, 0);
}

