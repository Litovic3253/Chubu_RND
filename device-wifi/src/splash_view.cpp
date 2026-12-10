#include "splash_view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "framebuffer.h"
#include "splashfx.h"

// Шрифты слова: у каждого — размеры от крупного к мелкому; берётся первый, в который слово помещается
// на этом экране. Номер шрифта — SplashConfig::font; в программе на ПК — тот же порядок
// (app/src/core/setup.ts, SPLASH_FONTS). Кириллица есть только в первом: русское слово всегда им.
static const uint8_t* const kNormal[] = {
    u8g2_font_inr53_t_cyrillic, u8g2_font_inr42_t_cyrillic, u8g2_font_inr33_t_cyrillic, u8g2_font_inr27_t_cyrillic,
    u8g2_font_inr24_t_cyrillic, u8g2_font_10x20_t_cyrillic, u8g2_font_9x15_t_cyrillic,
};
static const uint8_t* const kSport[] = {
    u8g2_font_logisoso58_tr, u8g2_font_logisoso54_tr, u8g2_font_logisoso50_tr, u8g2_font_logisoso46_tr,
    u8g2_font_logisoso42_tr, u8g2_font_logisoso38_tr, u8g2_font_logisoso34_tr, u8g2_font_logisoso30_tr,
    u8g2_font_logisoso26_tr, u8g2_font_logisoso22_tr, u8g2_font_logisoso18_tr, u8g2_font_logisoso16_tr,
};
static const uint8_t* const kBold[] = {
    u8g2_font_fub42_tr, u8g2_font_fub35_tr, u8g2_font_fub30_tr, u8g2_font_fub25_tr,
    u8g2_font_fub20_tr, u8g2_font_fub17_tr, u8g2_font_fub14_tr, u8g2_font_fub11_tr,
};
static const uint8_t* const kThin[] = {
    u8g2_font_fur42_tr, u8g2_font_fur35_tr, u8g2_font_fur30_tr, u8g2_font_fur25_tr,
    u8g2_font_fur20_tr, u8g2_font_fur17_tr, u8g2_font_fur14_tr, u8g2_font_fur11_tr,
};
static const uint8_t* const kSerif[] = {
    u8g2_font_osb41_tr, u8g2_font_osb35_tr, u8g2_font_osb29_tr, u8g2_font_osb26_tr,
    u8g2_font_osb21_tr, u8g2_font_osb18_tr, u8g2_font_ncenB14_tr, u8g2_font_ncenB10_tr,
};
static const uint8_t* const kItalic[] = {
    u8g2_font_lubBI24_tr, u8g2_font_lubBI19_tr, u8g2_font_lubBI14_tr,
    u8g2_font_lubBI12_tr, u8g2_font_lubBI10_tr, u8g2_font_lubBI08_tr,
};
static const uint8_t* const kTypewriter[] = {
    u8g2_font_courB24_tr, u8g2_font_courB18_tr, u8g2_font_courB14_tr,
    u8g2_font_courB12_tr, u8g2_font_courB10_tr, u8g2_font_courB08_tr,
};
static const uint8_t* const kPixel[] = {
    u8g2_font_spleen32x64_mr, u8g2_font_spleen16x32_mr, u8g2_font_spleen12x24_mr,
    u8g2_font_spleen8x16_mr, u8g2_font_spleen6x12_mr, u8g2_font_spleen5x8_mr,
};
static const uint8_t* const kOutline[] = {
    u8g2_font_maniac_tr, u8g2_font_lucasarts_scumm_subtitle_o_tr,
};

struct FontFamily {
  const uint8_t* const* sizes;
  uint8_t count;
};
#define FAMILY(list) {list, static_cast<uint8_t>(sizeof list / sizeof list[0])}
static const FontFamily kFamilies[] = {
    FAMILY(kNormal), FAMILY(kSport), FAMILY(kBold), FAMILY(kThin), FAMILY(kSerif),
    FAMILY(kItalic), FAMILY(kTypewriter), FAMILY(kPixel), FAMILY(kOutline),
};
static_assert(sizeof kFamilies / sizeof kFamilies[0] == kSplashFonts, "шрифтов столько же, сколько в splash.h");

// --- Слово ---

struct TextPiece {
  U8G2* u;
  int count;
  int baseline;
  int scale;  // 1000 = исходный размер
  FxBuf* output;
  FrameBuffer* glyph;
  uint8_t* cachedWord;
  bool* cacheValid;
  uint16_t code[kSplashTextMax];
  int16_t pen[kSplashTextMax + 1];  // где перо перед буквой i; pen[count] — после последней
};

// Слово рисуется по буквам: так же, как drawUTF8 (перо сдвигается на dx каждой буквы).
static void textDraw(void* ctx, int piece, bool, int dx, int dy) {
  TextPiece& t = *static_cast<TextPiece*>(ctx);
  const bool whole = t.cachedWord && piece < 0 && !dx && !dy;
  if (whole && *t.cacheValid) {
    memcpy(t.output->bits, t.cachedWord, t.output->bytes());
    return;
  }
  int from = piece < 0 ? 0 : piece, to = piece < 0 ? t.count : piece + 1;
  for (int i = from; i < to; i++) {
    if (!t.glyph) {
      t.u->drawGlyph(t.pen[i] + dx, t.baseline + dy, t.code[i]);
      continue;
    }
    // Отдельная маска буквы сохраняет курсивные свесы и эффекты по буквам.
    FrameBuffer& mask = *t.glyph;
    mask.clearBuffer();
    const int origin = 16, base = 80;
    mask.drawGlyph(origin, base, t.code[i]);
    int left = t.pen[i] + dx;
    int top = t.baseline + dy;
    const int ascent = t.u->getAscent(), descent = t.u->getDescent();
    u8g2_GetGlyphWidth(t.u->getU8g2(), t.code[i]);
    const int offset = t.u->getU8g2()->glyph_x_offset;
    const int right = offset + t.u->getU8g2()->font_decode.glyph_width;
    if (t.scale < 1000) {
      // При уменьшении сохраняем тонкие штрихи, даже если они уже одного пикселя.
      for (int y = -ascent; y <= -descent; ++y)
        for (int x = offset; x < right; ++x)
          if (mask.lit(origin + x, base + y))
            t.output->set(left + x * t.scale / 1000, top + y * t.scale / 1000);
      continue;
    }
    for (int y = -ascent * t.scale / 1000; y < (1-descent) * t.scale / 1000; y++) {
      int sy = base + static_cast<int>(floorf(y * 1000.0f / t.scale));
      for (int x = offset * t.scale / 1000; x < (right * t.scale + 999) / 1000; x++) {
        int sx = origin + (x >= 0 ? x * 1000 / t.scale : -((-x * 1000 + t.scale - 1) / t.scale));
        if (sx >= 0 && sx < mask.width() && sy >= 0 && sy < mask.height() && mask.lit(sx, sy))
          t.output->set(left + x, top + y);
      }
    }
  }
  if (whole) {
    memcpy(t.cachedWord, t.output->bits, t.output->bytes());
    *t.cacheValid = true;
  }
}

static void textSpan(void* ctx, int piece, bool, int* from, int* to) {
  TextPiece& t = *static_cast<TextPiece*>(ctx);
  *from = t.pen[piece];
  *to = t.pen[piece + 1];
}

// Самый крупный размер шрифта, в который слово помещается (или самый мелкий).
static void fitFont(U8G2& u, const ScreenGeometry& g, const SplashConfig& c, int& w, int& ascent, int& descent) {
  const FontFamily& fam = kFamilies[c.font < kSplashFonts && splashTextAscii(c.text) ? c.font : 0];
  // Высота — по всем знакам шрифта (у части букв верх выше заглавных), иначе проявление их не скроет.
  u.setFontRefHeightExtendedText();
  for (int i = 0; i < fam.count; i++) {
    u.setFont(fam.sizes[i]);
    w = u.getUTF8Width(c.text);
    ascent = u.getAscent();
    descent = u.getDescent();  // отрицательное
    if (w <= g.width - 6 && ascent - descent <= g.height - 4) break;
  }
}

// --- Логотип ---

struct LogoPiece {
  const uint8_t* src;
  FxBuf* out;
  int ox, oy, dw, dh;  // где картинка на экране и какого размера
};

static int ceilDiv(int a, int b) { return (a + b - 1) / b; }

static void logoDraw(void* ctx, int piece, bool rows, int dx, int dy) {
  LogoPiece& l = *static_cast<LogoPiece*>(ctx);
  for (int y = 0; y < l.dh; y++) {
    int sy = y * kLogoHeight / l.dh;
    if (piece >= 0 && rows && sy / (kLogoHeight / kLogoPieces) != piece) continue;
    for (int x = 0; x < l.dw; x++) {
      int sx = x * kLogoWidth / l.dw;
      if (piece >= 0 && !rows && sx / (kLogoWidth / kLogoPieces) != piece) continue;
      if (logoPixel(l.src, sx, sy)) l.out->set(l.ox + x + dx, l.oy + y + dy);
    }
  }
}

static void logoSpan(void* ctx, int piece, bool rows, int* from, int* to) {
  LogoPiece& l = *static_cast<LogoPiece*>(ctx);
  if (rows) {
    *from = l.oy + ceilDiv(piece * (kLogoHeight / kLogoPieces) * l.dh, kLogoHeight);
    *to = l.oy + ceilDiv((piece + 1) * (kLogoHeight / kLogoPieces) * l.dh, kLogoHeight);
  } else {
    *from = l.ox + ceilDiv(piece * (kLogoWidth / kLogoPieces) * l.dw, kLogoWidth);
    *to = l.ox + ceilDiv((piece + 1) * (kLogoWidth / kLogoPieces) * l.dw, kLogoWidth);
  }
}

// Логотип на экране: во всю ширину или высоту, без искажения, по центру; рамка — по его точкам.
static FxContent logoContent(LogoPiece& l, const uint8_t* logo, FxBuf& out) {
  int W = out.w, H = out.h;
  l.src = logo;
  l.out = &out;
  if (W * kLogoHeight <= H * kLogoWidth) {
    l.dw = W;
    l.dh = W * kLogoHeight / kLogoWidth;
  } else {
    l.dh = H;
    l.dw = H * kLogoWidth / kLogoHeight;
  }
  l.ox = (W - l.dw) / 2;
  l.oy = (H - l.dh) / 2;
  int minX = kLogoWidth, maxX = -1, minY = kLogoHeight, maxY = -1;
  for (int y = 0; y < kLogoHeight; y++) {
    for (int x = 0; x < kLogoWidth; x++) {
      if (!logoPixel(logo, x, y)) continue;
      if (x < minX) minX = x;
      if (x > maxX) maxX = x;
      if (y < minY) minY = y;
      if (y > maxY) maxY = y;
    }
  }
  FxContent c{};
  c.count = kLogoPieces;
  c.text = false;
  if (maxX < 0) {  // пустой — рамка во всю картинку
    minX = minY = 0;
    maxX = kLogoWidth - 1;
    maxY = kLogoHeight - 1;
  }
  c.bx = l.ox + ceilDiv(minX * l.dw, kLogoWidth);
  c.bw = l.ox + ceilDiv((maxX + 1) * l.dw, kLogoWidth) - c.bx;
  c.by = l.oy + ceilDiv(minY * l.dh, kLogoHeight);
  c.bh = l.oy + ceilDiv((maxY + 1) * l.dh, kLogoHeight) - c.by;
  c.ctx = &l;
  c.draw = logoDraw;
  c.span = logoSpan;
  return c;
}

// --- Кадр ---

static uint8_t* scratch = nullptr;
static size_t scratchSize = 0;

int drawSplashFrame(U8G2& u, const ScreenGeometry& g, const SplashConfig& c, const uint8_t* logo, uint32_t t) {
  uint32_t local = 0;
  int at = splashPartAt(c, logo != nullptr, t, local);
  if (at < 0) return 1000;
  SplashPart parts[2];
  splashParts(c, logo != nullptr, parts);
  const SplashPart& part = parts[at];

  FxBuf out{u.getBufferPtr(), u.getBufferTileWidth() * 8, u.getBufferTileHeight() * 8};
  if (scratchSize < out.bytes()) {
    free(scratch);
    scratch = static_cast<uint8_t*>(malloc(out.bytes()));
    scratchSize = scratch ? out.bytes() : 0;
    if (!scratch) return 1000;
  }
  // Всё — цветом свечения: краска ставится на весь кадр, потом точки ставятся прямо в буфер.
  canvasUsePage(-1);
  canvasInk(INK_ACCENT);
  u.setDrawColor(1);
  canvasFillInks(u, INK_ACCENT);
  memset(out.bits, 0, out.bytes());

  int p = splashEase(part.appearMs, c.smooth, local);
  int glow;
  if (part.logo) {
    LogoPiece l;
    FxContent content = logoContent(l, logo, out);
    glow = splashCompose(out, scratch, content, part.effect, p, local);
  } else {
    int w = 0, ascent = 0, descent = 0;
    fitFont(u, g, c, w, ascent, descent);
    TextPiece tp{};
    tp.u = &u;
    tp.count = utf8Count(c.text);
    if (tp.count > static_cast<int>(kSplashTextMax)) tp.count = kSplashTextMax;
    tp.scale = 1000;
    if ((g.round || c.wordSize) && w > 0) {
      const int h = ascent - descent;
      const float fit = g.round ? (g.width - 6) / hypotf(w, h)
                                : fminf((g.width - 6.0f) / w, (g.height - 4.0f) / h);
      tp.scale = static_cast<int>(fit * (c.wordSize ? c.wordSize : 90) * 10);
      static FrameBuffer glyph(128, 112);
      glyph.setFont(u.getU8g2()->font);
      glyph.setFontMode(1);
      tp.glyph = &glyph;
      tp.output = &out;
      // Полная маска нужна эффектам, которые каждый кадр начинают с целого слова.
      static uint8_t* bitmap = nullptr;
      static int cachedW, cachedH, cachedScale;
      static const uint8_t* cachedFont;
      static char cachedText[kSplashTextMax + 1];
      static bool valid;
      if (cachedW != out.w || cachedH != out.h) {
        free(bitmap);
        bitmap = static_cast<uint8_t*>(malloc(out.bytes()));
        cachedW = out.w;
        cachedH = out.h;
        valid = false;
      }
      if (!valid || cachedScale != tp.scale || cachedFont != u.getU8g2()->font || strcmp(cachedText, c.text)) {
        valid = false;
        cachedScale = tp.scale;
        cachedFont = u.getU8g2()->font;
        strcpy(cachedText, c.text);
      }
      tp.cachedWord = bitmap;
      tp.cacheValid = &valid;
    }
    w = w * tp.scale / 1000;
    ascent = ascent * tp.scale / 1000;
    descent = descent * tp.scale / 1000;
    int x = (g.width - w) / 2;
    tp.baseline = (g.height + ascent + descent) / 2;
    tp.pen[0] = static_cast<int16_t>(x);
    int advance = 0;
    for (int i = 0; i < tp.count; i++) {
      tp.code[i] = static_cast<uint16_t>(utf8CodeAt(c.text, i));
      advance += u8g2_GetGlyphWidth(u.getU8g2(), tp.code[i]);
      tp.pen[i + 1] = static_cast<int16_t>(x + advance * tp.scale / 1000);
    }
    FxContent content{};
    content.count = tp.count;
    content.text = true;
    content.bx = x;
    content.bw = w;
    content.by = tp.baseline - ascent;
    content.bh = ascent - descent;
    content.ctx = &tp;
    content.draw = textDraw;
    content.span = textSpan;
    u.setFontMode(1);  // буквы внахлёст (курсив) не стирают друг друга
    glow = splashCompose(out, scratch, content, part.effect, p, local);
    u.setFontMode(0);
    u.setFontRefHeightText();  // как у остальных экранов
  }
  canvasInk(INK_VALUE);
  return glow;
}

// --- Знаки шрифтов для программы на ПК ---

static void glyphLine(U8G2& u, uint16_t code, void (*emit)(const char*)) {
  // Шаг пера, ширина точек и сдвиг знака — из U8g2: по ним он считает ширину слова (getUTF8Width).
  int dx = u8g2_GetGlyphWidth(u.getU8g2(), code);
  int gw = u.getU8g2()->font_decode.glyph_width;
  int xoff = u8g2_GetXOffsetGlyph(u.getU8g2(), code);
  const int penX = 64, base = 128;
  u.clearBuffer();
  u.drawGlyph(penX, base, code);
  const int W = u.getBufferTileWidth() * 8, H = u.getBufferTileHeight() * 8;
  const uint8_t* bits = u.getBufferPtr();
  int minX = W, maxX = -1, minY = H, maxY = -1;
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      if (!((bits[(y >> 3) * W + x] >> (y & 7)) & 1)) continue;
      if (x < minX) minX = x;
      if (x > maxX) maxX = x;
      if (y < minY) minY = y;
      if (y > maxY) maxY = y;
    }
  }
  static char line[4200];
  if (maxX < 0) {
    snprintf(line, sizeof line, "G;%u;%d;%d;%d;0;0;0;0;", code, dx, gw, xoff);
    emit(line);
    return;
  }
  int bw = maxX - minX + 1, bh = maxY - minY + 1;
  int n = snprintf(line, sizeof line, "G;%u;%d;%d;%d;%d;%d;%d;%d;", code, dx, gw, xoff, minX - penX, minY - base, bw, bh);
  static const char kHex[] = "0123456789ABCDEF";
  for (int y = minY; y <= maxY; y++) {
    for (int x0 = minX; x0 <= maxX; x0 += 8) {
      uint8_t b = 0;
      for (int k = 0; k < 8; k++) {
        int x = x0 + k;
        if (x <= maxX && ((bits[(y >> 3) * W + x] >> (y & 7)) & 1)) b |= static_cast<uint8_t>(0x80 >> k);
      }
      if (n + 3 < static_cast<int>(sizeof line)) {
        line[n++] = kHex[b >> 4];
        line[n++] = kHex[b & 0x0F];
      }
    }
  }
  line[n] = '\0';
  emit(line);
}

void splashFontDump(U8G2& u, int family, void (*emit)(const char* line)) {
  if (family < 0 || family >= kSplashFonts) return;
  const FontFamily& fam = kFamilies[family];
  char line[64];
  u.setFontMode(1);
  for (int s = 0; s < fam.count; s++) {
    u.setFont(fam.sizes[s]);
    u.setFontRefHeightExtendedText();
    snprintf(line, sizeof line, "FONT;%d;%d;%d;%d", family, s, u.getAscent(), u.getDescent());
    emit(line);
    for (uint16_t code = 0x20; code <= 0x7E; code++) glyphLine(u, code, emit);
    if (family == 0) {
      for (uint16_t code = 0x400; code <= 0x45F; code++) glyphLine(u, code, emit);
    }
  }
  u.setFontMode(0);
  u.setFontRefHeightText();
  u.clearBuffer();
}
