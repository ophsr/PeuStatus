#include <TFT_eSPI.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "device_config.h"
#include "status.h"

TFT_eSPI tft;

namespace
{
SemaphoreHandle_t displayMutex = nullptr;

class DisplayLock
{
public:
    DisplayLock()
    {
        if (displayMutex)
            xSemaphoreTakeRecursive(displayMutex, portMAX_DELAY);
    }

    ~DisplayLock()
    {
        if (displayMutex)
            xSemaphoreGiveRecursive(displayMutex);
    }
};

struct StatusTheme
{
    uint16_t background;
    uint16_t surface;
    uint16_t accent;
    const char *title;
    const char *subtitle;
    int8_t tildeIndex;
};

StatusTheme getTheme()
{
    switch (getCurrentStatus())
    {
        case LIVRE:
            return {
                tft.color565(5, 30, 23),
                tft.color565(10, 54, 40),
                tft.color565(45, 216, 129),
                "LIVRE",
                "Pode entrar",
                -1
            };

        case REUNIAO:
            return {
                tft.color565(39, 12, 17),
                tft.color565(70, 22, 31),
                tft.color565(255, 89, 100),
                "REUNIAO",
                "Ocupado agora",
                5
            };

        case AUSENTE:
            return {
                tft.color565(38, 27, 7),
                tft.color565(67, 48, 12),
                tft.color565(255, 191, 63),
                "AUSENTE",
                "Volto em breve",
                -1
            };

        case NAO_PERTURBE:
            return {
                tft.color565(8, 24, 49),
                tft.color565(13, 43, 82),
                tft.color565(77, 141, 255),
                "NAO PERTURBE",
                "Preciso de foco",
                1
            };
    }

    return {
        TFT_BLACK,
        tft.color565(24, 24, 24),
        TFT_WHITE,
        "LIVRE",
        "Pode entrar",
        -1
    };
}

void drawTilde(uint16_t color, int16_t centerX, int16_t y)
{
    tft.drawLine(centerX - 6, y + 2, centerX - 3, y, color);
    tft.drawLine(centerX - 3, y, centerX + 1, y + 2, color);
    tft.drawLine(centerX + 1, y + 2, centerX + 5, y, color);
    tft.drawLine(centerX - 6, y + 3, centerX - 3, y + 1, color);
    tft.drawLine(centerX - 3, y + 1, centerX + 1, y + 3, color);
    tft.drawLine(centerX + 1, y + 3, centerX + 5, y + 1, color);
}

void drawStatusTitle(const StatusTheme &theme, int16_t y)
{
    constexpr uint8_t font = 4;

    tft.setTextFont(font);
    tft.setTextSize(1);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(TFT_WHITE, theme.surface);

    int16_t titleWidth = tft.textWidth(theme.title, font);
    int16_t titleX = (tft.width() - titleWidth) / 2;
    tft.drawString(theme.title, titleX, y, font);

    if (theme.tildeIndex >= 0)
    {
        String prefix = String(theme.title).substring(0, theme.tildeIndex);
        String accentedLetter = String(theme.title).substring(
            theme.tildeIndex,
            theme.tildeIndex + 1
        );

        int16_t tildeX =
            titleX +
            tft.textWidth(prefix, font) +
            tft.textWidth(accentedLetter, font) / 2;

        drawTilde(TFT_WHITE, tildeX, y - 3);
    }
}

String fitText(String text, uint8_t font, int16_t maxWidth)
{
    if (tft.textWidth(text, font) <= maxWidth)
        return text;

    while (text.length() > 1 &&
           tft.textWidth(text + "...", font) > maxWidth)
    {
        text.remove(text.length() - 1);
    }

    return text + "...";
}

void drawSignalBars(int16_t x, int16_t y, int32_t rssi, uint16_t color)
{
    int quality = constrain(2 * (rssi + 100), 0, 100);

    for (int bar = 0; bar < 4; ++bar)
    {
        int16_t barHeight = 4 + bar * 3;
        uint16_t barColor = quality >= (bar + 1) * 25
            ? color
            : tft.color565(70, 79, 96);

        tft.fillRoundRect(
            x + bar * 7,
            y + 13 - barHeight,
            5,
            barHeight,
            1,
            barColor
        );
    }
}
}

void initDisplay()
{
    displayMutex = xSemaphoreCreateRecursiveMutex();
    tft.init();
    tft.setRotation(1);
}

void drawStatusScreen()
{
    DisplayLock lock;
    StatusTheme theme = getTheme();
    int16_t width = tft.width();
    int16_t height = tft.height();

    tft.fillScreen(theme.background);

    // Elementos decorativos evitam um fundo totalmente chapado.
    tft.fillCircle(width - 18, 18, 54, theme.surface);
    tft.fillCircle(12, height - 8, 34, theme.surface);
    tft.fillRoundRect(18, 48, width - 36, height - 74, 18, theme.surface);
    tft.fillRoundRect(18, 48, width - 36, 6, 3, theme.accent);

    // Cabeçalho discreto.
    tft.setTextFont(2);
    tft.setTextSize(1);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(theme.accent, theme.background);
    String headerName = deviceName();
    headerName.toUpperCase();
    tft.drawString(fitText(headerName, 2, 210), 20, 15, 2);

    tft.fillCircle(width - 27, 23, 5, theme.accent);

    // Conteúdo principal.
    drawStatusTitle(theme, 70);

    tft.setTextFont(2);
    tft.setTextSize(1);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(tft.color565(205, 213, 225), theme.surface);
    tft.drawString(theme.subtitle, width / 2, 109, 2);

    tft.drawFastHLine(35, 133, width - 70, tft.color565(73, 82, 99));

    bool connected = WiFi.status() == WL_CONNECTED;
    String ssid = connected ? WiFi.SSID() : "Sem conexao";
    String ip = connected ? WiFi.localIP().toString() : "--";

    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(tft.color565(148, 163, 184), theme.surface);
    tft.drawString("REDE", 36, 145, 2);
    tft.drawString("IP", 36, 169, 2);

    tft.setTextDatum(TR_DATUM);
    tft.setTextColor(TFT_WHITE, theme.surface);
    tft.drawString(fitText(ssid, 2, 150), width - 36, 145, 2);
    tft.drawString(ip, width - 36, 169, 2);

    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(
        connected ? theme.accent : tft.color565(255, 89, 100),
        theme.surface
    );
    tft.drawString(connected ? "CONECTADO" : "DESCONECTADO", 36, 195, 2);

    if (connected)
        drawSignalBars(width - 63, 196, WiFi.RSSI(), theme.accent);
}

void drawBootStage(const String &title, const String &detail)
{
    DisplayLock lock;
    uint16_t background = tft.color565(8, 13, 26);
    uint16_t accent = tft.color565(124, 92, 255);

    tft.fillScreen(background);
    tft.fillCircle(tft.width() / 2, 67, 27, tft.color565(31, 27, 69));
    tft.drawCircle(tft.width() / 2, 67, 19, accent);
    tft.fillCircle(tft.width() / 2, 67, 5, accent);

    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, background);
    tft.drawString(title, tft.width() / 2, 118, 4);

    tft.setTextColor(tft.color565(163, 174, 197), background);
    tft.drawString(detail, tft.width() / 2, 158, 2);
}

void drawWifiSetupScreen(const String &apPassword)
{
    DisplayLock lock;
    uint16_t background = tft.color565(8, 13, 26);
    uint16_t surface = tft.color565(20, 28, 48);
    uint16_t accent = tft.color565(124, 92, 255);

    tft.fillScreen(background);
    tft.fillRoundRect(16, 16, tft.width() - 32, tft.height() - 32, 18, surface);
    tft.fillRoundRect(16, 16, tft.width() - 32, 6, 3, accent);

    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, surface);
    tft.drawString("CONFIGURAR WI-FI", tft.width() / 2, 51, 4);

    tft.setTextColor(tft.color565(163, 174, 197), surface);
    tft.drawString("Conecte o celular na rede:", tft.width() / 2, 92, 2);

    tft.setTextColor(accent, surface);
    tft.drawString(deviceHostname() + "-setup", tft.width() / 2, 119, 2);

    tft.setTextColor(tft.color565(163, 174, 197), surface);
    tft.drawString("Senha: " + apPassword, tft.width() / 2, 148, 2);
    tft.drawString("Abra: 192.168.4.1", tft.width() / 2, 177, 2);

    tft.fillCircle(tft.width() / 2, 207, 4, accent);
}

void drawOtaProgress(unsigned int progress)
{
    DisplayLock lock;
    static unsigned int lastProgress = 101;
    progress = min(progress, 100U);

    if (progress == lastProgress)
        return;

    if (progress == 0 || lastProgress == 101 || progress < lastProgress)
    {
        drawBootStage("ATUALIZANDO", "0%");
        tft.drawRoundRect(40, 190, tft.width() - 80, 14, 7, TFT_WHITE);
    }

    uint16_t background = tft.color565(8, 13, 26);
    tft.fillRect(95, 145, 130, 28, background);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(tft.color565(163, 174, 197), background);
    tft.drawString(String(progress) + "%", tft.width() / 2, 158, 2);
    tft.fillRoundRect(43, 193, tft.width() - 86, 8, 4, background);
    tft.fillRoundRect(
        43,
        193,
        (tft.width() - 86) * progress / 100,
        8,
        4,
        tft.color565(124, 92, 255)
    );
    lastProgress = progress;
}

void drawTouchCalibration(unsigned int step, int16_t x, int16_t y)
{
    DisplayLock lock;
    uint16_t background = tft.color565(8, 13, 26);
    uint16_t accent = tft.color565(124, 92, 255);

    tft.fillScreen(background);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, background);
    tft.drawString("CALIBRAR TOUCH", tft.width() / 2, 28, 4);
    tft.setTextColor(tft.color565(163, 174, 197), background);
    tft.drawString(
        "Toque e solte a cruz (" + String(step + 1) + "/4)",
        tft.width() / 2,
        55,
        2
    );

    tft.drawCircle(x, y, 13, accent);
    tft.drawCircle(x, y, 5, accent);
    tft.drawFastHLine(x - 19, y, 39, TFT_WHITE);
    tft.drawFastVLine(x, y - 19, 39, TFT_WHITE);
}

void drawTouchStatusMenu()
{
    DisplayLock lock;
    uint16_t background = tft.color565(8, 13, 26);
    uint16_t surface = tft.color565(20, 28, 48);

    tft.fillScreen(background);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, background);
    tft.drawString("ESCOLHA O STATUS", tft.width() / 2, 25, 4);

    struct Button
    {
        int16_t x;
        int16_t y;
        uint16_t color;
        const char *label;
    };

    const Button buttons[] = {
        {10, 52, tft.color565(45, 216, 129), "LIVRE"},
        {165, 52, tft.color565(255, 89, 100), "REUNIAO"},
        {10, 132, tft.color565(255, 191, 63), "AUSENTE"},
        {165, 132, tft.color565(77, 141, 255), "NAO PERTURBE"}
    };

    for (const Button &button : buttons)
    {
        tft.fillRoundRect(button.x, button.y, 145, 66, 14, surface);
        tft.drawRoundRect(button.x, button.y, 145, 66, 14, button.color);
        tft.setTextColor(button.color, surface);
        tft.drawString(
            button.label,
            button.x + 72,
            button.y + 33,
            2
        );
    }

    tft.setTextColor(tft.color565(120, 132, 155), background);
    tft.drawString("Toque fora para voltar", tft.width() / 2, 218, 2);
}
