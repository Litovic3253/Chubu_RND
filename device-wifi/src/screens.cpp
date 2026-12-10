#include "screens.h"

#include "draw_util.h"
#include "frames.h"

// Одна строка правой колонки: подпись с линией слева от неё и время под ней.
static void drawTimeRow(Gfx& d, int top, const char* label, int32_t ms) {
  static const int kLeft = 56;
  char buf[16];
  d.setFont(u8g2_font_4x6_tr);
  int lx = kW - d.getStrWidth(label);
  d.drawStr(lx, top + 6, label);
  d.drawHLine(kLeft, top + 3, lx - 2 - kLeft);
  formatLapTime(ms, buf, sizeof buf);
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, top + 20, buf);
}

void drawSimple(Gfx& d, const Telemetry& t, bool invert) {
  static const int kGearLeft = 10, kGearRight = 54;
  char buf[12];

  d.drawFrame(0, 0, 8, kH);
  int h = rpmBarWidth(t.rpm, t.maxRpm, kH - 4);
  d.ink(INK_BAR);
  if (h > 0) d.drawBox(2, kH - 2 - h, 4, h);
  d.inkAuto();

  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_logisoso38_tr);
  d.drawStr(kGearLeft + (kGearRight - kGearLeft - d.getStrWidth(buf)) / 2, 42, buf);

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampSpeed(t.speed)));
  d.setFont(u8g2_font_7x14B_tn);
  d.drawStr(kGearLeft + (kGearRight - kGearLeft - d.getStrWidth(buf)) / 2, 62, buf);

  drawTimeRow(d, 0, "LAP", t.curLapMs);
  drawTimeRow(d, 21, "LAST", t.lastLapMs);
  drawTimeRow(d, 42, "BEST", t.bestLapMs);

  if (invert) invertAll(d);
}

void drawDrive(Gfx& d, const Telemetry& t, bool invert) {
  char buf[12];

  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_logisoso42_tr);
  drawCentered(d, 46, buf);

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampSpeed(t.speed)));
  d.setFont(u8g2_font_logisoso18_tn);
  d.drawStr(0, 30, buf);

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampRpm(t.rpm)));
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 30, buf);

  d.setFont(u8g2_font_5x7_tr);
  d.drawStr(0, 44, "SPD");
  drawRight(d, 44, "RPM");

  // Полоска оборотов внизу.
  d.drawFrame(0, 56, kW, 8);
  int w = rpmBarWidth(t.rpm, t.maxRpm, kW - 4);
  d.ink(INK_BAR);
  if (w > 0) d.drawBox(2, 58, w, 4);
  d.inkAuto();

  if (invert) invertAll(d);
}

void drawAnalog(Gfx& d, const Telemetry& t, bool invert) {
  static const int kCx = 46, kCy = 52, kR = 44;
  static const int kTicks = 8;      // делений между девятью рисками
  static const int kRightCx = 111;  // центр правой колонки
  char buf[12];

  // Шкала: верхняя половина окружности, риски слева (0) направо (максимум).
  d.drawCircle(kCx, kCy, kR, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
  for (int i = 0; i <= kTicks; i++) {
    float a = kPi - kPi * i / kTicks;
    int inner = (i % 2 == 0) ? kR - 7 : kR - 4;
    d.drawLine(kCx + lroundf(cosf(a) * inner), kCy - lroundf(sinf(a) * inner),
               kCx + lroundf(cosf(a) * kR), kCy - lroundf(sinf(a) * kR));
  }
  // Красная зона — вторая дуга внутри шкалы на последнем делении.
  d.ink(INK_BAD);
  for (int deg = 0; deg <= 180 / kTicks; deg += 2) {
    float a = kPi * deg / 180;
    d.drawPixel(kCx + lroundf(cosf(a) * (kR - 2)), kCy - lroundf(sinf(a) * (kR - 2)));
    d.drawPixel(kCx + lroundf(cosf(a) * (kR - 3)), kCy - lroundf(sinf(a) * (kR - 3)));
  }
  d.inkAuto();

  // Стрелка двойной толщины и ступица.
  float frac = rpmBarWidth(t.rpm, t.maxRpm, 1000) / 1000.0f;
  float a = kPi - kPi * frac;
  int nx = kCx + lroundf(cosf(a) * (kR - 9));
  int ny = kCy - lroundf(sinf(a) * (kR - 9));
  d.ink(INK_NEEDLE);
  d.drawLine(kCx, kCy, nx, ny);
  d.drawLine(kCx, kCy - 1, nx, ny - 1);
  d.drawLine(kCx + 1, kCy, nx + 1, ny);
  d.drawDisc(kCx, kCy, 3);
  d.inkAuto();

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampRpm(t.rpm)));
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, kCx, 63, buf);

  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_logisoso26_tr);
  drawAround(d, kRightCx, 30, buf);

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampSpeed(t.speed)));
  d.setFont(u8g2_font_7x14B_tn);
  drawAround(d, kRightCx, 48, buf);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, kRightCx, 57, "SPD");

  if (invert) invertAll(d);
}

void drawWheel(Gfx& d, const Telemetry& t, bool invert) {
  static const int kLights = 10, kLightW = 10, kLightGap = 2, kLightsLeft = 5, kLightsY = 58;
  static const int kSpeedRight = 88;  // скорость занимает x 0..88
  static const int kBoxX = 92, kBoxY = 10, kBoxW = 36, kBoxH = 37;
  static const int kBarY = 1, kBarH = 6, kBarHalf = 62;
  static const int32_t kDeltaRangeMs = 2000;
  char buf[12];

  // Дельта сверху: полоса от центра, влево — быстрее лучшего круга, вправо — медленнее.
  int px = deltaBarPixels(t.deltaMs, kDeltaRangeMs, kBarHalf);
  d.drawVLine(kW / 2, kBarY - 1, kBarH + 2);
  d.drawVLine(kW / 2 - kBarHalf - 1, kBarY + 1, kBarH - 2);
  d.drawVLine(kW / 2 + kBarHalf + 1, kBarY + 1, kBarH - 2);
  d.ink(deltaInk(t.deltaMs));
  if (px > 0) d.drawBox(kW / 2 + 1, kBarY, px, kBarH);
  if (px < 0) d.drawBox(kW / 2 + px, kBarY, -px, kBarH);
  d.inkAuto();

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampSpeed(t.speed)));
  d.setFont(u8g2_font_logisoso32_tn);
  d.drawStr((kSpeedRight - d.getStrWidth(buf)) / 2, 44, buf);

  // Передача тёмным по залитой плашке.
  d.drawRBox(kBoxX, kBoxY, kBoxW, kBoxH, 4);
  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_logisoso28_tr);
  d.setFontMode(1);
  d.setDrawColor(0);
  d.drawStr(kBoxX + (kBoxW - d.getStrWidth(buf)) / 2, kBoxY + 33, buf);
  d.setDrawColor(1);
  d.setFontMode(0);

  formatDelta(t.deltaMs, buf, sizeof buf);

  d.inkOnce(deltaInk(t.deltaMs));
  d.setFont(u8g2_font_5x7_tr);
  d.drawStr((kSpeedRight - d.getStrWidth(buf)) / 2, 54, buf);

  // Шифт-индикаторы внизу.
  int lit = shiftLightCount(t.rpm, t.maxRpm, kLights);
  for (int i = 0; i < kLights; i++) {
    int x = kLightsLeft + i * (kLightW + kLightGap);
    d.ink(i < lit ? lightInk(i, kLights) : static_cast<uint8_t>(INK_DIM));
    if (i < lit) d.drawBox(x, kLightsY, kLightW, 6); else d.drawFrame(x, kLightsY, kLightW, 6);
  }
  d.inkAuto();

  if (invert) invertAll(d);
}

void drawMap(Gfx& d, const Telemetry& t, const TrackMap& map, bool invert) {
  static const int kAreaX = 2, kAreaY = 2, kAreaW = 84, kAreaH = 60;
  static const int kMaxGap = 3;     // через сколько пропущенных точек линию не тянем
  static const int kRightCx = 109;  // центр правой колонки
  char buf[16];

  if (!t.hasExt) {
    drawNeedFormula(d);
    return;
  }

  if (map.count() < 3) {
    d.setFont(u8g2_font_5x7_tr);
    d.setFont(smallTextFont());
    drawAround(d, kAreaX + kAreaW / 2, 22, text(TXT_DRIVE_A_LAP));
    drawAround(d, kAreaX + kAreaW / 2, 32, text(TXT_TO_DRAW_MAP));
    // Что реально пришло от SimHub: если X и Z нулевые или P не меняется, карта не начнётся.
    d.setFont(u8g2_font_4x6_tr);
    snprintf(buf, sizeof buf, "X%ld Z%ld", static_cast<long>(t.carX), static_cast<long>(t.carZ));
    drawAround(d, kAreaX + kAreaW / 2, 48, buf);
    snprintf(buf, sizeof buf, "P%ld N%d", static_cast<long>(t.trackPos), map.count());
    drawAround(d, kAreaX + kAreaW / 2, 58, buf);
  } else {
    int firstI = -1, prevI = -1, firstX = 0, firstY = 0, prevX = 0, prevY = 0;
    for (int i = 0; i < TrackMap::kBuckets; i++) {
      int x, y;
      if (!map.point(i, kAreaW, kAreaH, x, y)) continue;
      x += kAreaX;
      y += kAreaY;
      if (prevI >= 0 && i - prevI <= kMaxGap) d.drawLine(prevX, prevY, x, y); else d.drawPixel(x, y);
      if (firstI < 0) {
        firstI = i;
        firstX = x;
        firstY = y;
      }
      prevI = i;
      prevX = x;
      prevY = y;
    }
    // Замыкаем круг: последняя записанная точка с первой.
    if (firstI >= 0 && firstI + TrackMap::kBuckets - prevI <= kMaxGap) {
      d.drawLine(prevX, prevY, firstX, firstY);
    }

    int cx, cy;
    if (map.project(t.carX, t.carZ, kAreaW, kAreaH, cx, cy)) {
      // Машина: точка с тёмной обводкой, чтобы не сливалась с линией трассы.
      d.setDrawColor(0);
      d.drawDisc(cx + kAreaX, cy + kAreaY, 4);
      d.setDrawColor(1);
      d.drawDisc(cx + kAreaX, cy + kAreaY, 2);
    }
  }

  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_logisoso22_tr);
  drawAround(d, kRightCx, 24, buf);

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampSpeed(t.speed)));
  d.setFont(u8g2_font_7x14B_tn);
  drawAround(d, kRightCx, 40, buf);

  snprintf(buf, sizeof buf, "P%ld", static_cast<long>(t.position));
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, kRightCx, 52, buf);
  formatLaps(t, buf, sizeof buf);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, kRightCx, 62, buf);

  if (invert) invertAll(d);
}

void drawRound(Gfx& d, const Telemetry& t, bool invert) {
  static const int kCx = 24, kCy = 23, kR = 22;
  static const int kSweep = 270;      // шкала от «7 часов» по часовой до «5 часов»
  static const int kRedFrom = 243;    // последние 10% — красная зона
  static const int kLabelX = 52;
  char buf[16];

  int fill = rpmBarWidth(t.rpm, t.maxRpm, kSweep);
  for (int deg = 0; deg <= kSweep; deg += 2) {
    float a = (225 - deg) * kPi / 180;
    float c = cosf(a), s = sinf(a);
    d.drawPixel(kCx + lroundf(c * kR), kCy - lroundf(s * kR));
    d.ink(deg >= kRedFrom ? INK_BAD : INK_BAR);
    if (deg >= kRedFrom) d.drawPixel(kCx + lroundf(c * (kR + 1)), kCy - lroundf(s * (kR + 1)));
    if (deg <= fill && fill > 0) {
      d.drawLine(kCx + lroundf(c * (kR - 5)), kCy - lroundf(s * (kR - 5)),
                 kCx + lroundf(c * (kR - 1)), kCy - lroundf(s * (kR - 1)));
    }
    d.inkAuto();
  }

  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_logisoso22_tr);
  drawAround(d, kCx, kCy + 11, buf);

  // Правая колонка: скорость, обороты, время круга.
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(kLabelX, 10, "SPD");
  d.drawStr(kLabelX, 25, "RPM");
  d.drawStr(kLabelX, 40, "LAP");
  d.setFont(u8g2_font_7x14B_tn);
  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampSpeed(t.speed)));
  drawRight(d, 13, buf);
  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampRpm(t.rpm)));
  drawRight(d, 28, buf);
  formatLapTime(t.curLapMs, buf, sizeof buf);
  drawRight(d, 43, buf);

  // Нижняя строка: последний круг, отставание, лучший круг.
  d.drawHLine(0, 47, kW);
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(0, 55, "LAST");
  drawCentered(d, 55, "GAP");
  drawRight(d, 55, "BEST");
  d.setFont(u8g2_font_5x7_tr);
  formatLapTime(t.lastLapMs, buf, sizeof buf);
  d.drawStr(0, 63, buf);
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  drawCentered(d, 63, buf);
  formatLapTime(t.bestLapMs, buf, sizeof buf);
  drawRight(d, 63, buf);

  if (invert) invertAll(d);
}

// Одно колесо: температура крупно, справа давление и износ, внизу полоска износа.
static void drawTyreCell(Gfx& d, int x0, int y0, int32_t temp, int32_t pressTenths, int32_t wear) {
  static const int kCellW = 50;
  char buf[12];

  if (temp < 0) temp = 0;
  if (temp > 999) temp = 999;
  snprintf(buf, sizeof buf, "%ld", static_cast<long>(temp));
  d.setFont(u8g2_font_logisoso16_tn);
  d.drawStr(x0, y0 + 16, buf);

  if (pressTenths < 0) pressTenths = 0;
  if (pressTenths > 9999) pressTenths = 9999;
  snprintf(buf, sizeof buf, "%ld.%ld", static_cast<long>(pressTenths / 10), static_cast<long>(pressTenths % 10));
  d.setFont(u8g2_font_5x7_tr);
  d.drawStr(x0 + kCellW - d.getStrWidth(buf), y0 + 7, buf);

  if (wear < 0) wear = 0;
  if (wear > 100) wear = 100;
  snprintf(buf, sizeof buf, "%ld%%", static_cast<long>(wear));
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(x0 + kCellW - d.getStrWidth(buf), y0 + 16, buf);

  d.drawFrame(x0, y0 + 20, kCellW, 6);
  int w = static_cast<int>(wear * (kCellW - 4) / 100);
  d.ink(INK_BAR);
  if (w > 0) d.drawBox(x0 + 2, y0 + 22, w, 2);
  d.inkAuto();
}

void drawTyres(Gfx& d, const Telemetry& t, bool invert) {
  static const int kLeftX = 0, kRightX = 76, kFrontY = 0, kRearY = 36;

  if (!t.hasExt) {
    drawNeedFormula(d);
    return;
  }

  drawTyreCell(d, kLeftX, kFrontY, t.tyreTemp[0], t.tyrePress[0], t.tyreWear[0]);
  drawTyreCell(d, kRightX, kFrontY, t.tyreTemp[1], t.tyrePress[1], t.tyreWear[1]);
  drawTyreCell(d, kLeftX, kRearY, t.tyreTemp[2], t.tyrePress[2], t.tyreWear[2]);
  drawTyreCell(d, kRightX, kRearY, t.tyreTemp[3], t.tyrePress[3], t.tyreWear[3]);

  // Машина сверху по центру: кузов и четыре колеса.
  d.drawRFrame(57, 6, 12, 52, 3);
  d.drawBox(53, 10, 4, 10);
  d.drawBox(69, 10, 4, 10);
  d.drawBox(53, 44, 4, 10);
  d.drawBox(69, 44, 4, 10);

  if (invert) invertAll(d);
}

// Крест из двух толстых диагоналей с центром (cx, cy) и полуразмером half.
static void drawCrossEye(Gfx& d, int cx, int cy, int half) {
  static const int kThick = 2;  // линии по kThick пикселей в обе стороны от оси
  for (int o = -kThick; o <= kThick; o++) {
    d.drawLine(cx - half + o, cy - half, cx + half + o, cy + half);
    d.drawLine(cx - half + o, cy + half, cx + half + o, cy - half);
  }
}

void drawGearEyes(Gfx& d, const Telemetry& t, uint32_t now) {
  static const int kGearRight = 56;            // передача занимает x 0..56
  static const int kEyeCx[2] = {78, 110};
  static const int kEyeCy = 32;
  static const int kLevels = 4;                // 0..3 — нарастание, 4 — шифт-пойнт
  static const uint32_t kBlinkEveryMs = 3200, kBlinkMs = 160;
  char buf[2] = {gearChar(t), '\0'};

  d.setFont(u8g2_font_logisoso50_tr);
  d.drawStr((kGearRight - d.getStrWidth(buf)) / 2, 57, buf);

  int level = shiftLightCount(t.rpm, t.maxRpm, kLevels);

  // Дрожь: с третьего уровня, на шифт-пойнте сильнее. Меняется каждые 40 мс.
  int dx = 0, dy = 0;
  if (level >= 3) {
    uint32_t h = (now / 40) * 2654435761u;
    int amp = level >= kLevels ? 2 : 1;
    dx = static_cast<int>((h >> 8) % (2 * amp + 1)) - amp;
    dy = static_cast<int>((h >> 16) % (2 * amp + 1)) - amp;
  }

  if (level >= kLevels) {
    d.ink(INK_BAD);
    for (int cx : kEyeCx) drawCrossEye(d, cx + dx, kEyeCy + dy, 13);
    d.inkAuto();
    return;
  }

  int w = 22, h = 30;
  if (level >= 2) {
    w = 24;
    h = 36;
  }
  // Моргание — только пока глазки спокойные.
  uint32_t phase = now % kBlinkEveryMs;
  if (level < 2 && phase < kBlinkMs) {
    int half = kBlinkMs / 2;
    int k = static_cast<int>(phase) < half ? half - static_cast<int>(phase) : static_cast<int>(phase) - half;
    h = h * k / half;
    if (h < 2) h = 2;
  }
  int r = (h - 2) / 2;
  if (r > 7) r = 7;
  for (int cx : kEyeCx) {
    int x = cx + dx - w / 2;
    int y = kEyeCy + dy - h / 2;
    if (r < 1) d.drawBox(x, y, w, h); else d.drawRBox(x, y, w, h, r);
  }
}

// Эмблема: скруглённая рамка и буква H с расходящимися кверху стойками.
static void drawHondaBadge(Gfx& d, int ox, int oy) {
  d.drawRFrame(ox, oy, 25, 21, 6);
  d.drawRFrame(ox + 1, oy + 1, 23, 19, 5);
  for (int o = 0; o < 3; o++) {
    d.drawLine(ox + 6 + o, oy + 4, ox + 8 + o, oy + 16);
    d.drawLine(ox + 16 + o, oy + 4, ox + 14 + o, oy + 16);
  }
  d.drawBox(ox + 8, oy + 9, 9, 3);
}

void drawCivic(Gfx& d, const Telemetry& t, bool invert) {
  static const int kTachCx = 63, kTachCy = 33, kTachR = 29;
  static const int kSpeedCx = 112, kSpeedCy = 36, kSpeedR = 15;
  static const float kStart = 210 * kPi / 180;  // шкалы идут от «8 часов» по часовой
  static const float kSweep = 240 * kPi / 180;  // до «4 часов»
  static const int kTachTicks = 10, kSpeedTicks = 8;
  static const int32_t kSpeedMax = 240;
  static const int32_t kDefaultRedline = 8400;  // красная зона настоящего EK9
  char buf[12];

  // --- Тахометр ---
  int32_t scale = tachScaleMax(t.maxRpm);
  d.drawCircle(kTachCx, kTachCy, kTachR);
  d.setFont(u8g2_font_4x6_tr);
  for (int i = 0; i <= kTachTicks; i++) {
    float a = kStart - kSweep * i / kTachTicks;
    d.drawLine(arcX(kTachCx, a, kTachR - (i % 2 ? 3 : 5)), arcY(kTachCy, a, kTachR - (i % 2 ? 3 : 5)),
               arcX(kTachCx, a, kTachR - 1), arcY(kTachCy, a, kTachR - 1));
    if (i % 2 == 0) {
      snprintf(buf, sizeof buf, "%ld", static_cast<long>(scale / 1000 * i / kTachTicks));
      d.drawStr(arcX(kTachCx, a, kTachR - 10) - d.getStrWidth(buf) / 2, arcY(kTachCy, a, kTachR - 10) + 3, buf);
    }
  }
  // Красная зона: утолщённая дуга от отсечки до конца шкалы.
  int32_t redline = t.maxRpm > 0 ? t.maxRpm : kDefaultRedline;
  float redFrom = kSweep * redline / scale;
  d.ink(INK_BAD);
  for (float s = redFrom; s <= kSweep; s += 0.03f) {
    float a = kStart - s;
    d.drawLine(arcX(kTachCx, a, kTachR - 4), arcY(kTachCy, a, kTachR - 4),
               arcX(kTachCx, a, kTachR - 1), arcY(kTachCy, a, kTachR - 1));
  }
  d.inkAuto();
  // Передача в нижнем секторе, где шкалы нет.
  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_7x14B_tr);
  drawAround(d, kTachCx, kTachCy + 27, buf);
  // Стрелка.
  float tachFrac = rpmBarWidth(t.rpm, scale, 1000) / 1000.0f;
  float ta = kStart - kSweep * tachFrac;
  int tx = arcX(kTachCx, ta, kTachR - 7), ty = arcY(kTachCy, ta, kTachR - 7);
  d.ink(INK_NEEDLE);
  d.drawLine(kTachCx, kTachCy, tx, ty);
  d.drawLine(kTachCx + 1, kTachCy, tx + 1, ty);
  d.drawLine(kTachCx, kTachCy + 1, tx, ty + 1);
  d.drawDisc(kTachCx, kTachCy, 3);
  d.inkAuto();

  // --- Спидометр ---
  d.drawCircle(kSpeedCx, kSpeedCy, kSpeedR);
  for (int i = 0; i <= kSpeedTicks; i++) {
    float a = kStart - kSweep * i / kSpeedTicks;
    d.drawLine(arcX(kSpeedCx, a, kSpeedR - 3), arcY(kSpeedCy, a, kSpeedR - 3),
               arcX(kSpeedCx, a, kSpeedR - 1), arcY(kSpeedCy, a, kSpeedR - 1));
  }
  int32_t speed = clampSpeed(t.speed);
  float speedFrac = rpmBarWidth(speed, kSpeedMax, 1000) / 1000.0f;
  float sa = kStart - kSweep * speedFrac;
  d.ink(INK_NEEDLE);
  d.drawLine(kSpeedCx, kSpeedCy, arcX(kSpeedCx, sa, kSpeedR - 4), arcY(kSpeedCy, sa, kSpeedR - 4));
  d.drawDisc(kSpeedCx, kSpeedCy, 2);
  d.inkAuto();
  snprintf(buf, sizeof buf, "%ld", static_cast<long>(speed));
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, kSpeedCx, 63, buf);

  // --- Левая часть: эмблема, шильдик, позиция и круг ---
  drawHondaBadge(d, 3, 1);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, 15, 31, "TYPE R");
  d.drawHLine(3, 33, 25);
  snprintf(buf, sizeof buf, "P%ld", static_cast<long>(t.position));
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, 15, 44, buf);
  d.drawFrame(1, 49, 30, 12);
  formatLaps(t, buf, sizeof buf);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, 16, 58, buf);

  if (invert) invertAll(d);
}

void drawFrames(Gfx& d, const Telemetry& t, bool invert) {
  int frame = frameForRpm(t.rpm, t.maxRpm, kFrameCount);
  d.drawBitmap(0, 0, kW / 8, kH, kFrames[frame]);
  if (invert) invertAll(d);
}

void drawLaps(Gfx& d, const Telemetry& t) {
  char buf[16];
  char line[24];

  formatLapTime(t.curLapMs, buf, sizeof buf);
  d.setFont(u8g2_font_logisoso20_tn);
  drawCentered(d, 22, buf);

  d.setFont(u8g2_font_6x12_tr);
  formatLapTime(t.lastLapMs, buf, sizeof buf);
  snprintf(line, sizeof line, "LAST %s", buf);
  d.drawStr(0, 36, line);
  formatLapTime(t.bestLapMs, buf, sizeof buf);
  snprintf(line, sizeof line, "BEST %s", buf);
  d.drawStr(0, 48, line);

  formatDelta(t.deltaMs, buf, sizeof buf);

  d.inkOnce(deltaInk(t.deltaMs));
  d.drawStr(0, 63, buf);
  formatLaps(t, line, sizeof line);
  drawCentered(d, 63, line);
  snprintf(line, sizeof line, "P%ld", static_cast<long>(t.position));
  drawRight(d, 63, line);
}

// Номера страниц. 0..10 — свои, 11..31 — панели SimHub в порядке папки DashTemplates.
//  0 SimpleDash        1 вождение          2 круги            3 стрелочный тахометр
//  4 гоночный руль     5 карта трассы      6 круглый тахометр 7 шины
//  8 передача и глазки 9 Civic Type R     10 картинки по оборотам
// 11 AIM GS-DASH      12 AIM MXS          13 AudiConcept     14 ConceptDash
// 15 ControlCenter    16 Ferrari 599xx    17 GaugeLand       18 MYTEC C127
// 19 MYTEC D153       20 MobileDash       21 соперники рядом 22 перегрузки
// 23 BOSCH DDU8       24 FordGT           25 топливо         26 Hud
// 27 таблица гонки    28 мини-таблица     29 секторы         30 грузовик
// 31 компьютер
const uint8_t kPageCount = 32;

void drawPage(Gfx& d, int page, const Telemetry& t, const Extras& x, const TrackMap& map, bool flash, uint32_t now) {
  switch (page) {
    case 0: drawSimple(d, t, flash); break;
    case 1: drawDrive(d, t, flash); break;
    case 2: drawLaps(d, t); break;
    case 3: drawAnalog(d, t, flash); break;
    case 4: drawWheel(d, t, flash); break;
    case 5: drawMap(d, t, map, flash); break;
    case 6: drawRound(d, t, flash); break;
    case 7: drawTyres(d, t, flash); break;
    case 8: drawGearEyes(d, t, now); break;  // вместо мигания кадра — кресты в глазах
    case 9: drawCivic(d, t, flash); break;
    case 10: drawFrames(d, t, flash); break;
    case 11: drawAimGs(d, t, x, flash); break;
    case 12: drawAimMxs(d, t, x, flash); break;
    case 13: drawAudi(d, t, x, flash); break;
    case 14: drawConcept(d, t, x, flash); break;
    case 15: drawControl(d, t, x, flash); break;
    case 16: drawFerrari(d, t, x, flash); break;
    case 17: drawGaugeLand(d, t, x, flash); break;
    case 18: drawMytecC127(d, t, x, flash); break;
    case 19: drawMytecD153(d, t, x, flash); break;
    case 20: drawMobile(d, t, x, flash); break;
    case 21: drawRelative(d, t, x, flash); break;
    case 22: drawAccel(d, t, x, flash); break;
    case 23: drawBosch(d, t, x, flash); break;
    case 24: drawFordGt(d, t, x, flash); break;
    case 25: drawFuelBox(d, t, x, flash); break;
    case 26: drawHud(d, t, x, flash); break;
    case 27: drawBoard(d, t, x, flash); break;
    case 28: drawMiniBoard(d, t, x, flash); break;
    case 29: drawSectors(d, t, x, flash); break;
    case 30: drawTruck(d, t, x, flash); break;
    default: drawSystem(d, t, x, flash); break;
  }
}
void drawToast(Gfx& d, const char* message) {
  d.setFont(toastFont());
  drawCentered(d, 40, message);
}

void drawBadData(Gfx& d, const char* rawLine) {
  static const size_t kCols = 21;
  d.setFont(titleFont());
  d.drawStr(0, 12, text(TXT_BAD_DATA));
  d.setFont(u8g2_font_6x10_tr);
  size_t len = strlen(rawLine);
  char row[kCols + 1];
  for (size_t r = 0; r < 4 && r * kCols < len; r++) {
    strncpy(row, rawLine + r * kCols, kCols);
    row[kCols] = '\0';
    d.drawStr(0, 26 + static_cast<int>(r) * 11, row);
  }
}
