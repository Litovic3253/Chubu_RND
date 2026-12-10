#pragma once
#include <stddef.h>
#include <stdint.h>

// Способы появления заставки (splash.h) — одни и те же для слова и логотипа. Работают прямо с
// точками кадра в формате буфера U8g2: ряды высотой 8 точек, в ряду w байт, байт — столбик из 8
// точек, младший бит сверху.
//
// Тот же код повторён в программе на ПК для предпросмотра (app/src/core/splashRender.ts) и
// сверяется с симулятором точка в точку (tools/sim/splash_fixture.py) — менять вместе.

struct FxBuf {
  uint8_t* bits;
  int w, h;
  size_t bytes() const { return static_cast<size_t>(w) * h / 8; }
  bool get(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h && ((bits[(y >> 3) * w + x] >> (y & 7)) & 1); }
  void set(int x, int y) {
    if (x >= 0 && y >= 0 && x < w && y < h) bits[(y >> 3) * w + x] |= static_cast<uint8_t>(1 << (y & 7));
  }
  void reset(int x, int y) {
    if (x >= 0 && y >= 0 && x < w && y < h) bits[(y >> 3) * w + x] &= static_cast<uint8_t>(~(1 << (y & 7)));
  }
};

// Что появляется: слово (куски — буквы) или логотип (куски — 8 полос: вдоль — слева направо,
// поперёк — сверху вниз).
struct FxContent {
  int count;           // кусков
  bool text;           // слово, а не логотип
  int bx, by, bw, bh;  // где содержимое стоит на экране
  void* ctx;
  // Нарисовать в кадр кусок piece (-1 — всё) со сдвигом (dx, dy); rows — полосы логотипа поперёк.
  void (*draw)(void* ctx, int piece, bool rows, int dx, int dy);
  // Где кусок начинается и где кончается: у букв и полос вдоль — по x, у полос поперёк — по y.
  void (*span)(void* ctx, int piece, bool rows, int* from, int* to);
};

static const int kLogoPieces = 8;

uint32_t fxHash(uint32_t x);
// Падение с отскоками: доля 0..1000 -> высота 0..1000 (1000 — лежит на месте).
int fxBounce(int q);

// Кадр заставки способом effect (SplashEffect) при доле появления p (0..1000), через t мс от начала
// куска. Кадр out должен быть чистым; scratch — запасной буфер на out.bytes() байт.
// Возвращает долю яркости (0..1000), которую дать OLED: при проявлении он ещё и разгорается.
int splashCompose(FxBuf& out, uint8_t* scratch, const FxContent& c, uint8_t effect, int p, uint32_t t);
