#include <TFT_eSPI.h>

#include "status.h"

TFT_eSPI tft;

namespace
{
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
    switch (currentStatus)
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
}

void initDisplay()
{
    tft.init();
    tft.setRotation(1);
}

void drawStatusScreen()
{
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
    tft.drawString("PEU STATUS", 20, 15, 2);

    tft.fillCircle(width - 27, 23, 5, theme.accent);

    // Conteúdo principal.
    drawStatusTitle(theme, 93);

    tft.setTextFont(2);
    tft.setTextSize(1);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(tft.color565(205, 213, 225), theme.surface);
    tft.drawString(theme.subtitle, width / 2, 150, 2);

    // Pequeno indicador inferior na cor do status.
    tft.fillRoundRect(width / 2 - 22, 184, 44, 4, 2, theme.accent);
}
