#pragma once
#include <U8g2lib.h>

#include "theme.h"

// Экран в памяти произвольного размера (ширина и высота кратны 8). На нём рисуют кадр для
// цветных экранов и симулятора. Формат буфера тот же, что у OLED SSD1306: ряды высотой 8 точек,
// в ряду width байт, байт — столбик из 8 точек, младший бит сверху.
//
// Цветной холст кроме самих точек помнит краску каждой (Ink, 4 бита на точку): всё, что рисуется,
// получает краску, выбранную canvasInk(). Цвет краски определяет палитра кадра.
class FrameBuffer : public U8G2 {
 public:
  FrameBuffer(uint16_t width, uint16_t height, bool coloured = false);

  uint16_t width() const { return info_.pixel_width; }
  uint16_t height() const { return info_.pixel_height; }
  bool coloured() const { return plane_ != nullptr; }
  bool lit(int x, int y) const { return (bits_[(y >> 3) * info_.pixel_width + x] >> (y & 7)) & 1; }
  uint8_t inkAt(int x, int y) const {
    uint8_t pair = plane_[(static_cast<size_t>(y) * info_.pixel_width + x) >> 1];
    return (x & 1) ? pair >> 4 : pair & 0x0F;
  }
  // Краски строки y: width / 2 байт, в байте две точки, младшая половина — левая.
  const uint8_t* inkRow(int y) const { return plane_ + static_cast<size_t>(y) * info_.pixel_width / 2; }
  const uint16_t* palette() const { return palette_; }

  // Для самого холста: закрасить отрезок текущей краской (onlyDark — только точки, которые сейчас не светятся).
  void paint(int x, int y, int len, bool down, bool onlyDark);
  void clearInks(uint8_t ink = 0);
  void setPalette(const uint16_t colours[kInkCount]);

 private:
  u8x8_display_info_t info_;
  uint8_t* bits_;
  uint8_t* plane_;
  uint16_t palette_[kInkCount];
};

// Тип свечения (theme.h) и страница, по которым выбирается палитра кадра. page < 0 — без страницы.
void canvasTheme(uint8_t theme);
void canvasUsePage(int page);
// Краска для следующих точек. На холсте без красок (OLED) ничего не делает.
void canvasInk(uint8_t ink);
void canvasFillInks(U8G2& u, uint8_t ink);
// Начало кадра: гасит все точки и забывает краски.
void canvasClear(U8G2& u);
// Отдаёт кадр строкой, как отвечает на #SHOT прошивка (без перевода строки в конце):
//   "SHOT;<hex буфера>" — холст 128x64 без красок;
//   "SHOTC;ширина;высота;<палитра: по 4 hex-цифры RGB565 на краску>;<hex серий, см. shotcodec.h>" — цветной.
// emit вызывается с кусками текста.
void canvasShot(U8G2& u, int width, int height, void (*emit)(const char* text));