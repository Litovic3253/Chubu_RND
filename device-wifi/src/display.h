#pragma once
#include <U8g2lib.h>

#include "devconfig.h"
#include "screen.h"

// Экран устройства: холст, на котором рисуется кадр, и его размер глазами зрителя.
struct Screen {
  U8G2* canvas;
  ScreenGeometry geo;
};

// Создаёт и запускает экран по настройкам платы. Вызывать один раз.
Screen displayBegin(const DeviceConfig& c);
// Показывает нарисованный на холсте кадр; invert — негатив на весь экран (настройка «Режим»).
void displayFlush(bool invert = false);
// Яркость 1..10: у OLED — контраст, у цветного экрана — ШИМ подсветки (если её вывод подключён к плате).
void displayBrightness(uint8_t level);
// То же, но ещё и доля этой яркости 0..1000 — чтобы экран плавно разгорался (заставка).
void displayGlow(uint8_t level, int per1000);