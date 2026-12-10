#include "framebuffer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shotcodec.h"

// Цветной холст в программе один; обычный рисовальщик U8g2 не знает, чей он, поэтому холст
// запоминается здесь.
static FrameBuffer* inkCanvas = nullptr;
static uint8_t currentInk = INK_VALUE;
static uint8_t theme = 0;

// Настоящего экрана за этим буфером нет: все обращения к «железу» ничего не делают.
static uint8_t nothing(u8x8_t*, uint8_t, uint8_t, void*) { return 1; }

// Через эту функцию U8g2 ставит каждую точку. Перед тем как точки появятся, запоминаем их краску.
// Стирание (цвет 0) красок не меняет; инверсия (цвет 2) красит только точки, которые загорятся.
static void hvlineWithInk(u8g2_t* u8g2, u8g2_uint_t x, u8g2_uint_t y, u8g2_uint_t len, uint8_t dir) {
  if (inkCanvas && inkCanvas->getU8g2() == u8g2 && u8g2->draw_color != 0) {
    inkCanvas->paint(x, y, len, dir != 0, u8g2->draw_color == 2);
  }
  u8g2_ll_hvline_vertical_top_lsb(u8g2, x, y, len, dir);
}

FrameBuffer::FrameBuffer(uint16_t width, uint16_t height, bool withInks) {
  memset(&info_, 0, sizeof info_);
  info_.tile_width = static_cast<uint8_t>(width / 8);
  info_.tile_height = static_cast<uint8_t>(height / 8);
  info_.pixel_width = width;
  info_.pixel_height = height;
  size_t pixels = static_cast<size_t>(width) * height;
  bits_ = static_cast<uint8_t*>(calloc(pixels / 8, 1));
  plane_ = withInks ? static_cast<uint8_t*>(calloc(pixels / 2, 1)) : nullptr;
  themePalette(theme, -1, palette_);
  u8g2_SetupDisplay(&u8g2, nothing, nothing, nothing, nothing);
  u8g2_GetU8x8(&u8g2)->display_info = &info_;
  u8g2_SetupBuffer(&u8g2, bits_, info_.tile_height, withInks ? hvlineWithInk : u8g2_ll_hvline_vertical_top_lsb, U8G2_R0);
  if (withInks) inkCanvas = this;
}

void FrameBuffer::paint(int x, int y, int len, bool down, bool onlyDark) {
  const int w = info_.pixel_width;
  for (int i = 0; i < len; i++) {
    int px = down ? x : x + i, py = down ? y + i : y;
    if (onlyDark && lit(px, py)) continue;
    uint8_t& pair = plane_[(static_cast<size_t>(py) * w + px) >> 1];
    pair = (px & 1) ? static_cast<uint8_t>((pair & 0x0F) | (currentInk << 4)) : static_cast<uint8_t>((pair & 0xF0) | currentInk);
  }
}

void FrameBuffer::clearInks(uint8_t ink) {
  if (plane_) memset(plane_, ink * 0x11, static_cast<size_t>(info_.pixel_width) * info_.pixel_height / 2);
}

void FrameBuffer::setPalette(const uint16_t colours[kInkCount]) { memcpy(palette_, colours, sizeof palette_); }

void canvasTheme(uint8_t t) { theme = t; }

void canvasUsePage(int page) {
  if (!inkCanvas) return;
  uint16_t colours[kInkCount];
  themePalette(theme, page, colours);
  inkCanvas->setPalette(colours);
}

void canvasInk(uint8_t ink) { currentInk = ink < kInkCount ? ink : static_cast<uint8_t>(INK_VALUE); }

void canvasFillInks(U8G2& u, uint8_t ink) {
  if (inkCanvas == &u) inkCanvas->clearInks(ink);
}

void canvasClear(U8G2& u) {
  u.clearBuffer();
  if (inkCanvas && inkCanvas == &u) inkCanvas->clearInks();
  currentInk = INK_VALUE;
}

// --- Снимок кадра ---

namespace {
struct HexOut {
  void (*emit)(const char*);
  char buf[66];
  int n;
  void byte(uint8_t b) {
    static const char kHex[] = "0123456789ABCDEF";
    buf[n++] = kHex[b >> 4];
    buf[n++] = kHex[b & 0x0F];
    if (n >= 64) flush();
  }
  void flush() {
    buf[n] = '\0';
    if (n) emit(buf);
    n = 0;
  }
};
void hexByte(uint8_t b, void* ctx) { static_cast<HexOut*>(ctx)->byte(b); }
}  // namespace

void canvasShot(U8G2& u, int width, int height, void (*emit)(const char* text)) {
  HexOut out{emit, {0}, 0};
  char head[32];
  if (inkCanvas && inkCanvas == &u) {
    snprintf(head, sizeof head, "SHOTC;%d;%d;", width, height);
    emit(head);
    for (int i = 0; i < kInkCount; i++) {
      out.byte(static_cast<uint8_t>(inkCanvas->palette()[i] >> 8));
      out.byte(static_cast<uint8_t>(inkCanvas->palette()[i] & 0xFF));
    }
    out.flush();
    emit(";");
    ShotEncoder enc(hexByte, &out);
    for (int y = 0; y < height; y++) {
      for (int x = 0; x < width; x++) enc.put(inkCanvas->lit(x, y) ? static_cast<uint8_t>(inkCanvas->inkAt(x, y) + 1) : 0);
    }
    enc.finish();
  } else {
    emit("SHOT;");
    const uint8_t* buf = u.getBufferPtr();
    size_t n = static_cast<size_t>(width) * height / 8;
    for (size_t i = 0; i < n; i++) out.byte(buf[i]);
  }
  out.flush();
}