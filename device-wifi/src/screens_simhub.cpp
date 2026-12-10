// Приборные панели SimHub (папка DashTemplates), перерисованные под монохромный экран 128x64.
// Каждая функция названа по панели-образцу и повторяет её раскладку, насколько позволяет место.
#include "screens.h"

#include "draw_util.h"

// --- Форматирование -----------------------------------------------------------------------

static void gearStr(const Telemetry& t, char* buf) {
  buf[0] = gearChar(t);
  buf[1] = '\0';
}

static void fmtInt(char* buf, size_t n, int32_t v) { snprintf(buf, n, "%ld", static_cast<long>(v)); }

// 315 -> "31.5"
static void fmtTenths(char* buf, size_t n, int32_t tenths) {
  tenths = clampTo(tenths, 0, 99999);
  snprintf(buf, n, "%ld.%ld", static_cast<long>(tenths / 10), static_cast<long>(tenths % 10));
}

// 265 -> "2.65"
static void fmtHundredths(char* buf, size_t n, int32_t v) {
  v = clampTo(v, 0, 99999);
  snprintf(buf, n, "%ld.%02ld", static_cast<long>(v / 100), static_cast<long>(v % 100));
}

// Отрыв в секундах с одним знаком: "-1.8", "+0.6"; дальше ±99.9 не показываем.
static void fmtGap(char* buf, size_t n, int32_t ms) {
  int32_t tenths = clampTo((ms < 0 ? -ms : ms) / 100, 0, 999);
  snprintf(buf, n, "%c%ld.%ld", ms < 0 ? '-' : '+', static_cast<long>(tenths / 10), static_cast<long>(tenths % 10));
}

// Перегрузка: 135 -> "1.35", знак отдельно.
static void fmtG(char* buf, size_t n, int32_t g100) {
  int32_t a = clampTo(g100 < 0 ? -g100 : g100, 0, 999);
  snprintf(buf, n, "%c%ld.%02ld", g100 < 0 ? '-' : '+', static_cast<long>(a / 100), static_cast<long>(a % 100));
}

// Длительность: до часа "30:30" (мин:с), дальше "1:05" (ч:мин).
static void fmtDuration(char* buf, size_t n, int32_t seconds) {
  seconds = clampTo(seconds, 0, 359999);
  if (seconds < 3600) {
    snprintf(buf, n, "%ld:%02ld", static_cast<long>(seconds / 60), static_cast<long>(seconds % 60));
  } else {
    snprintf(buf, n, "%ldh%02ld", static_cast<long>(seconds / 3600), static_cast<long>(seconds / 60 % 60));
  }
}

// Число из данных машины или прочерк, если SimHub их не прислал.
static void fmtCar(char* buf, size_t n, const Extras& x, int32_t v) {
  if (x.hasCar) fmtInt(buf, n, v); else snprintf(buf, n, "--");
}

// --- Примитивы ----------------------------------------------------------------------------

// Тёмный текст по залитому фону.
static void darkStr(Gfx& d, int x, int y, const char* s) {
  d.setFontMode(1);
  d.setDrawColor(0);
  d.drawStr(x, y, s);
  d.setDrawColor(1);
  d.setFontMode(0);
}

// Рамка с заполнением value из max.
static void hBar(Gfx& d, int x, int y, int w, int h, int32_t value, int32_t max) {
  d.drawFrame(x, y, w, h);
  int fill = rpmBarWidth(value, max, w - 4);
  d.ink(INK_BAR);
  if (fill > 0) d.drawBox(x + 2, y + 2, fill, h - 4);
  d.inkAuto();
}

// Вертикальный столбик, заполняется снизу краской ink: педали.
static void vBar(Gfx& d, int x, int y, int w, int h, int32_t pct, uint8_t ink) {
  d.drawFrame(x, y, w, h);
  int fill = static_cast<int>(clampTo(pct, 0, 100) * (h - 2) / 100);
  d.ink(ink);
  if (fill > 0) d.drawBox(x + 1, y + h - 1 - fill, w - 2, fill);
  d.inkAuto();
}

// Ряд из n сегментов; первые lit залиты, остальные — контуром.
static void segments(Gfx& d, int x, int y, int n, int w, int h, int gap, int lit) {
  for (int i = 0; i < n; i++) {
    int sx = x + i * (w + gap);
    d.ink(i < lit ? lightInk(i, n) : static_cast<uint8_t>(INK_DIM));
    if (i < lit) d.drawBox(sx, y, w, h); else d.drawFrame(sx, y, w, h);
  }
  d.inkAuto();
}

static const float kDialStart = 210 * kPi / 180;  // шкалы идут от «8 часов» по часовой
static const float kDialSweep = 240 * kPi / 180;  // до «4 часов»

// Круглый прибор: окружность, риски, красная зона с redFrom (доля шкалы; >1 — нет) и стрелка.
static void dial(Gfx& d, int cx, int cy, int r, int ticks, float frac, float redFrom) {
  d.drawCircle(cx, cy, r);
  for (int i = 0; i <= ticks; i++) {
    float a = kDialStart - kDialSweep * i / ticks;
    int inner = r - (i % 2 ? 3 : 5);
    d.drawLine(arcX(cx, a, inner), arcY(cy, a, inner), arcX(cx, a, r - 1), arcY(cy, a, r - 1));
  }
  d.ink(INK_BAD);
  for (float s = redFrom; s <= 1.0f; s += 0.012f) {
    float a = kDialStart - kDialSweep * s;
    d.drawLine(arcX(cx, a, r - 3), arcY(cy, a, r - 3), arcX(cx, a, r - 1), arcY(cy, a, r - 1));
  }
  d.ink(INK_NEEDLE);
  if (frac < 0) frac = 0;
  if (frac > 1) frac = 1;
  float a = kDialStart - kDialSweep * frac;
  int nx = arcX(cx, a, r - 6), ny = arcY(cy, a, r - 6);
  d.drawLine(cx, cy, nx, ny);
  d.drawLine(cx + 1, cy, nx + 1, ny);
  d.drawLine(cx, cy + 1, nx, ny + 1);
  d.drawDisc(cx, cy, 2);
  d.inkAuto();
}

static float rpmFrac(const Telemetry& t) { return rpmBarWidth(t.rpm, t.maxRpm, 1000) / 1000.0f; }

// --- 11. AIM GS-DASH ----------------------------------------------------------------------
// ЖК-панель: сверху шкала оборотов с рисками и крупная передача, ниже скорость и обороты,
// отрыв от лучшего круга и время круга, внизу прошлый круг.
void drawAimGs(Gfx& d, const Telemetry& t, const Extras&, bool invert) {
  char buf[16];

  d.drawFrame(0, 0, 100, 7);
  int w = rpmBarWidth(t.rpm, t.maxRpm, 96);
  if (w > 0) d.drawBox(2, 2, w, 3);
  for (int i = 0; i <= 10; i++) d.drawVLine(i * 99 / 10, 7, i % 5 == 0 ? 3 : 2);

  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso22_tr);
  drawAround(d, 115, 23, buf);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, 115, 31, "GEAR");

  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_logisoso16_tn);
  d.drawStr(0, 29, buf);
  int sx = d.getStrWidth(buf) + 2;
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(sx, 29, "SPD");

  fmtInt(buf, sizeof buf, clampRpm(t.rpm));
  d.setFont(u8g2_font_7x14B_tn);
  int rx = 100 - d.getStrWidth(buf);
  d.drawStr(rx, 29, buf);
  d.setFont(u8g2_font_4x6_tr);
  drawRightAt(d, rx - 2, 29, "RPM");

  formatDelta(t.deltaMs, buf, sizeof buf);

  d.inkOnce(deltaInk(t.deltaMs));
  d.setFont(u8g2_font_7x14B_tn);
  d.drawStr(0, 46, buf);
  int gx = d.getStrWidth(buf) + 2;
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(gx, 46, "GAP");
  formatLapTime(t.curLapMs, buf, sizeof buf);
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 46, buf);

  d.drawHLine(0, 50, kW);
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(0, 61, "LAST");
  formatLapTime(t.lastLapMs, buf, sizeof buf);
  d.setFont(u8g2_font_5x7_tr);
  d.drawStr(19, 62, buf);
  snprintf(buf, sizeof buf, "P%ld", static_cast<long>(t.position));
  drawAround(d, 80, 62, buf);
  formatLaps(t, buf, sizeof buf);
  drawRight(d, 62, buf);

  if (invert) invertAll(d);
}

// Ячейка колонки: значение и мелкая подпись под ним, по центру вокруг cx.
static void labelledCell(Gfx& d, int cx, int top, const char* value, const uint8_t* font, const char* label) {
  d.setFont(font);
  drawAround(d, cx, top + 11, value);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, cx, top + 18, label);
}

// --- 12. AIM MXS --------------------------------------------------------------------------
// Передача в рамке по центру; слева температуры воды и масла и время круга, справа скорость,
// прошлый круг и отрыв. Сверху шкала оборотов.
void drawAimMxs(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  static const int kLeftCx = 22, kRightCx = 105;
  char buf[16];

  hBar(d, 0, 0, kW, 7, t.rpm, t.maxRpm);

  d.drawRFrame(46, 9, 36, 55, 4);
  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso38_tr);
  drawAround(d, 64, 56, buf);

  fmtCar(buf, sizeof buf, x, x.car.waterTemp);
  labelledCell(d, kLeftCx, 8, buf, u8g2_font_7x14B_tn, "WATER");
  fmtCar(buf, sizeof buf, x, x.car.oilTemp);
  labelledCell(d, kLeftCx, 26, buf, u8g2_font_7x14B_tn, "OIL");
  formatLapTime(t.curLapMs, buf, sizeof buf);
  labelledCell(d, kLeftCx, 44, buf, u8g2_font_5x7_tr, "LAP");

  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  labelledCell(d, kRightCx, 8, buf, u8g2_font_7x14B_tn, "SPEED");
  formatLapTime(t.lastLapMs, buf, sizeof buf);
  labelledCell(d, kRightCx, 26, buf, u8g2_font_5x7_tr, "LAST");
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  labelledCell(d, kRightCx, 44, buf, u8g2_font_6x12_tr, "DELTA");

  if (invert) invertAll(d);
}

// --- 13. AudiConcept ----------------------------------------------------------------------
// Два круглых прибора: слева тахометр, справа спидометр; между ними передача.
void drawAudi(Gfx& d, const Telemetry& t, const Extras&, bool invert) {
  static const int kR = 25, kCy = 38, kLeftCx = 26, kRightCx = 101;
  static const int32_t kSpeedMax = 300;
  char buf[16];

  dial(d, kLeftCx, kCy, kR, 8, rpmFrac(t), 0.9f);
  dial(d, kRightCx, kCy, kR, 10, rpmBarWidth(clampSpeed(t.speed), kSpeedMax, 1000) / 1000.0f, 2.0f);
  d.setFont(u8g2_font_4x6_tr);
  fmtInt(buf, sizeof buf, clampRpm(t.rpm));
  drawAround(d, kLeftCx, kCy + 16, buf);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  drawAround(d, kRightCx, kCy + 16, buf);

  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso18_tr);
  drawAround(d, 64, 40, buf);
  d.setFont(u8g2_font_5x7_tr);
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  drawAround(d, 64, 63, buf);

  // Верхняя строка: позиция, круг, время круга.
  d.setFont(u8g2_font_5x7_tr);
  snprintf(buf, sizeof buf, "P%ld", static_cast<long>(t.position));
  d.drawStr(0, 7, buf);
  formatLaps(t, buf, sizeof buf);
  drawAround(d, 60, 7, buf);
  formatLapTime(t.curLapMs, buf, sizeof buf);
  drawRight(d, 7, buf);

  if (invert) invertAll(d);
}

// --- 14. ConceptDash ----------------------------------------------------------------------
// Слева кольцо оборотов со скоростью внутри и передачей в разрыве кольца; справа время
// круга, отрыв с полоской и температуры шин.
void drawConcept(Gfx& d, const Telemetry& t, const Extras&, bool invert) {
  static const int kCx = 29, kCy = 30, kR = 28, kSweep = 270, kLeft = 62;
  char buf[16];

  int fill = rpmBarWidth(t.rpm, t.maxRpm, kSweep);
  for (int deg = 0; deg <= kSweep; deg += 2) {
    float a = (225 - deg) * kPi / 180;
    d.drawPixel(arcX(kCx, a, kR), arcY(kCy, a, kR));
    d.drawPixel(arcX(kCx, a, kR - 6), arcY(kCy, a, kR - 6));
    d.ink(INK_BAR);
    if (fill > 0 && deg <= fill) d.drawLine(arcX(kCx, a, kR - 5), arcY(kCy, a, kR - 5), arcX(kCx, a, kR - 1), arcY(kCy, a, kR - 1));
    d.inkAuto();
  }
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_logisoso16_tn);
  drawAround(d, kCx, kCy + 6, buf);
  gearStr(t, buf);
  d.setFont(u8g2_font_7x14B_tr);
  drawAround(d, kCx, 63, buf);

  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(kLeft, 6, "LAP TIME");
  formatLapTime(t.curLapMs, buf, sizeof buf);
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 19, buf);

  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(kLeft, 30, "DELTA");
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 32, buf);
  // Полоска отрыва: от середины влево — быстрее, вправо — медленнее.
  static const int kBarMid = 95, kBarHalf = 31;
  d.drawFrame(kBarMid - kBarHalf - 1, 35, 2 * kBarHalf + 3, 5);
  int px = deltaBarPixels(t.deltaMs, 2000, kBarHalf);
  d.ink(deltaInk(t.deltaMs));
  if (px > 0) d.drawBox(kBarMid + 1, 36, px, 3);
  if (px < 0) d.drawBox(kBarMid + px, 36, -px, 3);
  d.inkAuto();
  d.drawVLine(kBarMid, 34, 7);

  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(kLeft, 52, "TYRES");
  d.setFont(u8g2_font_5x7_tr);
  static const int kCol[2] = {95, 117};
  static const int kRow[2] = {51, 61};
  for (int i = 0; i < 4; i++) {
    if (t.hasExt) fmtInt(buf, sizeof buf, clampTo(t.tyreTemp[i], 0, 999)); else snprintf(buf, sizeof buf, "--");
    drawAround(d, kCol[i % 2], kRow[i / 2], buf);
  }

  if (invert) invertAll(d);
}

// --- 15. ControlCenter --------------------------------------------------------------------
// Сверху шкала оборотов с числом; три окна: отрыв, передача, скорость; ниже лучший и прошлый
// круг и строка топлива.
void drawControl(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[24];
  char part[12];

  hBar(d, 0, 0, kW, 9, t.rpm, t.maxRpm);
  fmtInt(buf, sizeof buf, clampRpm(t.rpm));
  // Число оборотов — в окошке посреди шкалы.
  d.setFont(u8g2_font_5x7_tr);
  int nw = d.getStrWidth(buf);
  d.setDrawColor(0);
  d.drawBox((kW - nw) / 2 - 3, 1, nw + 5, 7);
  d.setDrawColor(1);
  d.drawFrame((kW - nw) / 2 - 3, 0, nw + 5, 9);
  drawCentered(d, 8, buf);

  d.drawFrame(0, 11, 42, 29);
  d.drawFrame(43, 11, 42, 29);
  d.drawFrame(86, 11, 42, 29);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, 21, 19, "GAP");
  drawAround(d, 107, 19, "SPEED");
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  d.setFont(u8g2_font_6x12_tr);
  drawAround(d, 21, 34, buf);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_7x14B_tn);
  drawAround(d, 107, 35, buf);
  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso22_tr);
  drawAround(d, 64, 37, buf);

  d.setFont(u8g2_font_4x6_tr);
  formatLapTime(t.bestLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "BEST %s", part);
  d.drawStr(0, 49, buf);
  formatLapTime(t.lastLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "LAST %s", part);
  drawRight(d, 49, buf);

  d.drawHLine(0, 52, kW);
  if (x.hasCar) {
    fmtTenths(part, sizeof part, x.car.fuel10);
    snprintf(buf, sizeof buf, "FUEL %sL", part);
    d.drawStr(0, 62, buf);
    fmtTenths(part, sizeof part, x.car.fuelLaps10);
    snprintf(buf, sizeof buf, "%sLAPS", part);
    drawAround(d, 70, 62, buf);
    fmtHundredths(part, sizeof part, x.car.fuelPerLap100);
    snprintf(buf, sizeof buf, "%s/LAP", part);
    drawRight(d, 62, buf);
  } else {
    d.drawStr(0, 62, "FUEL --");
    formatLaps(t, buf, sizeof buf);
    drawRight(d, 62, buf);
  }

  if (invert) invertAll(d);
}

// Окно с подписью сверху и значением снизу.
static void boxedValue(Gfx& d, int x, int y, int w, int h, const char* label, const char* value, const uint8_t* font) {
  d.drawFrame(x, y, w, h);
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, x + w / 2, y + 7, label);
  d.setFont(font);
  drawAround(d, x + w / 2, y + h - 3, value);
}

// --- 16. Ferrari 599xx --------------------------------------------------------------------
// Сетка окон: вода, масло, передача, время круга и разница; внизу позиция, круг, скорость и
// расход топлива. Сверху полоса оборотов.
void drawFerrari(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[16];

  d.setFont(u8g2_font_5x7_tr);
  d.drawStr(0, 7, "D1");
  hBar(d, 14, 0, 114, 8, t.rpm, t.maxRpm);

  fmtCar(buf, sizeof buf, x, x.car.waterTemp);
  boxedValue(d, 0, 10, 21, 25, "WAT", buf, u8g2_font_5x7_tr);
  fmtCar(buf, sizeof buf, x, x.car.oilTemp);
  boxedValue(d, 22, 10, 21, 25, "OIL", buf, u8g2_font_5x7_tr);

  d.drawFrame(44, 10, 28, 25);
  d.drawFrame(45, 11, 26, 23);
  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso18_tr);
  drawAround(d, 58, 32, buf);

  d.drawFrame(73, 10, 55, 12);
  d.drawFrame(73, 23, 55, 12);
  formatLapTime(t.curLapMs, buf, sizeof buf);
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, 100, 19, buf);
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  drawAround(d, 100, 32, buf);

  fmtInt(buf, sizeof buf, t.position);
  boxedValue(d, 0, 37, 31, 27, "POS", buf, u8g2_font_7x14B_tn);
  fmtInt(buf, sizeof buf, t.lap);
  boxedValue(d, 32, 37, 31, 27, "LAP", buf, u8g2_font_7x14B_tn);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  boxedValue(d, 64, 37, 31, 27, "SPEED", buf, u8g2_font_7x14B_tn);
  if (x.hasCar) fmtHundredths(buf, sizeof buf, x.car.fuelPerLap100); else snprintf(buf, sizeof buf, "--");
  boxedValue(d, 96, 37, 32, 27, "F/LAP", buf, u8g2_font_6x12_tr);

  if (invert) invertAll(d);
}

// --- 17. GaugeLand ------------------------------------------------------------------------
// Три прибора внахлёст: в центре большой тахометр с передачей в ступице, слева топливо,
// справа скорость.
void drawGaugeLand(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  static const int kCx = 60, kCy = 34, kR = 29;
  static const int kFuelCx = 15, kFuelCy = 46, kFuelR = 15;
  static const int kSpeedCx = 105, kSpeedCy = 40, kSpeedR = 22;
  static const int32_t kSpeedMax = 300;
  char buf[16];

  dial(d, kFuelCx, kFuelCy, kFuelR, 4, x.hasCar ? clampTo(x.car.fuelPct, 0, 100) / 100.0f : 0, 2.0f);
  dial(d, kSpeedCx, kSpeedCy, kSpeedR, 10, rpmBarWidth(clampSpeed(t.speed), kSpeedMax, 1000) / 1000.0f, 2.0f);
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(kFuelCx - 1, kFuelCy + 12, "F");
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, kSpeedCx + 4, kSpeedCy + 17, buf);

  // Большой прибор перекрывает соседние.
  d.setDrawColor(0);
  d.drawDisc(kCx, kCy, kR + 1);
  d.setDrawColor(1);
  dial(d, kCx, kCy, kR, 8, rpmFrac(t), 0.9f);
  d.setDrawColor(0);
  d.drawDisc(kCx, kCy, 10);
  d.setDrawColor(1);
  d.drawCircle(kCx, kCy, 10);
  gearStr(t, buf);
  d.setFont(u8g2_font_7x14B_tr);
  drawAround(d, kCx + 1, kCy + 5, buf);
  d.setFont(u8g2_font_4x6_tr);
  fmtInt(buf, sizeof buf, clampRpm(t.rpm));
  drawAround(d, kCx, kCy + 22, buf);

  d.setFont(u8g2_font_5x7_tr);
  snprintf(buf, sizeof buf, "P%ld", static_cast<long>(t.position));
  d.drawStr(0, 7, buf);
  d.setFont(u8g2_font_4x6_tr);
  formatLapTime(t.curLapMs, buf, sizeof buf);
  drawRight(d, 6, buf);
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  drawRight(d, 14, buf);

  if (invert) invertAll(d);
}

// --- 18. MYTEC C127 -----------------------------------------------------------------------
// Шкала оборотов — изогнутый клин, растущий слева направо; крупная передача, время круга,
// выигрыш/проигрыш, скорость; внизу прошлый и лучший круг.
void drawMytecC127(Gfx& d, const Telemetry& t, const Extras&, bool invert) {
  char buf[16];

  int fill = rpmBarWidth(t.rpm, t.maxRpm, kW - 1);
  for (int px = 0; px < kW; px++) {
    float u = px / 127.0f;
    int top = 27 - lroundf(powf(u, 0.55f) * 26);
    int thick = 2 + px * 9 / 127;
    if (px <= fill && fill > 0) {
      d.ink(px * 100 >= (kW - 1) * 95 ? INK_BAD : INK_BAR);
      d.drawVLine(px, top, thick);
      d.inkAuto();
    } else {
      d.drawPixel(px, top);
      d.drawPixel(px, top + thick - 1);
    }
  }

  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso24_tr);
  drawAround(d, 60, 50, buf);

  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(0, 38, "RUNNING");
  formatLapTime(t.curLapMs, buf, sizeof buf);
  d.setFont(u8g2_font_5x7_tr);
  d.drawStr(0, 47, buf);

  formatDelta(t.deltaMs, buf, sizeof buf);

  d.inkOnce(deltaInk(t.deltaMs));
  d.setFont(u8g2_font_5x7_tr);
  drawRight(d, 24, buf);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 40, buf);
  d.setFont(u8g2_font_4x6_tr);
  drawRight(d, 47, "SPEED");
  snprintf(buf, sizeof buf, "L%ld P%ld", static_cast<long>(t.lap), static_cast<long>(t.position));
  drawAround(d, 91, 47, buf);

  d.drawHLine(0, 52, kW);
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(0, 62, "LAST");
  drawRightAt(d, 81, 62, "BEST");
  d.setFont(u8g2_font_5x7_tr);
  formatLapTime(t.lastLapMs, buf, sizeof buf);
  d.drawStr(18, 62, buf);
  formatLapTime(t.bestLapMs, buf, sizeof buf);
  drawRight(d, 62, buf);

  if (invert) invertAll(d);
}

// Строка «подпись слева — значение справа» между x0 и правым краем.
static void labelledRow(Gfx& d, int x0, int baseline, const char* label, const char* value) {
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(x0, baseline - 2, label);
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, baseline, value);
}

// --- 19. MYTEC D153 -----------------------------------------------------------------------
// Сверху сегментная шкала оборотов, слева передача тёмным по светлому, справа три строки:
// температура двигателя, скорость, время круга; внизу лучший и прошлый круг.
void drawMytecD153(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[16];

  segments(d, 0, 0, 32, 3, 7, 1, rpmBarWidth(t.rpm, t.maxRpm, 32));

  d.drawBox(0, 10, 36, 37);
  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso30_tr);
  darkStr(d, 18 - d.getStrWidth(buf) / 2, 44, buf);

  fmtCar(buf, sizeof buf, x, x.car.waterTemp);
  labelledRow(d, 39, 21, "ENG TEMP", buf);
  d.drawHLine(38, 22, 90);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  labelledRow(d, 39, 34, "SPEED", buf);
  d.drawHLine(38, 35, 90);
  formatLapTime(t.curLapMs, buf, sizeof buf);
  labelledRow(d, 39, 47, "LAP", buf);

  d.drawHLine(0, 49, kW);
  d.drawVLine(63, 49, 15);
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(0, 56, "BEST LAP");
  d.drawStr(66, 56, "LAST LAP");
  d.setFont(u8g2_font_5x7_tr);
  formatLapTime(t.bestLapMs, buf, sizeof buf);
  drawRightAt(d, 61, 64, buf);
  formatLapTime(t.lastLapMs, buf, sizeof buf);
  drawRight(d, 64, buf);

  if (invert) invertAll(d);
}

// --- 20. MobileDash -----------------------------------------------------------------------
// Сверху полоса шифт-индикаторов; крупная передача, по бокам обороты и скорость; внизу
// времена кругов, запас топлива и три столбика педалей.
void drawMobile(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[20];
  char part[12];

  segments(d, 0, 0, 16, 7, 5, 1, shiftLightCount(t.rpm, t.maxRpm, 16));

  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso32_tr);
  drawAround(d, 64, 42, buf);

  fmtInt(buf, sizeof buf, clampRpm(t.rpm));
  d.setFont(u8g2_font_7x14B_tn);
  drawRightAt(d, 48, 21, buf);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.drawStr(81, 21, buf);
  d.setFont(u8g2_font_4x6_tr);
  drawRightAt(d, 48, 28, "RPM");
  d.drawStr(81, 28, "KMH");

  d.setFont(u8g2_font_5x7_tr);
  snprintf(buf, sizeof buf, "P%ld", static_cast<long>(t.position));
  d.drawStr(0, 40, buf);
  formatLaps(t, buf, sizeof buf);
  drawRightAt(d, 48, 40, buf);
  formatLapTime(t.curLapMs, buf, sizeof buf);
  drawRight(d, 40, buf);

  d.setFont(u8g2_font_4x6_tr);
  formatLapTime(t.bestLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "B %s", part);
  d.drawStr(0, 54, buf);
  formatLapTime(t.lastLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "L %s", part);
  d.drawStr(0, 63, buf);
  if (x.hasCar) {
    fmtTenths(part, sizeof part, x.car.fuelLaps10);
    snprintf(buf, sizeof buf, "FUEL %s", part);
    d.drawStr(50, 54, buf);
    d.drawStr(50, 63, "LAPS LEFT");
  }

  // Педали: сцепление, тормоз, газ.
  static const int kPedalX[3] = {101, 110, 119};
  const int32_t pedals[3] = {x.car.clutch, x.car.brake, x.car.throttle};
  static const uint8_t kPedalInk[3] = {INK_INFO, INK_BAD, INK_GOOD};
  for (int i = 0; i < 3; i++) vBar(d, kPedalX[i], 45, 8, 19, x.hasCar ? pedals[i] : 0, kPedalInk[i]);

  if (invert) invertAll(d);
}

// Соперники вокруг игрока по порядку позиций: трое впереди, игрок, трое позади.
// Возвращает число строк; rows[i] == nullptr — строка игрока.
static int rivalRows(const Extras& x, const Rival* rows[kRivalSlots + 1]) {
  int n = 0;
  for (int slot = 2; slot >= 0; slot--) {
    if (x.rivals[slot].pos > 0) rows[n++] = &x.rivals[slot];
  }
  rows[n++] = nullptr;
  for (int slot = 3; slot < kRivalSlots; slot++) {
    if (x.rivals[slot].pos > 0) rows[n++] = &x.rivals[slot];
  }
  return n;
}

// Таблица соперников шрифтом font со строкой высотой rowH, начиная с y0, между x0 и x1.
static void rivalTable(Gfx& d, const Telemetry& t, const Extras& x, const uint8_t* font, int x0, int x1, int y0, int rowH, int posW) {
  const Rival* rows[kRivalSlots + 1];
  int n = rivalRows(x, rows);
  char buf[16];
  d.setFont(font);
  for (int i = 0; i < n; i++) {
    int top = y0 + i * rowH;
    int base = top + rowH - 1;
    const Rival* r = rows[i];
    if (r == nullptr) d.drawBox(x0, top, x1 - x0 + 1, rowH);
    d.setFontMode(1);
    d.setDrawColor(r == nullptr ? 0 : 1);
    fmtInt(buf, sizeof buf, r ? r->pos : t.position);
    drawRightAt(d, x0 + posW, base, buf);
    d.drawStr(x0 + posW + 3, base, r ? r->name : "YOU");
    if (r) {
      fmtGap(buf, sizeof buf, r->gapMs);
      drawRightAt(d, x1 + 1, base, buf);
    }
    d.setDrawColor(1);
    d.setFontMode(0);
  }
}

static bool needRivals(Gfx& d, const Extras& x) {
  if (x.hasRivals) return false;
  drawNoData(d, TXT_NO_RIVALS, TXT_UPDATE_FORMULA_OR, TXT_NO_CARS_AROUND);
  return true;
}

// --- 21. MobileDash с относительными временами ---------------------------------------------
// Слева передача, скорость и позиция; справа соперники впереди и позади с отрывами.
void drawRelative(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[16];
  if (needRivals(d, x)) return;

  segments(d, 0, 0, 5, 6, 4, 1, shiftLightCount(t.rpm, t.maxRpm, 5));
  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso24_tr);
  drawAround(d, 17, 34, buf);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_7x14B_tn);
  drawAround(d, 17, 50, buf);
  d.setFont(u8g2_font_4x6_tr);
  formatLaps(t, buf, sizeof buf);
  drawAround(d, 17, 62, buf);

  d.drawVLine(36, 0, kH);
  rivalTable(d, t, x, u8g2_font_5x7_tr, 39, 127, 0, 9, 10);

  if (invert) invertAll(d);
}

// --- 22. Accelerometer --------------------------------------------------------------------
// Круг перегрузок: кольца через 1 g и точка; справа продольная и поперечная перегрузка.
void drawAccel(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  static const int kCx = 32, kCy = 32, kR = 30;
  static const int32_t kFull = 300;  // полный радиус — 3 g
  char buf[16];
  if (!x.hasCar) {
    drawNeedFormula(d);
    return;
  }

  d.drawCircle(kCx, kCy, kR);
  d.drawCircle(kCx, kCy, kR * 2 / 3);
  d.drawCircle(kCx, kCy, kR / 3);
  d.drawHLine(kCx - kR, kCy, 2 * kR + 1);
  d.drawVLine(kCx, kCy - kR, 2 * kR + 1);
  // Разгон — вверх, вправо — вправо; за пределы круга точка не выходит.
  float gx = clampTo(x.car.gLat100, -kFull, kFull) / static_cast<float>(kFull);
  float gy = clampTo(x.car.gLong100, -kFull, kFull) / static_cast<float>(kFull);
  float len = sqrtf(gx * gx + gy * gy);
  if (len > 1) {
    gx /= len;
    gy /= len;
  }
  int px = kCx + lroundf(gx * kR), py = kCy - lroundf(gy * kR);
  d.setDrawColor(0);
  d.drawDisc(px, py, 5);
  d.setDrawColor(1);
  d.drawDisc(px, py, 3);

  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(70, 6, "LONG G");
  d.drawStr(70, 28, "LAT G");
  d.setFont(u8g2_font_7x14B_tn);
  fmtG(buf, sizeof buf, x.car.gLong100);
  drawRight(d, 19, buf);
  fmtG(buf, sizeof buf, x.car.gLat100);
  drawRight(d, 41, buf);

  d.drawHLine(68, 46, 60);
  gearStr(t, buf);
  d.setFont(u8g2_font_7x14B_tr);
  d.drawStr(70, 62, buf);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 62, buf);

  if (invert) invertAll(d);
}

// Четыре окошка 2x2 с числами по колёсам; filled — тёмным по светлому.
static void tyreGrid(Gfx& d, int x0, int y0, const int32_t v[4], bool have, bool filled) {
  char buf[8];
  d.setFont(u8g2_font_4x6_tr);
  for (int i = 0; i < 4; i++) {
    int bx = x0 + (i % 2) * 20, by = y0 + (i / 2) * 10;
    if (have) fmtInt(buf, sizeof buf, clampTo(v[i], 0, 999)); else snprintf(buf, sizeof buf, "--");
    int tx = bx + (19 - d.getStrWidth(buf)) / 2 + 1;
    if (filled) {
      d.drawBox(bx, by, 19, 9);
      darkStr(d, tx, by + 7, buf);
    } else {
      d.drawFrame(bx, by, 19, 9);
      d.drawStr(tx, by + 7, buf);
    }
  }
}

// --- 23. BOSCH DDU8 -----------------------------------------------------------------------
// Сверху крупные шифт-сегменты; круг, позиция, передача, скорость; окошки температуры и
// износа шин; время и лучший круг; внизу плашка с прошлым кругом.
void drawBosch(Gfx& d, const Telemetry& t, const Extras&, bool invert) {
  char buf[24];
  char part[12];

  segments(d, 0, 0, 10, 11, 6, 2, shiftLightCount(t.rpm, t.maxRpm, 10));

  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, 9, 14, "LAP");
  drawAround(d, 31, 14, "POS");
  d.setFont(u8g2_font_7x14B_tn);
  fmtInt(buf, sizeof buf, t.lap);
  drawAround(d, 9, 28, buf);
  fmtInt(buf, sizeof buf, t.position);
  drawAround(d, 31, 28, buf);

  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso20_tr);
  drawAround(d, 62, 30, buf);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_logisoso18_tn);
  drawRight(d, 29, buf);

  tyreGrid(d, 0, 32, t.tyreTemp, t.hasExt, false);
  tyreGrid(d, 42, 32, t.tyreWear, t.hasExt, true);

  d.setFont(u8g2_font_4x6_tr);
  formatLapTime(t.curLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "L %s", part);
  drawRight(d, 39, buf);
  formatLapTime(t.bestLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "B %s", part);
  drawRight(d, 49, buf);

  d.drawBox(0, 53, kW, 11);
  formatLapTime(t.lastLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "LAST %s", part);
  d.setFont(u8g2_font_5x7_tr);
  darkStr(d, 3, 62, buf);
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  darkStr(d, kW - 3 - d.getStrWidth(buf), 62, buf);

  if (invert) invertAll(d);
}

// --- 24. FordGT ---------------------------------------------------------------------------
// Шкала оборотов поднимается дугой слева и уходит вправо поверху; крупные скорость и
// передача; строка позиции и кругов; внизу топливо и помощники.
void drawFordGt(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  static const int kLen = 100, kKnee = 36;  // длина шкалы по x и где дуга переходит в прямую
  static const int thick = 7;
  char buf[28];
  char part[12];

  int fill = rpmBarWidth(t.rpm, t.maxRpm, kLen);
  for (int px = 0; px <= kLen; px++) {
    int top = px < kKnee ? 56 - lroundf(sinf(px * kPi / (2 * kKnee)) * 54) : 2;
    if (px <= fill && fill > 0) {
      d.ink(px * 100 >= kLen * 95 ? INK_BAD : INK_BAR);
      d.drawVLine(px, top, thick);
      d.inkAuto();
    } else {
      d.drawPixel(px, top);
      d.drawPixel(px, top + thick - 1);
    }
    if (px % 20 == 0) d.drawVLine(px, top + thick, 2);
  }
  fmtInt(buf, sizeof buf, clampRpm(t.rpm));
  d.setFont(u8g2_font_4x6_tr);
  drawRight(d, 7, buf);

  d.setFont(u8g2_font_4x6_tr);
  snprintf(buf, sizeof buf, "P%ld", static_cast<long>(t.position));
  d.drawStr(42, 19, buf);
  formatLaps(t, buf, sizeof buf);
  drawAround(d, 76, 19, buf);
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  drawRight(d, 19, buf);

  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(42, 28, "KMH");
  drawRight(d, 28, "GEAR");
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_logisoso22_tn);
  d.drawStr(42, 52, buf);
  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso22_tr);
  drawRight(d, 52, buf);

  d.setFont(u8g2_font_4x6_tr);
  if (x.hasCar) {
    fmtTenths(part, sizeof part, x.car.fuel10);
    snprintf(buf, sizeof buf, "FUEL %sL", part);
    d.drawStr(12, 63, buf);
    snprintf(buf, sizeof buf, "TC%ld ABS%ld", static_cast<long>(x.car.tc), static_cast<long>(x.car.abs));
    drawRight(d, 63, buf);
  } else {
    formatLapTime(t.lastLapMs, part, sizeof part);
    snprintf(buf, sizeof buf, "LAST %s", part);
    drawRight(d, 63, buf);
  }

  if (invert) invertAll(d);
}

// --- 25. Fuel Box -------------------------------------------------------------------------
// Таблица: топливо, на сколько кругов хватит, расход за круг, на сколько времени; ниже — бак.
void drawFuelBox(Gfx& d, const Telemetry&, const Extras& x, bool invert) {
  static const char* const kHead[4] = {"FUEL", "LAPS", "LAST", "TIME"};
  char cell[4][12];
  if (!x.hasCar) {
    drawNeedFormula(d);
    return;
  }

  fmtTenths(cell[0], sizeof cell[0], x.car.fuel10);
  fmtTenths(cell[1], sizeof cell[1], x.car.fuelLaps10);
  fmtHundredths(cell[2], sizeof cell[2], x.car.fuelPerLap100);
  fmtDuration(cell[3], sizeof cell[3], x.car.fuelTimeS);

  d.drawBox(0, 0, kW, 11);
  d.drawFrame(0, 0, kW, 30);
  for (int i = 0; i < 4; i++) {
    int cx = i * 32 + 16;
    if (i > 0) d.drawVLine(i * 32, 11, 19);
    d.setFont(u8g2_font_5x7_tr);
    darkStr(d, cx - d.getStrWidth(kHead[i]) / 2, 9, kHead[i]);
    if (i > 0) {
      d.setDrawColor(0);
      d.drawVLine(i * 32, 0, 11);
      d.setDrawColor(1);
    }
    d.setFont(u8g2_font_6x12_tr);
    drawAround(d, cx, 25, cell[i]);
  }

  // Бак: рамка с заполнением и процентом.
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(0, 40, "E");
  drawRight(d, 40, "F");
  hBar(d, 0, 42, kW, 14, x.car.fuelPct, 100);
  for (int i = 1; i < 4; i++) d.drawVLine(i * 32, 56, 3);
  char buf[12];
  snprintf(buf, sizeof buf, "%ld%%", static_cast<long>(clampTo(x.car.fuelPct, 0, 100)));
  d.setFont(u8g2_font_5x7_tr);
  drawCentered(d, 40, buf);

  if (invert) invertAll(d);
}

// Подпись и значение друг под другом по центру вокруг cx (верхняя строка HUD).
static void hudCell(Gfx& d, int cx, const char* label, const char* value) {
  d.setFont(u8g2_font_4x6_tr);
  drawAround(d, cx, 6, label);
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, cx, 15, value);
}

// --- 26. Hud 1 ----------------------------------------------------------------------------
// Сверху вода, масло, отрыв до машины впереди и остаток сессии; ряд огней оборотов;
// передача, скорость в рамке, три времени круга; внизу топливо.
void drawHud(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[24];
  char part[12];

  fmtCar(buf, sizeof buf, x, x.car.waterTemp);
  hudCell(d, 14, "WATER", buf);
  fmtCar(buf, sizeof buf, x, x.car.oilTemp);
  hudCell(d, 44, "OIL", buf);
  if (x.hasRivals && x.rivals[0].pos > 0) fmtGap(buf, sizeof buf, x.rivals[0].gapMs); else snprintf(buf, sizeof buf, "--");
  hudCell(d, 76, "AHEAD", buf);
  if (x.hasCar) fmtDuration(buf, sizeof buf, x.car.sessionLeftS); else snprintf(buf, sizeof buf, "--");
  hudCell(d, 110, "LEFT", buf);

  int lit = shiftLightCount(t.rpm, t.maxRpm, 14);
  for (int i = 0; i < 14; i++) {
    d.ink(i < lit ? lightInk(i, 14) : static_cast<uint8_t>(INK_DIM));
    if (i < lit) d.drawDisc(5 + i * 9, 21, 3); else d.drawCircle(5 + i * 9, 21, 3);
  }
  d.inkAuto();

  gearStr(t, buf);
  d.setFont(u8g2_font_logisoso24_tr);
  drawAround(d, 13, 53, buf);

  d.drawRFrame(28, 27, 54, 28, 3);
  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_logisoso20_tn);
  drawAround(d, 55, 51, buf);

  d.setFont(u8g2_font_4x6_tr);
  static const char kTag[3] = {'C', 'L', 'B'};
  const int32_t times[3] = {t.curLapMs, t.lastLapMs, t.bestLapMs};
  for (int i = 0; i < 3; i++) {
    formatLapTime(times[i], part, sizeof part);
    snprintf(buf, sizeof buf, "%c %s", kTag[i], part);
    drawRight(d, 34 + i * 10, buf);
  }

  if (x.hasCar) {
    fmtTenths(part, sizeof part, x.car.fuel10);
    snprintf(buf, sizeof buf, "FUEL %sL", part);
    d.drawStr(28, 63, buf);
    fmtTenths(part, sizeof part, x.car.fuelLaps10);
    snprintf(buf, sizeof buf, "%s LAPS", part);
    drawRight(d, 63, buf);
  }

  if (invert) invertAll(d);
}

// --- 27. Leaderboard ----------------------------------------------------------------------
// Таблица: позиция, имя, отрыв — соперники вокруг игрока, строка игрока выделена.
void drawBoard(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  if (needRivals(d, x)) return;

  d.drawBox(0, 0, kW, 8);
  d.setFont(u8g2_font_4x6_tr);
  darkStr(d, 2, 7, "P");
  darkStr(d, 15, 7, "DRIVER");
  darkStr(d, kW - 2 - d.getStrWidth("GAP"), 7, "GAP");
  rivalTable(d, t, x, u8g2_font_5x7_tr, 0, 127, 8, 8, 10);

  if (invert) invertAll(d);
}

// --- 28. Mini Leaderboard -----------------------------------------------------------------
// Три крупные строки: машина впереди, игрок, машина позади — имя, лучший круг и отрыв.
void drawMiniBoard(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[16];
  if (needRivals(d, x)) return;

  d.drawBox(0, 0, kW, 8);
  d.setFont(u8g2_font_4x6_tr);
  darkStr(d, 54, 7, "B.LAP");
  darkStr(d, kW - 2 - d.getStrWidth("GAP"), 7, "GAP");

  const Rival* rows[3] = {x.rivals[0].pos > 0 ? &x.rivals[0] : nullptr, nullptr, x.rivals[3].pos > 0 ? &x.rivals[3] : nullptr};
  for (int i = 0; i < 3; i++) {
    const Rival* r = rows[i];
    bool me = i == 1;
    if (!me && r == nullptr) continue;
    int top = 9 + i * 18;
    if (me) d.drawBox(0, top, kW, 18);
    d.setFontMode(1);
    d.setDrawColor(me ? 0 : 1);
    d.setFont(u8g2_font_6x12_tr);
    fmtInt(buf, sizeof buf, me ? t.position : r->pos);
    drawRightAt(d, 13, top + 10, buf);
    d.drawStr(17, top + 10, me ? "YOU" : r->name);
    d.setFont(u8g2_font_4x6_tr);
    formatLapTime(me ? t.bestLapMs : r->bestMs, buf, sizeof buf);
    d.drawStr(17, top + 17, buf);
    if (!me) {
      fmtGap(buf, sizeof buf, r->gapMs);
      d.setFont(u8g2_font_7x14B_tn);
      drawRightAt(d, kW - 1, top + 14, buf);
    }
    d.setDrawColor(1);
    d.setFontMode(0);
  }

  if (invert) invertAll(d);
}

// --- 29. Sector Box -----------------------------------------------------------------------
// Время пройденного сектора и разница со своим лучшим и с лучшим в сессии.
void drawSectors(Gfx& d, const Telemetry&, const Extras& x, bool invert) {
  char buf[16];
  if (!x.hasSectors) {
    drawNoData(d, TXT_NO_SECTORS, TXT_UPDATE_FORMULA_OR, TXT_NO_SECTORS_HINT);
    return;
  }

  // Показывается сектор, который только что закончился: в первом секторе — третий прошлого круга.
  int32_t done = x.sectors.index - 1;
  if (done <= 0) done = 3;
  snprintf(buf, sizeof buf, "SECTOR %ld", static_cast<long>(done));
  d.setFont(u8g2_font_6x12_tr);
  d.drawStr(0, 12, buf);
  // Три квадратика: какие секторы круга уже пройдены.
  for (int i = 0; i < 3; i++) {
    int sx = 0 + i * 12;
    if (i < done % 3 || done == 3) d.drawBox(sx, 16, 10, 4); else d.drawFrame(sx, 16, 10, 4);
  }
  formatLapTime(x.sectors.lastSectorMs, buf, sizeof buf);
  d.setFont(u8g2_font_logisoso16_tn);
  drawRight(d, 20, buf);

  d.drawHLine(0, 24, kW);
  d.setFont(u8g2_font_6x12_tr);
  d.drawStr(0, 40, "SELF SPLIT");
  d.drawStr(0, 60, "BEST SPLIT");
  d.setFont(u8g2_font_7x14B_tn);
  formatDelta(x.sectors.selfDeltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(x.sectors.selfDeltaMs));
  drawRight(d, 41, buf);
  formatDelta(x.sectors.bestDeltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(x.sectors.bestDeltaMs));
  drawRight(d, 61, buf);
  d.drawHLine(0, 45, kW);

  if (invert) invertAll(d);
}

// Стрелка поворотника: треугольник остриём влево или вправо, залитый — включён.
static void blinker(Gfx& d, int x, int y, bool left, bool on) {
  int tip = left ? x : x + 8, base = left ? x + 8 : x;
  if (on) {
    d.drawTriangle(tip, y + 4, base, y, base, y + 9);
  } else {
    d.drawLine(tip, y + 4, base, y);
    d.drawLine(tip, y + 4, base, y + 8);
    d.drawLine(base, y, base, y + 8);
  }
}

// --- 30. Truck Route Advisor --------------------------------------------------------------
// Грузовик (ETS2/ATS): знак ограничения скорости, скорость, передача, поворотники, время в
// пути и до отдыха, топливо и износ.
void drawTruck(Gfx& d, const Telemetry& t, const Extras& x, bool invert) {
  char buf[24];
  char part[12];
  if (!x.hasTruck) {
    drawNoData(d, TXT_NO_TRUCK, TXT_TRUCK_HINT1, TXT_TRUCK_HINT2);
    return;
  }

  // Знак ограничения: двойная окружность с числом.
  d.ink(INK_BAD);
  d.drawCircle(17, 25, 16);
  d.drawCircle(17, 25, 15);
  d.drawCircle(17, 25, 14);
  d.inkAuto();
  if (x.truck.speedLimit > 0) fmtInt(buf, sizeof buf, clampTo(x.truck.speedLimit, 0, 199)); else snprintf(buf, sizeof buf, "--");
  d.setFont(u8g2_font_7x14B_tr);
  drawAround(d, 18, 30, buf);

  fmtInt(buf, sizeof buf, clampSpeed(t.speed));
  d.setFont(u8g2_font_logisoso24_tn);
  drawAround(d, 62, 37, buf);
  // Превышение: скорость подчёркнута.
  d.ink(INK_BAD);
  if (x.truck.speedLimit > 0 && clampSpeed(t.speed) > x.truck.speedLimit) d.drawBox(42, 40, 40, 2);
  d.ink(INK_WARN);

  blinker(d, 40, 0, true, x.truck.blinkLeft != 0);
  blinker(d, 76, 0, false, x.truck.blinkRight != 0);
  d.inkAuto();
  gearStr(t, buf);
  d.setFont(u8g2_font_5x7_tr);
  drawAround(d, 63, 8, buf);

  d.setFont(u8g2_font_4x6_tr);
  drawRight(d, 6, "ETA");
  drawRight(d, 24, "REST");
  d.setFont(u8g2_font_5x7_tr);
  fmtDuration(buf, sizeof buf, x.truck.etaMin * 60);
  drawRight(d, 15, buf);
  fmtDuration(buf, sizeof buf, x.truck.restMin * 60);
  drawRight(d, 33, buf);
  if (x.truck.cruise > 0) {
    d.setFont(u8g2_font_4x6_tr);
    snprintf(buf, sizeof buf, "CC %ld", static_cast<long>(x.truck.cruise));
    drawRight(d, 41, buf);
  }

  d.drawHLine(0, 44, kW);
  d.setFont(u8g2_font_5x7_tr);
  d.drawStr(0, 53, x.truck.city);
  d.setFont(u8g2_font_4x6_tr);
  if (x.hasCar) {
    snprintf(part, sizeof part, "%ld%%", static_cast<long>(clampTo(x.car.fuelPct, 0, 100)));
    snprintf(buf, sizeof buf, "FUEL %s", part);
    d.drawStr(0, 63, buf);
  }
  snprintf(buf, sizeof buf, "DMG %ld%% TRL %ld%%", static_cast<long>(clampTo(x.truck.wearTruck, 0, 100)),
           static_cast<long>(clampTo(x.truck.wearTrailer, 0, 100)));
  drawRight(d, 63, buf);

  if (invert) invertAll(d);
}

// Строка «название — температура — загрузка полоской» для System Info.
static void loadRow(Gfx& d, int top, const char* name, int32_t temp, int32_t load) {
  char buf[12];
  d.setFont(u8g2_font_5x7_tr);
  d.drawStr(0, top + 7, name);
  if (temp > 0) {
    snprintf(buf, sizeof buf, "%ldC", static_cast<long>(clampTo(temp, 0, 199)));
    d.drawStr(22, top + 7, buf);
  }
  snprintf(buf, sizeof buf, "%ld%%", static_cast<long>(clampTo(load, 0, 100)));
  drawRightAt(d, 80, top + 7, buf);
  hBar(d, 0, top + 9, 80, 7, load, 100);
}

// --- 31. System Info ----------------------------------------------------------------------
// Компьютер: процессор, видеокарта и память с полосками загрузки; справа часы и кадры в секунду.
void drawSystem(Gfx& d, const Telemetry&, const Extras& x, bool invert) {
  char buf[16];
  if (!x.hasPc) {
    drawNoData(d, TXT_NO_PC, TXT_PC_HINT1, TXT_PC_HINT2);
    return;
  }

  loadRow(d, 0, "CPU", x.pc.cpuTemp, x.pc.cpuLoad);
  loadRow(d, 21, "GPU", x.pc.gpuTemp, x.pc.gpuLoad);
  loadRow(d, 42, "RAM", 0, x.pc.memLoad);

  d.drawVLine(84, 0, kH);
  snprintf(buf, sizeof buf, "%02ld:%02ld", static_cast<long>(clampTo(x.pc.hour, 0, 23)), static_cast<long>(clampTo(x.pc.minute, 0, 59)));
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 12, buf);
  fmtInt(buf, sizeof buf, clampTo(x.pc.fps, 0, 999));
  d.setFont(u8g2_font_logisoso20_tn);
  drawRight(d, 41, buf);
  d.setFont(u8g2_font_4x6_tr);
  drawRight(d, 49, "FPS");
  if (x.pc.gpuFan > 0) {
    snprintf(buf, sizeof buf, "FAN %ld", static_cast<long>(clampTo(x.pc.gpuFan, 0, 99999)));
    drawRight(d, 62, buf);
  }

  if (invert) invertAll(d);
}
