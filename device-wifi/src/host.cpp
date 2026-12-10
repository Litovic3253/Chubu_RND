#include "host.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dasai.h"
#include "texts.h"

#include "draw_util.h"
#include "framebuffer.h"
#include "ring_table.h"
#include "screens.h"

// Холст страницы по центру экрана: для кадров без обвязки.
static Gfx centered(U8G2& u, const ScreenGeometry& g) {
  PanelPlacement p = panelPlacement(g);
  return Gfx(u, (g.width - p.width) / 2, (g.height - p.height) / 2, p.scale1000);
}

// Для анимации вписываем весь кадр 128×64 в круг по диагонали.
// Масштаб одинаков по обеим осям и постоянен на протяжении всей анимации.
static Gfx faceCanvas(U8G2& u, const ScreenGeometry& g) {
  if (!g.round) return centered(u, g);
  constexpr int width = 128, height = 64;
  int scale = static_cast<int>((g.width - 2) * 1000 / hypotf(width, height));
  int w = (width * scale + 500) / 1000;
  int h = (height * scale + 500) / 1000;
  return Gfx(u, (g.width - w) / 2, (g.height - h) / 2, scale);
}

void drawFaceFrame(U8G2& u, const ScreenGeometry& g, Face& face, uint32_t now, bool invert) {
  canvasUsePage(-1);
  const uint8_t* bits = face.frame(now);
  if (bits) {
    Gfx d = faceCanvas(u, g);
    d.ink(INK_ACCENT);
    d.drawBitmap(0, 0, 16, 64, bits);
  }
  if (invert) {  // негатив — на весь экран, а не только на место панели
    canvasInk(INK_VALUE);
    u.setDrawColor(2);
    u.drawBox(0, 0, g.width, g.height);
    u.setDrawColor(1);
  }
}

void drawToastFrame(U8G2& u, const ScreenGeometry& g, const char* text) {
  canvasUsePage(-1);
  Gfx d = centered(u, g);
  drawToast(d, text);
}

// Шкала 1..10 — десять делений, заполненные — до значения.
static void drawLevel(Gfx& d, int right, int y, uint8_t level) {
  for (int i = 0; i < 10; i++) {
    int x = right - 40 + i * 4;
    if (i < level) d.drawBox(x, y, 3, 7); else d.drawBox(x, y + 6, 3, 1);
  }
}

// Начало строки UTF-8, которое помещается в width точек текущего шрифта (если обрезано — с точкой).
static void fitText(Gfx& d, const char* s, int width, char* out, size_t n) {
  snprintf(out, n, "%s", s);
  if (d.getStrWidth(out) <= width) return;
  size_t len = strlen(out);
  while (len > 0) {
    do {
      len--;
    } while (len > 0 && (static_cast<unsigned char>(out[len]) & 0xC0) == 0x80);
    out[len] = '.';
    out[len + 1] = '\0';
    if (d.getStrWidth(out) <= width) return;
  }
}

// Значение пункта справа; не помещается обычным шрифтом — мелким.
static void drawValue(Gfx& d, int right, int y, int width, const char* value) {
  if (d.getStrWidth(value) > width) {
    d.setFont(smallTextFont());
    drawRightAt(d, right, y - 1, value);
    d.setFont(textFont());
  } else {
    drawRightAt(d, right, y, value);
  }
}

// Раздел «Эмоции»: слева список с отметками, справа — анимация выбранной и её полное название.
static void drawEmotionsMenu(Gfx& d, const SettingsMenu& menu, uint32_t now) {
  const MenuOptions& o = menu.options();
  const int rows = o.emotionCount + 1;  // и «Готово»
  const int row = menu.emotionCursor();
  static int lastRow = -1;
  static uint32_t rowAt = 0;
  if (row != lastRow) {
    lastRow = row;
    rowAt = now;
  }
  d.setFont(smallTextFont());
  char head[32];
  int enabled = 0;
  for (int i = 0; i < o.emotionCount; i++) enabled += menu.emotionOn(static_cast<uint8_t>(i));
  snprintf(head, sizeof head, "%s %d/%d", text(TXT_EMOTIONS_TITLE), enabled, o.emotionCount);
  d.drawStr(0, 7, head);
  // Подсказка — справа сверху, если помещается рядом с заголовком; иначе — под названием.
  bool hintTop = d.getStrWidth(head) + d.getStrWidth(text(TXT_EMOTIONS_HINT)) + 4 <= kW;
  if (hintTop) drawRight(d, 7, text(TXT_EMOTIONS_HINT));
  // Список: 6 строк по 9 точек, выбранная — светлой полосой.
  const int kRows = 6, kListW = 62;
  int first = row - 2;
  if (first > rows - kRows) first = rows - kRows;
  if (first < 0) first = 0;
  char name[64];
  for (int i = 0; i < kRows && first + i < rows; i++) {
    int r = first + i;
    int y = 10 + i * 9;
    bool chosen = r == row;
    if (chosen) {
      d.drawBox(0, y, kListW, 9);
      d.setDrawColor(0);
    }
    if (r < o.emotionCount) {
      if (menu.emotionOn(static_cast<uint8_t>(r))) d.drawBox(2, y + 2, 5, 5); else d.drawFrame(2, y + 2, 5, 5);
      fitText(d, emotionName(o.emotions[r]), kListW - 11, name, sizeof name);
      d.drawStr(10, y + 7, name);
    } else {
      d.drawStr(10, y + 7, text(TXT_DONE));
    }
    d.setDrawColor(1);
  }
  // Справа: анимация вдвое меньше (точка видна, если светится хоть одна из четырёх) и название.
  if (row < o.emotionCount) {
    int id = o.emotions[row];
    uint32_t length = dasaiLength(id);
    const uint8_t* bits = length ? dasaiFrame(id, (now - rowAt) % length) : nullptr;
    const int px = 64, py = 10;
    d.drawFrame(px - 1, py - 1, 66, 34);
    if (bits) {
      d.ink(INK_ACCENT);  // как сами глазки и анимации
      for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 64; x++) {
          int sx = x * 2, sy = y * 2;
          auto lit = [&](int xx, int yy) { return (bits[yy * 16 + xx / 8] >> (7 - xx % 8)) & 1; };
          if (lit(sx, sy) || lit(sx + 1, sy) || lit(sx, sy + 1) || lit(sx + 1, sy + 1)) d.drawPixel(px + x, py + y);
        }
      }
      d.inkAuto();
    }
    // Полное название — в две строки под анимацией.
    const char* full = emotionName(id);
    char line1[64];
    fitText(d, full, 64, line1, sizeof line1);
    size_t cut = strlen(line1);
    if (cut && line1[cut - 1] == '.' && strcmp(line1, full) != 0) {
      // не поместилось: первая строка — до последнего пробела, остаток — второй строкой
      const char* space = nullptr;
      for (const char* p = full; *p && static_cast<size_t>(p - full) < cut; p++) {
        if (*p == ' ') space = p;
      }
      size_t head1 = space ? static_cast<size_t>(space - full) : cut - 1;
      snprintf(line1, sizeof line1, "%.*s", static_cast<int>(head1), full);
      d.drawStr(px, 52, line1);
      fitText(d, full + head1 + (space ? 1 : 0), 64, name, sizeof name);
      d.drawStr(px, 61, name);
    } else {
      d.drawStr(px, 52, line1);
      if (!hintTop) d.drawStr(px, 61, text(TXT_EMOTIONS_HINT));
    }
  } else if (!hintTop) {
    d.drawStr(64, 30, text(TXT_EMOTIONS_HINT));
  }
}

void drawMenuFrame(U8G2& u, const ScreenGeometry& g, const SettingsMenu& menu, uint32_t now) {
  canvasUsePage(-1);
  Gfx d = centered(u, g);
  // Буквы — без фона: на светлой полосе они вырезаются тёмными; с фоном (режим 0) U8g2 закрашивает
  // прямоугольник буквы светлым — на цветном экране он получал краску текста и выходил пятнами.
  d.setFontMode(1);
  if (menu.inEmotions()) {
    drawEmotionsMenu(d, menu, now);
    d.setFontMode(0);
    return;
  }
  const DeviceSettings& s = menu.shown();
  const int cursor = menu.cursor();
  // Верхняя строка: что делают касание и удержание; в обычном режиме — ещё и где мы в списке.
  d.setFont(smallTextFont());
  if (menu.editing()) {
    drawCentered(d, 7, text(TXT_MENU_EDIT_HINT));
  } else {
    char pos[8];
    snprintf(pos, sizeof pos, "%d/%d", menu.visibleIndex(static_cast<uint8_t>(cursor)) + 1, menu.visibleCount());
    d.drawStr(0, 7, text(TXT_MENU_TITLE));
    drawRight(d, 7, pos);
  }
  // Четыре строки по 13 точек; список прокручивается так, чтобы выбранный пункт был виден с соседом.
  uint8_t items[kMenuItems];
  int count = 0;
  for (uint8_t i = 0; i < kMenuItems; i++) {
    if (menu.visible(i)) items[count++] = i;
  }
  int at = menu.visibleIndex(static_cast<uint8_t>(cursor));
  int first = at - 1;
  if (first > count - 4) first = count - 4;
  if (first < 0) first = 0;
  static const Text kLabel[kMenuItems] = {TXT_MENU_SOUND,  TXT_MENU_BRIGHTNESS, TXT_MENU_MODE, TXT_MENU_VOLUME,
                                          TXT_MENU_ROTATION, TXT_MENU_COLOR,    TXT_MENU_LANG, TXT_MENU_EMOTIONS,
                                          TXT_MENU_SAVE,   TXT_MENU_BACK, TXT_MENU_LED, TXT_MENU_WIFI};
  d.setFont(textFont());
  for (int row = 0; row < 4 && first + row < count; row++) {
    int item = items[first + row];
    int y = 12 + row * 13;
    bool chosen = item == cursor;
    if (chosen) {
      d.drawRBox(0, y, kW, 12, 2);  // выбранный пункт — светлая полоса, текст на ней тёмный
      d.setDrawColor(0);
    }
    const char* label = text(kLabel[item]);
    d.drawStr(4, y + 10, label);
    // Активный пункт: значение в тёмной рамке внутри светлой полосы.
    bool active = chosen && menu.editing();
    int right = kW - 4;
    int room = right - 4 - d.getStrWidth(label) - 6;  // сколько места у значения
    if (active) {
      int w = item == MENU_COLOR ? room + 4 : 48;
      d.setDrawColor(0);
      d.drawRBox(right - w + 2, y + 1, w, 10, 2);
      d.setDrawColor(1);
    }
    char buf[16];
    switch (item) {
      case MENU_LED: drawRightAt(d, right, y + 10, text(s.led ? TXT_ON : TXT_OFF)); break;
      case MENU_SOUND: drawRightAt(d, right, y + 10, text(s.sound ? TXT_ON : TXT_OFF)); break;
      case MENU_MODE: drawRightAt(d, right, y + 10, text(s.invert ? TXT_NEGATIVE : TXT_NORMAL)); break;
      case MENU_BRIGHTNESS: drawLevel(d, right, y + 2, s.brightness); break;
      case MENU_VOLUME: drawLevel(d, right, y + 2, s.volume); break;
      case MENU_ROTATION:
        // градусы: число и кружок (знака ° в шрифтах нет)
        snprintf(buf, sizeof buf, "%d", (s.rotation & 3) * 90);
        drawRightAt(d, right - 4, y + 10, buf);
        d.drawFrame(right - 3, y + 2, 3, 3);
        break;
      case MENU_COLOR: drawValue(d, right, y + 10, room, colorName(s.color)); break;
      case MENU_LANG: drawRightAt(d, right, y + 10, text(TXT_LANG_NAME)); break;
      case MENU_EMOTIONS: {
        int on = 0;
        for (int i = 0; i < menu.options().emotionCount; i++) on += menu.emotionOn(static_cast<uint8_t>(i));
        snprintf(buf, sizeof buf, "%d/%d", on, menu.options().emotionCount);
        drawRightAt(d, right, y + 10, buf);
        break;
      }
      default: break;
    }
    d.setDrawColor(1);
  }
  d.setFontMode(0);
}

void drawBadDataFrame(U8G2& u, const ScreenGeometry& g, const char* rawLine) {
  canvasUsePage(-1);
  Gfx d = centered(u, g);
  drawBadData(d, rawLine);
}

// --- Обвязка прямоугольных экранов -------------------------------------------------------

// Ряд шифт-огней во всю ширину над страницей.
static void drawShiftStrip(U8G2& u, const ScreenGeometry& g, int height, const Telemetry& t) {
  static const int kGap = 2;
  int count = g.width >= 320 ? 16 : (g.width >= 160 ? 12 : 10);
  int segW = (g.width - (count - 1) * kGap) / count;
  int left = (g.width - (count * segW + (count - 1) * kGap)) / 2;
  int lit = shiftLightCount(t.rpm, t.maxRpm, count);
  for (int i = 0; i < count; i++) {
    int sx = left + i * (segW + kGap);
    canvasInk(i < lit ? lightInk(i, count) : static_cast<uint8_t>(INK_DIM));
    if (i < lit) u.drawBox(sx, 1, segW, height - 4); else u.drawFrame(sx, 1, segW, height - 4);
  }
}

// Низ портретного экрана (страница 128 точек шириной, высота не меньше 80): крупно передача
// и скорость, под скоростью отрыв, ниже прошлый и лучший круг.
static void drawTallExtras(Gfx& d, const Telemetry& t) {
  char buf[16];

  buf[0] = gearChar(t);
  buf[1] = '\0';
  d.setFont(u8g2_font_logisoso42_tr);
  drawAround(d, 22, 46, buf);

  snprintf(buf, sizeof buf, "%ld", static_cast<long>(clampSpeed(t.speed)));
  d.setFont(u8g2_font_logisoso28_tn);
  drawRight(d, 31, buf);
  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  d.setFont(u8g2_font_7x14B_tn);
  drawRight(d, 46, buf);

  d.drawHLine(0, 50, kW);
  d.setFont(u8g2_font_5x7_tr);
  d.ink(INK_LABEL);
  d.drawStr(0, 62, "LAST");
  d.drawStr(0, 77, "BEST");
  d.inkAuto();
  d.setFont(u8g2_font_7x14B_tn);
  formatLapTime(t.lastLapMs, buf, sizeof buf);
  drawRight(d, 63, buf);
  formatLapTime(t.bestLapMs, buf, sizeof buf);
  drawRight(d, 78, buf);
}

// Мелкая подпись и сразу за ней значение: ширина подписи зависит от масштаба, поэтому измеряется.
static void labelled(Gfx& d, int x, int y, const char* label, const char* value, uint8_t valueInk = INK_VALUE) {
  d.setFont(u8g2_font_4x6_tr);
  d.drawStr(x, y, label);
  int after = x + d.getStrWidth(label) + 3;
  d.setFont(u8g2_font_5x7_tr);
  d.inkOnce(valueInk);
  d.drawStr(after, y, value);
}

// Значение, прижатое к правому краю, и подпись перед ним.
static void labelledRight(Gfx& d, int y, const char* label, const char* value) {
  d.setFont(u8g2_font_5x7_tr);
  drawRight(d, y, value);
  int before = kW - d.getStrWidth(value) - 3;
  d.setFont(u8g2_font_4x6_tr);
  drawRightAt(d, before, y, label);
}

// Низ альбомного экрана (полоса высотой 22 точки страницы): прошлый и лучший круг, под ними
// топливо (или отрыв, если данных о топливе нет), позиция и круг.
static void drawWideExtras(Gfx& d, const Telemetry& t, const Extras& x) {
  char buf[24];

  formatLapTime(t.lastLapMs, buf, sizeof buf);
  labelled(d, 0, 9, "LAST", buf);
  formatLapTime(t.bestLapMs, buf, sizeof buf);
  labelledRight(d, 9, "BEST", buf);

  const char* label = x.hasCar ? "FUEL" : "GAP";
  if (x.hasCar) {
    int32_t fuel = clampTo(x.car.fuel10, 0, 9999), laps = clampTo(x.car.fuelLaps10, 0, 9999);
    snprintf(buf, sizeof buf, "%ld.%ldL %ld.%ld", static_cast<long>(fuel / 10), static_cast<long>(fuel % 10),
             static_cast<long>(laps / 10), static_cast<long>(laps % 10));
  } else {
    formatDelta(t.deltaMs, buf, sizeof buf);
  }
  labelled(d, 0, 20, label, buf, x.hasCar ? static_cast<uint8_t>(INK_VALUE) : deltaInk(t.deltaMs));
  d.setFont(u8g2_font_5x7_tr);
  char laps[12];
  formatLaps(t, laps, sizeof laps);
  snprintf(buf, sizeof buf, "P%ld %s", static_cast<long>(t.position), laps);
  drawRight(d, 20, buf);
}

// --- Обвязка круглого экрана ---------------------------------------------------------------

// Синус и косинус угла в четвертях градуса, умноженные на 16384.
static int sinQ(int q) {
  q %= 1440;
  if (q < 0) q += 1440;
  if (q <= 360) return kSinQuarter[q];
  if (q <= 720) return kSinQuarter[720 - q];
  if (q <= 1080) return -kSinQuarter[q - 720];
  return -kSinQuarter[1440 - q];
}
static int cosQ(int q) { return sinQ(q + 360); }
// Длина r под углом: проекция с округлением до пикселя.
static int project(int trig, int r) {
  int v = trig * r;
  return (v >= 0 ? v + 8192 : v - 8192) / 16384;
}

// Кольцо оборотов по краю: от «7 часов» по часовой до «5 часов», последние 5% — красная зона,
// отделённая разрывом.
static void drawRoundRing(U8G2& u, const ScreenGeometry& g, const Telemetry& t) {
  static const int kSweep = 270;
  static const int kSteps = kSweep * 4;  // шаг четверть градуса: на краю экрана это полпикселя
  int cx = g.width / 2, cy = g.height / 2;
  int outer = g.width / 2 - 1, inner = outer - kRoundRingWidth + 2;
  int fill = rpmBarWidth(t.rpm, t.maxRpm, kSteps);
  int redFrom = kSteps * 95 / 100;
  for (int i = 0; i <= kSteps; i++) {
    int q = 225 * 4 - i;  // угол луча в четвертях градуса
    int c = cosQ(q), s = sinQ(q);
    int ox = cx + project(c, outer), oy = cy - project(s, outer);
    int ix = cx + project(c, inner), iy = cy - project(s, inner);
    bool gap = i >= redFrom - 6 && i < redFrom;
    canvasInk(i >= redFrom ? INK_BAD : INK_BAR);
    if (i <= fill && fill > 0 && !gap) {
      u.drawLine(ix, iy, ox, oy);
      u.drawLine(ix + 1, iy, ox + 1, oy);  // второй луч закрывает просветы между соседними
    } else if (!gap) {
      if (i < redFrom) canvasInk(INK_FRAME);
      u.drawPixel(ox, oy);
      u.drawPixel(ix, iy);
      if (i >= redFrom && i % 12 == 0) u.drawLine(ix, iy, ox, oy);  // красная зона заштрихована
    }
  }
}

// Над страницей позиция, круг и время круга; под ней отрыв и прошлый круг.
static void drawRoundExtras(Gfx& d, const Telemetry& t) {
  char buf[24];
  char part[12];

  formatLaps(t, part, sizeof part);
  snprintf(buf, sizeof buf, "P%ld %s", static_cast<long>(t.position), part);
  d.setFont(u8g2_font_5x7_tr);
  drawCentered(d, -19, buf);
  formatLapTime(t.curLapMs, buf, sizeof buf);
  d.setFont(u8g2_font_7x14B_tn);
  drawCentered(d, -4, buf);

  formatDelta(t.deltaMs, buf, sizeof buf);
  d.inkOnce(deltaInk(t.deltaMs));
  d.setFont(u8g2_font_7x14B_tn);
  drawCentered(d, kH + 15, buf);
  formatLapTime(t.lastLapMs, part, sizeof part);
  snprintf(buf, sizeof buf, "LAST %s", part);
  d.setFont(u8g2_font_5x7_tr);
  drawCentered(d, kH + 27, buf);
}

// --- Приборка -----------------------------------------------------------------------------

void drawDashFrame(U8G2& u, const ScreenGeometry& g, int page, const Telemetry& t, const Extras& x,
                   const TrackMap& map, bool flash, uint32_t now) {
  canvasUsePage(page);
  PanelPlacement p = panelPlacement(g);
  Gfx d(u, p.x, p.y, p.scale1000);
  if (p.scale1000 == 1000 && p.height == g.height) {  // страница занимает экран целиком
    drawPage(d, page, t, x, map, flash, now);
    return;
  }

  // Страница не должна залезать на обвязку: длинный текст обрезается по её границе.
  u.setClipWindow(p.x, p.y, p.x + p.width, p.y + p.height);
  drawPage(d, page, t, x, map, flash, now);
  u.setMaxClipWindow();
  u.setDrawColor(1);
  u.setFontMode(0);

  if (g.round) {
    drawRoundRing(u, g, t);
    drawRoundExtras(d, t);
    return;
  }
  drawShiftStrip(u, g, p.y, t);
  int below = p.y + p.height;
  int room = g.height - below;  // сколько точек экрана осталось под страницей
  if (room * 1000 >= 80 * p.scale1000) {
    Gfx extras(u, 0, below + (room - 80 * p.scale1000 / 1000) / 2, p.scale1000);
    drawTallExtras(extras, t);
  } else {
    Gfx extras(u, 0, below + (room - 22 * p.scale1000 / 1000) / 2, p.scale1000);
    drawWideExtras(extras, t, x);
  }
}
