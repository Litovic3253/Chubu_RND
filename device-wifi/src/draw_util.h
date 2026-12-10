#pragma once
// Общие мелочи для рисования страниц (screens.cpp, screens_simhub.cpp).
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"

#include "format.h"
#include "protocol.h"
#include "texts.h"

static const int kW = 128;
static const int kH = 64;
static const float kPi = 3.14159265f;

// Выравнивание текста. При масштабе 1 позиция считается в точках страницы, как всегда; на
// увеличенной панели строка привязывается к точке прямо на экране — так край получается ровным.
static inline void drawCentered(Gfx& d, int y, const char* s) {
  if (d.exact()) d.drawStr((kW - d.getStrWidth(s)) / 2, y, s); else d.drawStrAligned(kW / 2, y, s, 1);
}

static inline void drawRight(Gfx& d, int y, const char* s) {
  if (d.exact()) d.drawStr(kW - d.getStrWidth(s), y, s); else d.drawStrAligned(kW, y, s, 2);
}

// Текст, прижатый правым краем к координате x.
static inline void drawRightAt(Gfx& d, int x, int y, const char* s) {
  if (d.exact()) d.drawStr(x - d.getStrWidth(s), y, s); else d.drawStrAligned(x, y, s, 2);
}

// Текст по центру вокруг заданной координаты x.
static inline void drawAround(Gfx& d, int cx, int y, const char* s) {
  if (d.exact()) d.drawStr(cx - d.getStrWidth(s) / 2, y, s); else d.drawStrAligned(cx, y, s, 1);
}

// До первых данных передача не задана — показываем нейтраль.
static inline char gearChar(const Telemetry& t) { return t.gear ? t.gear : 'N'; }

static inline int32_t clampSpeed(int32_t speed) {
  if (speed < 0) speed = -speed;
  return speed > 999 ? 999 : speed;
}

static inline int32_t clampRpm(int32_t rpm) {
  if (rpm < 0) return 0;
  return rpm > 99999 ? 99999 : rpm;
}

static inline int32_t clampTo(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Вспышка на шифт-пойнте: кадр инвертируется; на цветном экране фон вспыхивает красным.
static inline void invertAll(Gfx& d) {
  d.ink(INK_BAD);
  d.setDrawColor(2);
  d.drawBox(0, 0, kW, kH);
  d.setDrawColor(1);
  d.inkAuto();
}

static inline void formatLaps(const Telemetry& t, char* buf, size_t n) {
  if (t.totalLaps > 0) {
    snprintf(buf, n, "L%ld/%ld", static_cast<long>(t.lap), static_cast<long>(t.totalLaps));
  } else {
    snprintf(buf, n, "L%ld", static_cast<long>(t.lap));
  }
}

// Страница требует данных, которых SimHub не прислал: формула старая или игра их не отдаёт.
static inline void drawNoData(Gfx& d, Text what, Text hint1, Text hint2) {
  d.setFont(textFont());
  drawCentered(d, 20, text(what));
  drawCentered(d, 36, text(hint1));
  drawCentered(d, 48, text(hint2));
}

static inline void drawNeedFormula(Gfx& d) { drawNoData(d, TXT_NO_EXTRA, TXT_UPDATE_FORMULA_IN, TXT_SIMHUB_MESSAGE_JS); }

// Конец радиуса длиной r под углом a (радианы, против часовой, 0 — вправо).
static inline int arcX(int cx, float a, float r) { return cx + lroundf(cosf(a) * r); }
static inline int arcY(int cy, float a, float r) { return cy - lroundf(sinf(a) * r); }