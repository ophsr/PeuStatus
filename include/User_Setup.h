#pragma once

// ESP32-S3 + ILI9341 240x320, conforme o projeto de referência.
#define USE_FSPI_PORT
#define ILI9341_DRIVER

#define TFT_WIDTH  240
#define TFT_HEIGHT 320

#define TFT_MOSI 45
#define TFT_SCLK 3
#define TFT_MISO 46

#define TFT_CS  14
#define TFT_DC  47
#define TFT_RST 21

#define TFT_SPI_MODE SPI_MODE0
#define SPI_FREQUENCY       10000000
#define SPI_READ_FREQUENCY   8000000
#define SPI_TOUCH_FREQUENCY  2500000

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define SMOOTH_FONT
