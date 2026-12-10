#include "splashfx.h"

#include <string.h>

#include "splash.h"

// Порог растра 8x8 (Байер): точка видна, когда доля проявления больше её порога.
static const uint8_t kBayer[8][8] = {
    {0, 32, 8, 40, 2, 34, 10, 42},  {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38},
    {60, 28, 52, 20, 62, 30, 54, 22}, {3, 35, 11, 43, 1, 33, 9, 41},  {51, 19, 59, 27, 49, 17, 57, 25},
    {15, 47, 7, 39, 13, 45, 5, 37},  {63, 31, 55, 23, 61, 29, 53, 21},
};

uint32_t fxHash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

int fxBounce(int q) {
  if (q <= 0) return 0;
  if (q >= 1000) return 1000;
  // 7.5625·x² по участкам, как у обычного «отскока»: падение и три всё меньших подпрыгивания
  int64_t x = q;
  if (x < 364) return static_cast<int>(75625 * x * x / 10000000);
  if (x < 727) {
    x -= 545;
    return static_cast<int>(75625 * x * x / 10000000 + 750);
  }
  if (x < 909) {
    x -= 818;
    return static_cast<int>(75625 * x * x / 10000000 + 938);
  }
  x -= 955;
  return static_cast<int>(75625 * x * x / 10000000 + 984);
}

static int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Гасит в прямоугольнике [x0, x1) x [y0, y1) точки, которые при доле p ещё не проявились.
static void dither(FxBuf& b, int x0, int y0, int x1, int y1, int p) {
  if (p >= 1000) return;
  x0 = clampInt(x0, 0, b.w);
  x1 = clampInt(x1, 0, b.w);
  y0 = clampInt(y0, 0, b.h);
  y1 = clampInt(y1, 0, b.h);
  if (x0 >= x1 || y0 >= y1) return;
  uint8_t keep[8] = {};
  for (int x = 0; x < 8; ++x)
    for (int y = 0; y < 8; ++y)
      if (kBayer[y][x] * 1000 / 64 < p) keep[x] |= 1u << y;
  // Один байт U8g2 хранит восемь вертикальных точек с тем же периодом, что и растр.
  for (int y = y0 & ~7; y < y1; y += 8) {
    uint8_t outside = 0;
    for (int bit = 0; bit < 8; ++bit)
      if (y + bit < y0 || y + bit >= y1) outside |= 1u << bit;
    uint8_t* row = b.bits + (y / 8) * b.w;
    for (int x = x0; x < x1; ++x) row[x] &= keep[x & 7] | outside;
  }
}

// Кусок отдельным слоем: прежний кадр — в запас, кадр чистый; после — сложить с запасом.
static void layerBegin(FxBuf& out, uint8_t* scratch) {
  memcpy(scratch, out.bits, out.bytes());
  memset(out.bits, 0, out.bytes());
}

static void layerEnd(FxBuf& out, const uint8_t* scratch) {
  for (size_t i = 0, n = out.bytes(); i < n; i++) out.bits[i] |= scratch[i];
}

// Нарисованное — в запас, кадр чистый: дальше точки переносятся из запаса по-своему.
static FxBuf takeAside(FxBuf& out, uint8_t* scratch) {
  memcpy(scratch, out.bits, out.bytes());
  memset(out.bits, 0, out.bytes());
  return FxBuf{scratch, out.w, out.h};
}

int splashCompose(FxBuf& out, uint8_t* scratch, const FxContent& c, uint8_t effect, int p, uint32_t t) {
  const int W = out.w, H = out.h;
  int glow = 1000;
  switch (effect) {
    case SPLASH_LETTERS: {
      // Куски проявляются по очереди, внахлёст: каждому — 40% времени, начало — по порядку.
      int n = c.count;
      for (int i = 0; i < n; i++) {
        int start = n > 1 ? i * 600 / (n - 1) : 0;
        int q = (p - start) * 1000 / 400;
        if (q <= 0) continue;
        if (q > 1000) q = 1000;
        layerBegin(out, scratch);
        c.draw(c.ctx, i, false, 0, 0);
        int a, b;
        c.span(c.ctx, i, false, &a, &b);
        dither(out, a - c.bh, 0, b + c.bh, H, q);
        layerEnd(out, scratch);
      }
      break;
    }
    case SPLASH_SLIDE: {
      // Выезжает снизу и встаёт на место.
      int dy = (1000 - p) * (H - c.by) / 1000;
      c.draw(c.ctx, -1, false, 0, dy);
      break;
    }
    case SPLASH_REVEAL: {
      // Раскрывается от середины: снаружи окна столбцы гасятся.
      c.draw(c.ctx, -1, false, 0, 0);
      int half = (c.bw / 2 + 2) * p / 1000;
      int mid = c.bx + c.bw / 2;
      for (int x = 0; x < W; x++) {
        if (x >= mid - half && x < mid + half) continue;
        for (int y = 0; y < H; y++) out.reset(x, y);
      }
      break;
    }
    case SPLASH_TYPE: {
      // Печатная машинка: куски целиком, по одному; у слова — мигающий курсор после последней буквы,
      // у логотипа — черта под последней строкой, пока он печатается.
      bool rows = !c.text;
      int n = c.count;
      int shown = p * n / 1000;
      for (int i = 0; i < shown; i++) c.draw(c.ctx, i, rows, 0, 0);
      if (n <= 0) break;
      int a, b;
      if (c.text) {
        if (p >= 1000 && (t / 300) % 2 != 0) break;
        int x;
        if (shown < n) {
          c.span(c.ctx, shown, false, &a, &b);
          x = a;
        } else {
          c.span(c.ctx, n - 1, false, &a, &b);
          x = b;
        }
        int cw = c.bh / 12 < 2 ? 2 : c.bh / 12;
        for (int y = c.by; y < c.by + c.bh; y++) {
          for (int xx = x + 1; xx < x + 1 + cw; xx++) out.set(xx, y);
        }
      } else if (p < 1000) {
        int y = c.by;
        if (shown > 0) {
          c.span(c.ctx, shown - 1, true, &a, &b);
          y = b;
        }
        for (int x = c.bx; x < c.bx + c.bw; x++) {
          out.set(x, y);
          out.set(x, y + 1);
        }
      }
      break;
    }
    case SPLASH_NEON: {
      // Неон: буквы загораются по очереди, с перебоями, всё реже гаснут; на OLED мигает и яркость.
      int n = c.text ? c.count : 1;
      int lit = 0;
      for (int i = 0; i < n; i++) {
        int start = n > 1 ? i * 300 / (n - 1) : 0;
        int q = (p - start) * 1000 / 700;
        bool on;
        if (q >= 1000) {
          on = true;
        } else if (q <= 0) {
          on = false;
        } else {
          uint32_t h = fxHash(static_cast<uint32_t>(i) * 7919u + t / 70);
          on = static_cast<int>(h % 1000) < q;
        }
        if (!on) continue;
        lit++;
        c.draw(c.ctx, c.text ? i : -1, false, 0, 0);
      }
      if (n > 0 && lit < n) glow = 300 + 700 * lit / n;
      break;
    }
    case SPLASH_DOTS: {
      // Каждая точка летит на место из своей случайной точки экрана.
      c.draw(c.ctx, -1, false, 0, 0);
      FxBuf src = takeAside(out, scratch);
      for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
          if (!src.get(x, y)) continue;
          uint32_t h = fxHash(static_cast<uint32_t>(y * W + x));
          int sx = static_cast<int>(h % static_cast<uint32_t>(W));
          int sy = static_cast<int>((h >> 16) % static_cast<uint32_t>(H));
          out.set(sx + (x - sx) * p / 1000, sy + (y - sy) * p / 1000);
        }
      }
      break;
    }
    case SPLASH_ZOOM: {
      // Растёт из середины: каждая точка кадра берётся из уменьшенного рисунка.
      c.draw(c.ctx, -1, false, 0, 0);
      FxBuf src = takeAside(out, scratch);
      if (p <= 0) break;
      int cx = c.bx + c.bw / 2, cy = c.by + c.bh / 2;
      for (int y = 0; y < H; y++) {
        int sy = cy + (y - cy) * 1000 / p;
        for (int x = 0; x < W; x++) {
          if (src.get(cx + (x - cx) * 1000 / p, sy)) out.set(x, y);
        }
      }
      break;
    }
    case SPLASH_LASER: {
      // Луч во всю высоту идёт слева направо; позади него рисунок уже есть, у луча — искры.
      c.draw(c.ctx, -1, false, 0, 0);
      if (p >= 1000) break;
      int beam = c.bx + (c.bw + 1) * p / 1000;
      for (int x = beam; x < W; x++) {
        for (int y = 0; y < H; y++) out.reset(x, y);
      }
      for (int y = 0; y < H; y++) out.set(beam, y);
      int bh = c.bh > 0 ? c.bh : 1;
      for (uint32_t s = 0; s < 3; s++) {
        uint32_t h = fxHash(t / 40 * 3 + s);
        out.set(beam + 1 + static_cast<int>(h % 3), c.by + static_cast<int>((h >> 8) % static_cast<uint32_t>(bh)));
      }
      break;
    }
    case SPLASH_BOUNCE: {
      // Буквы падают сверху по очереди и подпрыгивают; логотип падает целиком.
      int n = c.text ? c.count : 1;
      for (int i = 0; i < n; i++) {
        int start = n > 1 ? i * 500 / (n - 1) : 0;
        int q = (p - start) * 1000 / 500;
        if (q <= 0) continue;
        if (q > 1000) q = 1000;
        int dy = -(1000 - fxBounce(q)) * (c.by + c.bh) / 1000;
        c.draw(c.ctx, c.text ? i : -1, false, 0, dy);
      }
      break;
    }
    case SPLASH_SHINE: {
      // Сплошная контрастная полоса видна и на штрихах, и в просветах.
      c.draw(c.ctx, -1, false, 0, 0);
      if (p < 500) {
        dither(out, 0, 0, W, H, p * 2);
        glow = p * 2;
        break;
      }
      if (p >= 1000) break;
      int band = c.bh / 5 < 4 ? 4 : c.bh / 5;
      int pos = (p - 500) * (c.bw + c.bh + band) / 500 - band;
      for (int y = c.by; y < c.by + c.bh; y++) {
        for (int x = c.bx; x < c.bx + c.bw; x++) {
          int d = (x - c.bx) + (c.by + c.bh - 1 - y);
          if (d < pos || d >= pos + band) continue;
          if (out.get(x, y)) out.reset(x, y);
          else out.set(x, y);
        }
      }
      break;
    }
    case SPLASH_GLITCH: {
      // Помехи: полосы по 4 строки сдвигаются и пропадают, чем ближе к концу — тем реже и меньше.
      c.draw(c.ctx, -1, false, 0, 0);
      FxBuf src = takeAside(out, scratch);
      int amp = (1000 - p) * (W / 8) / 1000;
      uint32_t f = t / 60;
      for (int y = 0; y < H; y++) {
        int dx = 0;
        if (p < 1000) {
          uint32_t h = fxHash(f * 977u + static_cast<uint32_t>(y >> 2) * 131u + 1u);
          if (amp > 0) dx = static_cast<int>(h % static_cast<uint32_t>(2 * amp + 1)) - amp;
          if (static_cast<int>((h >> 12) % 1000) < (1000 - p) / 4) continue;
        }
        for (int x = 0; x < W; x++) {
          if (src.get(x - dx, y)) out.set(x, y);
        }
      }
      break;
    }
    default: {  // SPLASH_FADE
      c.draw(c.ctx, -1, false, 0, 0);
      dither(out, 0, 0, W, H, p);
      glow = p;
      break;
    }
  }
  return glow;
}
