#pragma once
#include <stdint.h>

// Какие экраны умеет прошивка и как на каждом размещается приборная панель.
// Панели нарисованы для 128x64; на экранах крупнее панель масштабируется, а свободное место
// занимают шифт-огни и дополнительные данные (src/host.cpp).

enum DisplayKind : uint8_t {
  DISPLAY_SSD1306 = 0,  // OLED 0.96" 128x64, I2C
  DISPLAY_SH1106,       // OLED 1.3" 128x64, I2C
  DISPLAY_ST7735,       // TFT 1.77" 128x160, SPI
  DISPLAY_ST7789,       // TFT 2.0" 240x320, SPI
  DISPLAY_GC9A01,       // TFT круглый 1.28" 240x240, SPI
  kDisplayKindCount
};

bool isOled(uint8_t kind);

// Поворот — в четвертях оборота: 0, 1 (90°), 2 (180°), 3 (−90°). Маленький OLED боком не ставится:
// в столбик 64x128 панели не помещаются.
bool rotationAllowed(uint8_t kind, uint8_t quarterTurns);

// Размер экрана так, как его видит зритель после поворота.
struct ScreenGeometry {
  int16_t width;
  int16_t height;
  bool round;
};
ScreenGeometry screenGeometry(uint8_t kind, uint8_t quarterTurns);

// Ширина кольца оборотов по краю круглого экрана.
const int kRoundRingWidth = 12;

// Где на экране стоит панель и во сколько раз она увеличена (в тысячных: 1875 = x1.875).
struct PanelPlacement {
  int16_t x, y;
  int16_t width, height;
  int16_t scale1000;
};
PanelPlacement panelPlacement(const ScreenGeometry& g);