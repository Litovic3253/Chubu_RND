#include "gfx.h"

#include <math.h>
#include <stdlib.h>

#include "framebuffer.h"

// --- Подбор шрифтов -----------------------------------------------------------------------

// Мелкие шрифты страниц и их замены для масштабов x1.25, x1.5, x1.875 и x2.5.
struct SmallFont {
  const uint8_t* base;
  const uint8_t* scaled[4];
};
static const SmallFont kSmall[] = {
    {u8g2_font_4x6_tr, {u8g2_font_5x7_tr, u8g2_font_6x10_tr, u8g2_font_7x13_tr, u8g2_font_10x20_tr}},
    {u8g2_font_5x7_tr, {u8g2_font_6x10_tr, u8g2_font_7x13_tr, u8g2_font_9x15_tr, u8g2_font_profont22_tr}},
    {u8g2_font_6x10_tr, {u8g2_font_7x13_tr, u8g2_font_9x15_tr, u8g2_font_10x20_tr, u8g2_font_profont29_tr}},
    {u8g2_font_6x12_tr, {u8g2_font_7x13_tr, u8g2_font_9x15_tr, u8g2_font_10x20_tr, u8g2_font_profont29_tr}},
    {u8g2_font_7x14B_tn, {u8g2_font_9x15B_tn, u8g2_font_10x20_tn, u8g2_font_profont22_tn, u8g2_font_profont29_tn}},
    {u8g2_font_7x14B_tr, {u8g2_font_9x15B_tr, u8g2_font_10x20_tr, u8g2_font_profont22_tr, u8g2_font_profont29_tr}},
    // Надписи по-русски (texts.cpp).
    // Крупные шрифты с кириллицей шире латинских того же размера, поэтому для мелких надписей —
    // не крупнее 10x20: строка в 21 знак должна помещаться в ширину экрана.
    {u8g2_font_5x7_t_cyrillic, {u8g2_font_6x12_t_cyrillic, u8g2_font_7x13_t_cyrillic, u8g2_font_9x15_t_cyrillic, u8g2_font_10x20_t_cyrillic}},
    {u8g2_font_6x12_t_cyrillic, {u8g2_font_7x13_t_cyrillic, u8g2_font_9x15_t_cyrillic, u8g2_font_10x20_t_cyrillic, u8g2_font_10x20_t_cyrillic}},
    {u8g2_font_9x15_t_cyrillic, {u8g2_font_10x20_t_cyrillic, u8g2_font_10x20_t_cyrillic, u8g2_font_inr24_t_cyrillic, u8g2_font_inr27_t_cyrillic}},
    {u8g2_font_10x20_t_cyrillic, {u8g2_font_inr24_t_cyrillic, u8g2_font_inr27_t_cyrillic, u8g2_font_inr33_t_cyrillic, u8g2_font_inr46_t_cyrillic}},
};

// Крупные цифры и буквы: семейство logisoso, размер — высота знака в точках.
struct SizedFont {
  int size;
  const uint8_t* font;
};
static const SizedFont kDigits[] = {
    {16, u8g2_font_logisoso16_tn}, {18, u8g2_font_logisoso18_tn}, {20, u8g2_font_logisoso20_tn},
    {22, u8g2_font_logisoso22_tn}, {24, u8g2_font_logisoso24_tn}, {26, u8g2_font_logisoso26_tn},
    {28, u8g2_font_logisoso28_tn}, {30, u8g2_font_logisoso30_tn}, {32, u8g2_font_logisoso32_tn},
    {34, u8g2_font_logisoso34_tn}, {38, u8g2_font_logisoso38_tn}, {42, u8g2_font_logisoso42_tn},
    {46, u8g2_font_logisoso46_tn}, {50, u8g2_font_logisoso50_tn}, {54, u8g2_font_logisoso54_tn},
    {58, u8g2_font_logisoso58_tn}, {62, u8g2_font_logisoso62_tn}, {78, u8g2_font_logisoso78_tn},
    {92, u8g2_font_logisoso92_tn},
};
static const SizedFont kLetters[] = {
    {16, u8g2_font_logisoso16_tr}, {18, u8g2_font_logisoso18_tr}, {20, u8g2_font_logisoso20_tr},
    {22, u8g2_font_logisoso22_tr}, {24, u8g2_font_logisoso24_tr}, {26, u8g2_font_logisoso26_tr},
    {28, u8g2_font_logisoso28_tr}, {30, u8g2_font_logisoso30_tr}, {32, u8g2_font_logisoso32_tr},
    {34, u8g2_font_logisoso34_tr}, {38, u8g2_font_logisoso38_tr}, {42, u8g2_font_logisoso42_tr},
    {46, u8g2_font_logisoso46_tr}, {50, u8g2_font_logisoso50_tr}, {54, u8g2_font_logisoso54_tr},
    {58, u8g2_font_logisoso58_tr},
};

template <size_t N>
static int sizeOf(const SizedFont (&table)[N], const uint8_t* font) {
  for (const SizedFont& f : table) {
    if (f.font == font) return f.size;
  }
  return 0;
}

// Самый большой шрифт не крупнее target (с допуском 4%: чуть больший лучше заметно меньшего).
template <size_t N>
static const SizedFont& fit(const SizedFont (&table)[N], int target) {
  const SizedFont* best = &table[0];
  for (const SizedFont& f : table) {
    if (f.size * 100 <= target * 104) best = &f;
  }
  return *best;
}

// Шрифт высотой target из семейства. Если нужного размера нет (он заметно больше самого
// крупного), берётся шрифт вдвое меньше и рисуется удвоенным.
template <size_t N>
static const uint8_t* sized(const SizedFont (&table)[N], int target, bool& doubled) {
  const SizedFont& direct = fit(table, target);
  doubled = direct.size * 100 < target * 87;
  return doubled ? fit(table, target / 2).font : direct.font;
}

// Номер столбца замен для масштаба: ближайший из x1.25, x1.5, x1.875, x2.5.
static int scaleColumn(int scale1000) {
  static const int kScales[4] = {1250, 1500, 1875, 2500};
  int best = 0;
  for (int i = 1; i < 4; i++) {
    if (abs(kScales[i] - scale1000) < abs(kScales[best] - scale1000)) best = i;
  }
  return best;
}

// --- Холст --------------------------------------------------------------------------------

Gfx::Gfx(U8G2& u, int ox, int oy, int scale1000) : u_(u), ox_(ox), oy_(oy), scale_(scale1000) {
  stroke_ = (scale1000 + 500) / 1000;
  if (stroke_ < 1) stroke_ = 1;
}

int Gfx::px(int v) const { return (v * scale_ + (v >= 0 ? 500 : -500)) / 1000; }

// Точка страницы (x) занимает на экране отрезок [x*s, (x+1)*s); её центр — середина отрезка.
int Gfx::cx(int x) const { return ox_ + static_cast<int>(lroundf(((2 * x + 1) * scale_ - 1000) / 2000.0f)); }
int Gfx::cy(int y) const { return oy_ + static_cast<int>(lroundf(((2 * y + 1) * scale_ - 1000) / 2000.0f)); }
int Gfx::radius(int r) const { return static_cast<int>(lroundf(((2 * r + 1) * scale_ - 1000) / 2000.0f)); }

void Gfx::use(uint8_t fallback) { canvasInk(explicit_ >= 0 ? static_cast<uint8_t>(explicit_) : fallback); }

// Краска текста по шрифту страницы: самым мелким пишутся подписи, крупными буквами — передача.
static uint8_t fontInk(const uint8_t* font) {
  if (font == u8g2_font_4x6_tr) return INK_LABEL;
  if (font == u8g2_font_7x14B_tr || sizeOf(kLetters, font)) return INK_ACCENT;
  return INK_VALUE;
}

void Gfx::setFont(const uint8_t* font) {
  doubled_ = false;
  fontInk_ = fontInk(font);
  if (!exact()) {
    int column = scaleColumn(scale_);
    for (const SmallFont& f : kSmall) {
      if (f.base == font) {
        u_.setFont(f.scaled[column]);
        return;
      }
    }
    if (int size = sizeOf(kDigits, font)) {
      u_.setFont(sized(kDigits, size * scale_ / 1000, doubled_));
      return;
    }
    if (int size = sizeOf(kLetters, font)) {
      u_.setFont(sized(kLetters, size * scale_ / 1000, doubled_));
      return;
    }
  }
  u_.setFont(font);
}

// Строки — в UTF-8: латиница рисуется как раньше, а русские надписи — шрифтами с кириллицей.
int Gfx::strWidthPx(const char* s) { return u_.getUTF8Width(s) * (doubled_ ? 2 : 1); }

int Gfx::getStrWidth(const char* s) {
  if (exact()) return u_.getUTF8Width(s);
  return (strWidthPx(s) * 1000 + scale_ / 2) / scale_;
}

void Gfx::drawStr(int x, int y, const char* s) { drawStrAligned(x, y, s, 0); }

void Gfx::drawStrAligned(int x, int y, const char* s, int align) {
  if (once_ >= 0) canvasInk(static_cast<uint8_t>(once_)); else use(fontInk_);
  once_ = -1;
  int left = sx(x) - (align ? strWidthPx(s) * align / 2 : 0);
  if (doubled_) u_.drawStrX2(left, sy(y), s); else u_.drawUTF8(left, sy(y), s);
}

void Gfx::box(int x, int y, int w, int h) {
  int x0 = sx(x), y0 = sy(y), x1 = sx(x + w), y1 = sy(y + h);
  if (x1 > x0 && y1 > y0) u_.drawBox(x0, y0, x1 - x0, y1 - y0);
}

void Gfx::drawBox(int x, int y, int w, int h) {
  use(INK_ACCENT);
  box(x, y, w, h);
}

void Gfx::drawPixel(int x, int y) {
  use(INK_FRAME);
  if (exact()) u_.drawPixel(ox_ + x, oy_ + y); else box(x, y, 1, 1);
}

void Gfx::drawHLine(int x, int y, int w) {
  use(INK_FRAME);
  box(x, y, w, 1);
}

void Gfx::drawVLine(int x, int y, int h) {
  use(INK_FRAME);
  box(x, y, 1, h);
}

void Gfx::drawLine(int x0, int y0, int x1, int y1) {
  use(INK_FRAME);
  if (exact()) {
    u_.drawLine(ox_ + x0, oy_ + y0, ox_ + x1, oy_ + y1);
    return;
  }
  int ax = cx(x0), ay = cy(y0), bx = cx(x1), by = cy(y1);
  bool flat = abs(bx - ax) >= abs(by - ay);  // утолщаем поперёк основного направления
  for (int i = 0; i < stroke_; i++) {
    int o = i - (stroke_ - 1) / 2;
    if (flat) u_.drawLine(ax, ay + o, bx, by + o); else u_.drawLine(ax + o, ay, bx + o, by);
  }
}

void Gfx::drawFrame(int x, int y, int w, int h) {
  use(INK_FRAME);
  int x0 = sx(x), y0 = sy(y), fw = sx(x + w) - x0, fh = sy(y + h) - y0;
  if (fw <= 0 || fh <= 0) return;
  int t = stroke_;
  if (2 * t >= fw || 2 * t >= fh) {
    u_.drawBox(x0, y0, fw, fh);
    return;
  }
  u_.drawBox(x0, y0, fw, t);
  u_.drawBox(x0, y0 + fh - t, fw, t);
  u_.drawBox(x0, y0 + t, t, fh - 2 * t);
  u_.drawBox(x0 + fw - t, y0 + t, t, fh - 2 * t);
}

// Радиус скругления, с которым U8g2 справится для прямоугольника w x h.
static int cornerRadius(int r, int w, int h) {
  int limit = (w < h ? w : h) / 2 - 1;
  if (r > limit) r = limit;
  return r < 0 ? 0 : r;
}

void Gfx::drawRBox(int x, int y, int w, int h, int r) {
  use(INK_ACCENT);
  int x0 = sx(x), y0 = sy(y), fw = sx(x + w) - x0, fh = sy(y + h) - y0;
  if (fw <= 0 || fh <= 0) return;
  int rr = cornerRadius(exact() ? r : px(r), fw, fh);
  if (rr == 0) u_.drawBox(x0, y0, fw, fh); else u_.drawRBox(x0, y0, fw, fh, rr);
}

void Gfx::drawRFrame(int x, int y, int w, int h, int r) {
  use(INK_FRAME);
  int x0 = sx(x), y0 = sy(y), fw = sx(x + w) - x0, fh = sy(y + h) - y0;
  for (int i = 0; i < stroke_ && fw - 2 * i > 2 && fh - 2 * i > 2; i++) {
    int rr = cornerRadius((exact() ? r : px(r)) - i, fw - 2 * i, fh - 2 * i);
    if (rr == 0) u_.drawFrame(x0 + i, y0 + i, fw - 2 * i, fh - 2 * i);
    else u_.drawRFrame(x0 + i, y0 + i, fw - 2 * i, fh - 2 * i, rr);
  }
}

void Gfx::ring(int cxp, int cyp, int r, int thick, uint8_t opt) {
  long outer = static_cast<long>(r) * r + r;  // + r — как у окружности Брезенхэма, без «рожек» на осях
  int ri = r - thick;
  long inner = ri >= 0 ? static_cast<long>(ri) * ri + ri : -1;
  for (int dy = -r; dy <= r; dy++) {
    long d2 = static_cast<long>(dy) * dy;
    if (d2 > outer) continue;
    int xo = static_cast<int>(sqrtf(static_cast<float>(outer - d2)));
    int from = inner >= d2 ? static_cast<int>(sqrtf(static_cast<float>(inner - d2))) + 1 : 0;  // первая точка кольца справа
    bool right = (dy <= 0 && (opt & U8G2_DRAW_UPPER_RIGHT)) || (dy >= 0 && (opt & U8G2_DRAW_LOWER_RIGHT));
    bool left = (dy <= 0 && (opt & U8G2_DRAW_UPPER_LEFT)) || (dy >= 0 && (opt & U8G2_DRAW_LOWER_LEFT));
    if (xo < from) continue;
    if (right) u_.drawHLine(cxp + from, cyp + dy, xo - from + 1);
    if (left) {
      int near = from > 0 ? from : 1;  // центральный столбец уже нарисован правой половиной
      if (xo >= near) u_.drawHLine(cxp - xo, cyp + dy, xo - near + 1);
      if (from == 0 && !right) u_.drawPixel(cxp, cyp + dy);
    }
  }
}

void Gfx::drawCircle(int x, int y, int r, uint8_t opt) {
  use(INK_FRAME);
  if (exact()) u_.drawCircle(ox_ + x, oy_ + y, r, opt); else ring(cx(x), cy(y), radius(r), stroke_, opt);
}

void Gfx::drawDisc(int x, int y, int r) {
  use(INK_ACCENT);
  if (exact()) u_.drawDisc(ox_ + x, oy_ + y, r); else ring(cx(x), cy(y), radius(r), radius(r) + 1, U8G2_DRAW_ALL);
}

void Gfx::drawTriangle(int x0, int y0, int x1, int y1, int x2, int y2) {
  use(INK_ACCENT);
  if (exact()) u_.drawTriangle(ox_ + x0, oy_ + y0, ox_ + x1, oy_ + y1, ox_ + x2, oy_ + y2);
  else u_.drawTriangle(cx(x0), cy(y0), cx(x1), cy(y1), cx(x2), cy(y2));
}

void Gfx::drawBitmap(int x, int y, int cnt, int h, const uint8_t* bitmap) {
  use(INK_VALUE);
  if (exact()) {
    u_.drawBitmap(ox_ + x, oy_ + y, cnt, h, bitmap);
    return;
  }
  // Каждая строка экрана берёт ближайшую строку картинки; подряд идущие точки — одной линией.
  int w = cnt * 8;
  int x0 = sx(x), y0 = sy(y), x1 = sx(x + w), y1 = sy(y + h);
  for (int py = y0; py < y1; py++) {
    int srcY = (py - y0) * 1000 / scale_;
    if (srcY >= h) srcY = h - 1;
    const uint8_t* row = bitmap + srcY * cnt;
    int runStart = -1;
    for (int pxl = x0; pxl <= x1; pxl++) {
      int srcX = (pxl - x0) * 1000 / scale_;
      bool on = pxl < x1 && srcX < w && (row[srcX >> 3] & (0x80 >> (srcX & 7)));
      if (on && runStart < 0) runStart = pxl;
      if (!on && runStart >= 0) {
        u_.drawHLine(runStart, py, pxl - runStart);
        runStart = -1;
      }
    }
  }
}
