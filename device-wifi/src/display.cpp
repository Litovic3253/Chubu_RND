#include "display.h"

#include <Adafruit_GC9A01A.h>
#include <Adafruit_ST7735.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>

#include "config.h"
#include "framebuffer.h"

void beginRoundDisplay(Adafruit_GC9A01A& panel, uint32_t hz, uint8_t rotation, bool hasReset);

static U8G2* canvas = nullptr;
static ScreenGeometry geo{};
static Adafruit_SPITFT* tft = nullptr;  // nullptr — OLED: кадр уходит на экран средствами U8g2
static FrameBuffer* frame = nullptr;    // холст цветного экрана
static uint32_t shownHash[40];          // что сейчас на цветном экране: свёртка каждого ряда из 8 строк
static int8_t backlight = kPinNone;     // вывод подсветки цветного экрана
static const uint8_t kBacklightChannel = 3;  // LEDC: канал 2 занят пищалкой

// Wire запускает сам U8g2; отдельно Wire.begin() не вызывать — повторный запуск вешает обмен.
static U8G2* beginOled(const DeviceConfig& c) {
  const u8g2_cb_t* rotation = c.rotation == 2 ? U8G2_R2 : U8G2_R0;
  U8G2* panel;
  if (c.display == DISPLAY_SH1106) {
    panel = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(rotation, U8X8_PIN_NONE, c.scl, c.sda);
  } else {
    panel = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(rotation, U8X8_PIN_NONE, c.scl, c.sda);
  }
  panel->setI2CAddress(OLED_ADDR << 1);
  panel->setBusClock(400000);
  panel->begin();
  return panel;
}

static void beginTft(const DeviceConfig& c) {
  if (c.bl != kPinNone) {
    // Подсветка — ШИМ: яркость задаётся displayBrightness(); включаем после очистки экрана.
    backlight = c.bl;
    ledcSetup(kBacklightChannel, 5000, 8);
    ledcAttachPin(c.bl, kBacklightChannel);
    ledcWrite(kBacklightChannel, 0);
  }
  SPI.begin(c.sck, -1, c.mosi, -1);
  if (c.display == DISPLAY_ST7735) {
    Adafruit_ST7735* panel = new Adafruit_ST7735(&SPI, c.cs, c.dc, c.rst);
    panel->initR(INITR_BLACKTAB);
    tft = panel;
  } else if (c.display == DISPLAY_ST7789) {
    Adafruit_ST7789* panel = new Adafruit_ST7789(&SPI, c.cs, c.dc, c.rst);
    // Модули без вывода CS работают только в режиме SPI 3.
    panel->init(240, 320, c.cs == kPinNone ? SPI_MODE3 : SPI_MODE0);
    tft = panel;
  } else {
    Adafruit_GC9A01A* panel = new Adafruit_GC9A01A(&SPI, c.dc, c.cs, c.rst);
    beginRoundDisplay(*panel, TFT_SPI_HZ, c.rotation, c.rst != kPinNone);
    tft = panel;
    return;
  }
  tft->setSPISpeed(TFT_SPI_HZ);
  tft->setRotation(c.rotation);
  tft->fillScreen(0x0000);
}

Screen displayBegin(const DeviceConfig& c) {
  geo = screenGeometry(c.display, c.rotation);
  if (isOled(c.display)) {
    canvas = beginOled(c);
  } else {
    beginTft(c);
    canvasTheme(c.color);
    frame = new FrameBuffer(geo.width, geo.height, true);
    canvas = frame;
    memset(shownHash, 0, sizeof shownHash);  // свёртка ряда никогда не равна нулю: первый кадр уйдёт целиком
  }
  return Screen{canvas, geo};
}

// Свёртка ряда из 8 строк: точки, их краски, палитра и негатив. Изменилось любое — ряд рисуется заново.
static uint32_t rowHash(int row, bool invert) {
  uint32_t h = 2166136261u;
  auto mix = [&h](const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  };
  const int w = geo.width;
  mix(frame->getBufferPtr() + row * w, w);
  mix(frame->inkRow(row * 8), static_cast<size_t>(w) / 2 * 8);
  mix(reinterpret_cast<const uint8_t*>(frame->palette()), sizeof(uint16_t) * kInkCount);
  uint8_t inv = invert ? 1 : 0;
  mix(&inv, 1);
  return h ? h : 1;
}

// На цветной экран уходят только изменившиеся ряды холста (ряд — 8 строк): кадр 240x320 целиком
// по SPI занимает десятки миллисекунд, а между кадрами обычно меняется малая часть.
static void pushTft(bool invert) {
  static uint16_t line[320];
  static uint32_t hash[40];
  const uint16_t* colours = frame->palette();
  const int w = geo.width, rows = geo.height / 8;
  for (int r = 0; r < rows; r++) hash[r] = rowHash(r, invert);
  const uint16_t flip = invert ? 0xFFFF : 0x0000;  // негатив: каждый цвет наоборот
  tft->startWrite();
  for (int r = 0; r < rows;) {
    if (hash[r] == shownHash[r]) {
      r++;
      continue;
    }
    int first = r;
    while (r < rows && hash[r] != shownHash[r]) r++;
    tft->setAddrWindow(0, first * 8, w, (r - first) * 8);
    for (int y = first * 8; y < r * 8; y++) {
      for (int x = 0; x < w; x++) line[x] = (frame->lit(x, y) ? colours[frame->inkAt(x, y)] : 0x0000) ^ flip;
      tft->writePixels(line, w);
    }
    for (int row = first; row < r; row++) shownHash[row] = hash[row];
  }
  tft->endWrite();
}
void displayFlush(bool invert) {
  if (tft) {
    pushTft(invert);
    return;
  }
  if (invert) {  // OLED: точки наоборот прямо в буфере — следующий кадр всё равно рисуется с чистого
    uint8_t* buf = canvas->getBufferPtr();
    size_t n = static_cast<size_t>(canvas->getBufferTileWidth()) * canvas->getBufferTileHeight() * 8;
    for (size_t i = 0; i < n; i++) buf[i] = ~buf[i];
  }
  canvas->sendBuffer();
}

void displayBrightness(uint8_t level) { displayGlow(level, 1000); }

void displayGlow(uint8_t level, int per1000) {
  if (level < 1) level = 1;
  if (level > 10) level = 10;
  if (per1000 < 0) per1000 = 0;
  if (per1000 > 1000) per1000 = 1000;
  if (tft) {
    uint32_t duty = 255u * level * level / 100 + (level == 1 ? 6 : 0);
    if (backlight != kPinNone) ledcWrite(kBacklightChannel, duty * per1000 / 1000);
    return;
  }
  uint32_t contrast = 3 + (level - 1) * 252u / 9;
  if (canvas) canvas->setContrast(static_cast<uint8_t>(contrast * per1000 / 1000));
}
