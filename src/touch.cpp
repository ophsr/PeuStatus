#include "touch.h"

#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>

#include "display.h"
#include "status.h"
#include "web_server.h"

namespace
{
constexpr int TOUCH_CLK = 42;
constexpr int TOUCH_CS = 1;
constexpr int TOUCH_MOSI = 2;
constexpr int TOUCH_MISO = 41;
constexpr uint32_t CALIBRATION_MAGIC = 0x50455554;

SPIClass touchSpi(HSPI);
XPT2046_Touchscreen touchscreen(TOUCH_CS);
Preferences preferences;

struct Calibration
{
    uint32_t magic;
    int16_t rawLeft;
    int16_t rawRight;
    int16_t rawTop;
    int16_t rawBottom;
};

Calibration calibration{};
bool available = false;
bool menuVisible = false;

int16_t mapAxis(
    int16_t raw,
    int16_t rawStart,
    int16_t rawEnd,
    int16_t screenStart,
    int16_t screenEnd)
{
    if (rawStart == rawEnd)
        return screenStart;

    int32_t mapped =
        static_cast<int32_t>(raw - rawStart) *
        (screenEnd - screenStart) /
        (rawEnd - rawStart) +
        screenStart;

    return constrain(mapped, 0, screenEnd > 240 ? 319 : 239);
}

bool readCalibrationPoint(TS_Point &result, unsigned long deadline)
{
    while (millis() < deadline && !touchscreen.touched())
        delay(15);

    if (!touchscreen.touched())
        return false;

    int32_t sumX = 0;
    int32_t sumY = 0;
    int samples = 0;

    while (touchscreen.touched() && samples < 12)
    {
        TS_Point point = touchscreen.getPoint();
        if (point.z > 200)
        {
            sumX += point.x;
            sumY += point.y;
            ++samples;
        }
        delay(18);
    }

    while (touchscreen.touched())
        delay(10);

    if (!samples)
        return false;

    result = TS_Point(sumX / samples, sumY / samples, 0);
    delay(120);
    return true;
}

bool calibrate()
{
    const int16_t screenPoints[4][2] = {
        {25, 80},
        {295, 80},
        {295, 215},
        {25, 215}
    };
    TS_Point raw[4];
    unsigned long deadline = millis() + 15000;

    Serial.println("[Touch] Calibracao iniciada; toque nas quatro cruzes");

    for (unsigned int step = 0; step < 4; ++step)
    {
        drawTouchCalibration(
            step,
            screenPoints[step][0],
            screenPoints[step][1]);

        if (!readCalibrationPoint(raw[step], deadline))
        {
            Serial.println("[Touch] Tempo esgotado; touch desativado neste boot");
            return false;
        }

        Serial.printf(
            "[Touch] Ponto %u: X=%d Y=%d\n",
            step + 1,
            raw[step].x,
            raw[step].y);
    }

    calibration = {
        CALIBRATION_MAGIC,
        static_cast<int16_t>((raw[0].x + raw[3].x) / 2),
        static_cast<int16_t>((raw[1].x + raw[2].x) / 2),
        static_cast<int16_t>((raw[0].y + raw[1].y) / 2),
        static_cast<int16_t>((raw[2].y + raw[3].y) / 2)
    };

    if (abs(calibration.rawRight - calibration.rawLeft) < 500 ||
        abs(calibration.rawBottom - calibration.rawTop) < 500)
    {
        Serial.println("[Touch] Calibracao inconsistente");
        return false;
    }

    preferences.putBytes("calibration", &calibration, sizeof(calibration));
    Serial.println("[Touch] Calibracao salva");
    return true;
}

bool readScreenPoint(int16_t &x, int16_t &y)
{
    if (!touchscreen.touched())
        return false;

    TS_Point point = touchscreen.getPoint();
    if (point.z < 200)
        return false;

    x = mapAxis(point.x, calibration.rawLeft, calibration.rawRight, 25, 295);
    y = mapAxis(point.y, calibration.rawTop, calibration.rawBottom, 80, 215);
    return true;
}

void chooseStatus(int16_t x, int16_t y)
{
    RoomStatus selected;
    bool inside = y >= 52 && y <= 198;

    if (!inside)
    {
        menuVisible = false;
        drawStatusScreen();
        return;
    }

    if (y < 125)
        selected = x < 160 ? LIVRE : REUNIAO;
    else
        selected = x < 160 ? AUSENTE : NAO_PERTURBE;

    if (setStatus(selected))
    {
        Serial.printf("[Touch] Status alterado para %s\n", getStatusLabel());
        broadcastStatusUpdate();
    }

    menuVisible = false;
    drawStatusScreen();
}
}

bool initTouch()
{
    preferences.begin("peu-touch", false);

    touchSpi.begin(TOUCH_CLK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
    if (!touchscreen.begin(touchSpi))
    {
        Serial.println("[Touch] XPT2046 nao respondeu");
        return false;
    }

    touchscreen.setRotation(1);
    Serial.printf(
        "[Touch] XPT2046: CLK=%d MOSI=%d MISO=%d CS=%d\n",
        TOUCH_CLK,
        TOUCH_MOSI,
        TOUCH_MISO,
        TOUCH_CS);

    bool saved =
        preferences.getBytesLength("calibration") == sizeof(calibration) &&
        preferences.getBytes("calibration", &calibration, sizeof(calibration)) ==
            sizeof(calibration) &&
        calibration.magic == CALIBRATION_MAGIC;

    available = saved || calibrate();
    if (available)
        Serial.println(saved
            ? "[Touch] Calibracao restaurada"
            : "[Touch] Pronto");

    return available;
}

void loopTouch()
{
    if (!available)
        return;

    static unsigned long lastPoll = 0;
    static bool pressed = false;
    static unsigned long pressStarted = 0;
    static int16_t lastX = 0;
    static int16_t lastY = 0;

    if (millis() - lastPoll < 35)
        return;
    lastPoll = millis();

    int16_t x;
    int16_t y;
    bool touching = readScreenPoint(x, y);

    if (touching)
    {
        lastX = x;
        lastY = y;

        if (!pressed)
        {
            pressed = true;
            pressStarted = millis();
        }

        if (!menuVisible && millis() - pressStarted >= 700)
        {
            menuVisible = true;
            drawTouchStatusMenu();
        }
        return;
    }

    if (!pressed)
        return;

    unsigned long duration = millis() - pressStarted;
    pressed = false;

    if (menuVisible)
    {
        // O toque longo apenas abre o menu; a escolha acontece no próximo toque.
        if (duration < 700)
            chooseStatus(lastX, lastY);
    }
    else
    {
        menuVisible = true;
        drawTouchStatusMenu();
    }
}

bool touchAvailable()
{
    return available;
}

void clearTouchCalibration()
{
    preferences.remove("calibration");
    available = false;
}

