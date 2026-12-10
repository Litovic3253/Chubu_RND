#include "screen.h"

static const int kPanelW = 128, kPanelH = 64;

bool isOled(uint8_t kind) { return kind == DISPLAY_SSD1306 || kind == DISPLAY_SH1106; }

bool rotationAllowed(uint8_t kind, uint8_t quarterTurns) {
  if (kind >= kDisplayKindCount || quarterTurns > 3) return false;
  return isOled(kind) ? quarterTurns % 2 == 0 : true;
}

ScreenGeometry screenGeometry(uint8_t kind, uint8_t quarterTurns) {
  bool sideways = quarterTurns % 2 == 1;
  switch (kind) {
    case DISPLAY_ST7735: return sideways ? ScreenGeometry{160, 128, false} : ScreenGeometry{128, 160, false};
    case DISPLAY_ST7789: return sideways ? ScreenGeometry{320, 240, false} : ScreenGeometry{240, 320, false};
    case DISPLAY_GC9A01: return ScreenGeometry{240, 240, true};
    default: return ScreenGeometry{kPanelW, kPanelH, false};
  }
}

PanelPlacement panelPlacement(const ScreenGeometry& g) {
  if (g.round) {
    // Самая большая панель 2:1, углы которой не заходят на кольцо: x1.5 для круга 240.
    int16_t w = static_cast<int16_t>(kPanelW * 3 / 2), h = static_cast<int16_t>(kPanelH * 3 / 2);
    return PanelPlacement{static_cast<int16_t>((g.width - w) / 2), static_cast<int16_t>((g.height - h) / 2), w, h, 1500};
  }
  if (g.width == kPanelW && g.height == kPanelH) return PanelPlacement{0, 0, kPanelW, kPanelH, 1000};
  // Во всю ширину; сверху остаётся полоса шифт-огней, снизу — дополнительные данные.
  int16_t h = static_cast<int16_t>(g.width / 2);
  int16_t top = g.width >= 320 ? 22 : (g.width >= 240 ? 26 : 14);
  return PanelPlacement{0, top, g.width, h, static_cast<int16_t>(g.width * 1000L / kPanelW)};
}