#include "theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RGB(r, g, b) static_cast<uint16_t>((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))

// Цвет одноцветного типа по его номеру (у 6 и 7 — не используется). Чёрный рисуется белым и выводится
// наоборот (themeInverted) — получается чёрное на белом.
static const uint16_t kMono[kThemeCount] = {
    RGB(255, 255, 255), RGB(255, 172, 0), RGB(0, 255, 64),  RGB(0, 229, 255), RGB(255, 48, 48),   RGB(255, 235, 0),
    RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 83, 20), RGB(255, 128, 0), RGB(170, 240, 0),
    RGB(40, 90, 255),   RGB(110, 70, 255), RGB(170, 60, 255),  RGB(240, 40, 180)};

static const uint16_t kWhite = RGB(255, 255, 255);
static const uint16_t kGray = RGB(150, 150, 150);
static const uint16_t kLight = RGB(200, 200, 200);

// Пять красок, которые у страниц разные: значения, подписи, рамки, акцент, шкала.
struct PageColours {
  uint16_t value, label, frame, accent, bar;
};

// Своя палитра: белые значения, голубые подписи, серо-синие рамки, янтарный акцент.
static const PageColours kCustom = {kWhite, RGB(110, 200, 255), RGB(120, 135, 155), RGB(255, 176, 0), RGB(255, 176, 0)};

// «Как в SimHub»: по строке на страницу, в порядке страниц (src/screens.cpp). Страницы, у которых
// нет панели-образца в SimHub (вождение, круги, стрелочный тахометр, руль, глазки), берут свою палитру.
static const PageColours kSimHub[] = {
    /*  0 SimpleDash   */ {kWhite, kGray, kGray, kWhite, RGB(190, 190, 190)},
    /*  1 вождение     */ kCustom,
    /*  2 круги        */ kCustom,
    /*  3 стрелочный   */ kCustom,
    /*  4 руль         */ kCustom,
    /*  5 карта        */ {kWhite, kGray, kWhite, RGB(255, 40, 40), kWhite},
    /*  6 MYTEC        */ {kWhite, RGB(255, 165, 0), kGray, kWhite, RGB(255, 60, 30)},
    /*  7 шины         */ {kWhite, kGray, RGB(60, 200, 80), kWhite, RGB(60, 200, 80)},
    /*  8 глазки       */ kCustom,
    /*  9 Civic        */ {kWhite, RGB(255, 140, 0), kLight, RGB(255, 80, 0), kWhite},
    /* 10 картинки     */ {kWhite, kWhite, kWhite, kWhite, kWhite},
    /* 11 AIM GS       */ {RGB(210, 225, 210), RGB(150, 170, 150), RGB(150, 170, 150), RGB(210, 225, 210), RGB(210, 225, 210)},
    /* 12 AIM MXS      */ {kWhite, RGB(120, 200, 255), RGB(90, 140, 190), kWhite, RGB(120, 200, 255)},
    /* 13 Audi         */ {kWhite, kGray, RGB(170, 170, 170), kWhite, kWhite},
    /* 14 ConceptDash  */ {kWhite, kGray, kGray, RGB(60, 170, 255), RGB(255, 60, 40)},
    /* 15 ControlCenter*/ {kWhite, kGray, kLight, kWhite, RGB(50, 90, 255)},
    /* 16 Ferrari      */ {kWhite, RGB(0, 200, 255), RGB(255, 212, 0), kWhite, RGB(255, 212, 0)},
    /* 17 GaugeLand    */ {kWhite, kGray, RGB(200, 215, 60), kWhite, kWhite},
    /* 18 MYTEC C127   */ {kWhite, RGB(0, 200, 255), RGB(0, 120, 200), kWhite, RGB(0, 200, 255)},
    /* 19 MYTEC D153   */ {kWhite, kLight, kGray, RGB(220, 220, 220), RGB(255, 40, 40)},
    /* 20 MobileDash   */ {RGB(255, 230, 0), kWhite, kGray, kWhite, RGB(255, 40, 40)},
    /* 21 соперники    */ {kWhite, RGB(255, 200, 0), kGray, RGB(255, 200, 0), kWhite},
    /* 22 перегрузки   */ {kWhite, kGray, RGB(255, 40, 40), kWhite, kWhite},
    /* 23 BOSCH DDU8   */ {kWhite, kGray, RGB(230, 190, 60), RGB(50, 110, 235), kWhite},
    /* 24 FordGT       */ {kWhite, kGray, RGB(230, 60, 60), kWhite, kLight},
    /* 25 топливо      */ {kWhite, kGray, kWhite, RGB(50, 205, 70), RGB(50, 205, 70)},
    /* 26 Hud          */ {kWhite, kGray, RGB(60, 110, 230), kWhite, kWhite},
    /* 27 таблица      */ {kWhite, RGB(255, 165, 0), kGray, RGB(170, 170, 170), kWhite},
    /* 28 мини-таблица */ {kWhite, RGB(255, 165, 0), kGray, RGB(170, 170, 170), kWhite},
    /* 29 секторы      */ {kWhite, RGB(255, 165, 0), kGray, RGB(255, 165, 0), kWhite},
    /* 30 грузовик     */ {kWhite, kGray, kGray, RGB(255, 150, 0), RGB(255, 150, 0)},
    /* 31 компьютер    */ {kWhite, kGray, RGB(90, 160, 255), kWhite, RGB(30, 144, 255)},
};
static const int kSimHubPages = sizeof kSimHub / sizeof kSimHub[0];

// Своя палитра пользователя (THEME_CUSTOM); пока не задана — как kCustom.
static PageColours userPalette = kCustom;
static const uint32_t kDefaultPalette[kPaletteColours] = {0xFFFFFF, 0x6EC8FF, 0x78879B, 0xFFB000, 0xFFB000};

static uint16_t rgb565(uint32_t c) { return RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }

void defaultPalette(uint32_t out[kPaletteColours]) { memcpy(out, kDefaultPalette, sizeof kDefaultPalette); }

void themeSetPalette(const uint32_t rgb[kPaletteColours]) {
  userPalette = {rgb565(rgb[0]), rgb565(rgb[1]), rgb565(rgb[2]), rgb565(rgb[3]), rgb565(rgb[4])};
}

bool parsePalette(const char* line, uint32_t out[kPaletteColours]) {
  static const char kPrefix[] = "#PALETTE;";
  if (strncmp(line, kPrefix, sizeof kPrefix - 1) != 0) return false;
  const char* p = line + sizeof kPrefix - 1;
  uint32_t v[kPaletteColours];
  for (int i = 0; i < kPaletteColours; i++) {
    char* end;
    for (int k = 0; k < 6; k++) {
      char ch = p[k];
      bool hex = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
      if (!hex) return false;
    }
    v[i] = static_cast<uint32_t>(strtoul(p, &end, 16));
    if (end != p + 6 || *end != (i + 1 < kPaletteColours ? ';' : '\0')) return false;
    p = end + 1;
  }
  memcpy(out, v, sizeof v);
  return true;
}

void formatPalette(const uint32_t rgb[kPaletteColours], char* buf, size_t n) {
  snprintf(buf, n, "%06lX;%06lX;%06lX;%06lX;%06lX", static_cast<unsigned long>(rgb[0]), static_cast<unsigned long>(rgb[1]),
           static_cast<unsigned long>(rgb[2]), static_cast<unsigned long>(rgb[3]), static_cast<unsigned long>(rgb[4]));
}

void themePalette(uint8_t theme, int page, uint16_t out[kInkCount]) {
  if (theme >= kThemeCount || themeMono(theme)) {
    uint16_t colour = kMono[theme < kThemeCount ? theme : 0];
    for (int i = 0; i < kInkCount; i++) out[i] = colour;
    return;
  }
  const PageColours& c = theme == THEME_CUSTOM ? userPalette : (page >= 0 && page < kSimHubPages ? kSimHub[page] : kCustom);
  out[INK_VALUE] = c.value;
  out[INK_LABEL] = c.label;
  out[INK_FRAME] = c.frame;
  out[INK_ACCENT] = c.accent;
  out[INK_BAR] = c.bar;
  out[INK_NEEDLE] = RGB(255, 60, 30);
  out[INK_GOOD] = RGB(40, 220, 80);
  out[INK_WARN] = RGB(255, 214, 0);
  out[INK_BAD] = RGB(255, 48, 48);
  out[INK_INFO] = RGB(64, 150, 255);
  out[INK_DIM] = RGB(70, 70, 70);
}

uint8_t lightInk(int i, int count) {
  if (i * 10 < count * 5) return INK_GOOD;
  return i * 10 < count * 8 ? INK_WARN : INK_BAD;
}

uint8_t deltaInk(int32_t deltaMs) {
  if (deltaMs < 0) return INK_GOOD;
  return deltaMs > 0 ? INK_BAD : INK_VALUE;
}