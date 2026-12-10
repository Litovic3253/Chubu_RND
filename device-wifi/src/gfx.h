#pragma once
#include <U8g2lib.h>

#include "theme.h"

// Холст панели. Страницы рисуют в координатах экрана 128x64, а холст переносит рисунок в
// нужное место экрана и увеличивает его: координаты умножаются на масштаб, линии становятся
// толще, шрифты заменяются на более крупные того же вида (не растягиваются, поэтому остаются
// чёткими). При масштабе 1 всё рисуется как есть, точка в точку.
//
// Названия методов те же, что у U8G2, чтобы код страниц не зависел от экрана.
//
// Цвет (на цветном экране). Страница красками не занимается: холст сам красит текст по шрифту
// (мелкий — подписи, крупные буквы — акцент, остальное — значения), линии и рамки — краской
// рамок, заливки — акцентом. Там, где цвет несёт смысл (шкала, стрелка, шифт-огни, отрыв),
// страница называет краску сама: ink() до рисования и inkAuto() после.
class Gfx {
 public:
  // (ox, oy) — где на экране левый верхний угол панели; scale1000 — масштаб в тысячных.
  Gfx(U8G2& u, int ox, int oy, int scale1000);

  // Масштаб 1: координаты страницы — это пиксели экрана.
  bool exact() const { return scale_ == 1000; }
  U8G2& raw() { return u_; }

  // Краска для всего, что рисуется дальше, пока не будет вызван inkAuto().
  void ink(uint8_t role) { explicit_ = static_cast<int8_t>(role); }
  void inkAuto() { explicit_ = -1; }
  // Краска только для следующей строки текста.
  void inkOnce(uint8_t role) { once_ = static_cast<int8_t>(role); }

  void setFont(const uint8_t* font);
  void setDrawColor(uint8_t color) { u_.setDrawColor(color); }
  void setFontMode(uint8_t transparent) { u_.setFontMode(transparent); }

  // Ширина строки в координатах страницы.
  int getStrWidth(const char* s);
  void drawStr(int x, int y, const char* s);
  // Строка, привязанная к точке x левым краем (0), серединой (1) или правым краем (2).
  // Точнее, чем считать x через getStrWidth: ширина крупного шрифта не кратна масштабу.
  void drawStrAligned(int x, int y, const char* s, int align);

  void drawPixel(int x, int y);
  void drawHLine(int x, int y, int w);
  void drawVLine(int x, int y, int h);
  void drawLine(int x0, int y0, int x1, int y1);
  void drawBox(int x, int y, int w, int h);
  void drawFrame(int x, int y, int w, int h);
  void drawRBox(int x, int y, int w, int h, int r);
  void drawRFrame(int x, int y, int w, int h, int r);
  void drawCircle(int cx, int cy, int r, uint8_t opt = U8G2_DRAW_ALL);
  void drawDisc(int cx, int cy, int r);
  void drawTriangle(int x0, int y0, int x1, int y1, int x2, int y2);
  // Картинка шириной cnt*8 точек, строки сверху вниз, старший бит — левая точка.
  void drawBitmap(int x, int y, int cnt, int h, const uint8_t* bitmap);

 private:
  void use(uint8_t fallback);  // выбрать краску: названную страницей или fallback
  void box(int x, int y, int w, int h);
  int px(int v) const;       // длина или смещение в пикселях экрана
  int sx(int x) const { return ox_ + px(x); }
  int sy(int y) const { return oy_ + px(y); }
  int cx(int x) const;       // центр точки страницы на экране
  int cy(int y) const;
  int radius(int r) const;
  int strWidthPx(const char* s);
  // Кольцо между радиусами r - thick и r (в пикселях экрана); thick > r — сплошной круг.
  void ring(int cxp, int cyp, int r, int thick, uint8_t opt);

  U8G2& u_;
  int ox_, oy_;
  int scale_;
  int stroke_;        // толщина линий в пикселях экрана
  bool doubled_ = false;  // текущий шрифт рисуется удвоенным
  uint8_t fontInk_ = INK_VALUE;  // краска текста текущим шрифтом
  int8_t explicit_ = -1;
  int8_t once_ = -1;
};
