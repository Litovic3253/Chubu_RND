#include "devconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char kLegacyPrefix[] = "#CFG;";
static const char kPrefix[] = "#CFG2;";
static const int kLegacyFields = 7;
static const int kFields = 14;

static bool isUsablePin(long p) { return (p >= 0 && p <= 8) || p == 10 || p == 20 || p == 21; }
static bool isPinOrNone(long p) { return p == kPinNone || isUsablePin(p); }
static bool isFlag(long v) { return v == 0 || v == 1; }

// Разбирает count целых через ';' до конца строки.
static bool parseInts(const char* p, long* v, int count) {
  for (int i = 0; i < count; i++) {
    char* end;
    v[i] = strtol(p, &end, 10);
    if (end == p) return false;
    if (i == count - 1 ? *end != '\0' : *end != ';') return false;
    p = end + 1;
  }
  return true;
}

// Все занятые пины из списка разные.
static bool distinct(const long* pins, int count) {
  for (int i = 0; i < count; i++) {
    for (int j = i + 1; j < count; j++) {
      if (pins[i] != kPinNone && pins[i] == pins[j]) return false;
    }
  }
  return true;
}

static bool valid(const DeviceConfig& c) {
  if (!rotationAllowed(c.display, c.rotation) || c.color >= kColorCount) return false;
  const long all[] = {c.sda, c.scl, c.sck, c.mosi, c.cs, c.dc, c.rst, c.bl, c.touch, c.buzzer, c.led};
  for (long p : all) {
    if (!isPinOrNone(p)) return false;
  }
  if (isOled(c.display)) {
    if (c.sda == kPinNone || c.scl == kPinNone) return false;
    const long used[] = {c.sda, c.scl, c.touch, c.buzzer, c.led};
    return distinct(used, 5);
  }
  if (c.sck == kPinNone || c.mosi == kPinNone || c.dc == kPinNone) return false;
  const long used[] = {c.sck, c.mosi, c.cs, c.dc, c.rst, c.bl, c.touch, c.buzzer, c.led};
  return distinct(used, 9);
}

bool parseConfig(const char* line, DeviceConfig& out) {
  DeviceConfig c = out;
  long v[kFields + 1];
  if (strncmp(line, kPrefix, sizeof(kPrefix) - 1) == 0) {
    if (parseInts(line + sizeof(kPrefix) - 1, v, kFields + 1)) {
      if (!isPinOrNone(v[14])) return false;
      c.led = static_cast<int8_t>(v[14]);
    } else if (!parseInts(line + sizeof(kPrefix) - 1, v, kFields)) return false;
    if (v[0] < 0 || v[0] >= kDisplayKindCount || v[1] < 0 || v[1] > 3 || !isFlag(v[11]) || v[13] < 0 || v[13] >= kColorCount) return false;
    for (int i = 2; i <= 10; i++) {
      if (v[i] < -1 || v[i] > 127) return false;  // дальше значения уходят в int8_t
    }
    if (v[12] < -1 || v[12] > 127) return false;
    c.display = static_cast<uint8_t>(v[0]);
    c.rotation = static_cast<uint8_t>(v[1]);
    c.sda = static_cast<int8_t>(v[2]);
    c.scl = static_cast<int8_t>(v[3]);
    c.sck = static_cast<int8_t>(v[4]);
    c.mosi = static_cast<int8_t>(v[5]);
    c.cs = static_cast<int8_t>(v[6]);
    c.dc = static_cast<int8_t>(v[7]);
    c.rst = static_cast<int8_t>(v[8]);
    c.bl = static_cast<int8_t>(v[9]);
    c.touch = static_cast<int8_t>(v[10]);
    c.touchActiveHigh = v[11] == 1;
    c.buzzer = static_cast<int8_t>(v[12]);
    c.color = static_cast<uint8_t>(v[13]);
  } else if (strncmp(line, kLegacyPrefix, sizeof(kLegacyPrefix) - 1) == 0) {
    if (!parseInts(line + sizeof(kLegacyPrefix) - 1, v, kLegacyFields)) return false;
    if (!isFlag(v[3]) || !isFlag(v[5]) || !isFlag(v[6])) return false;
    if (!isUsablePin(v[0]) || !isUsablePin(v[1]) || !isPinOrNone(v[2]) || !isPinOrNone(v[4])) return false;
    c.sda = static_cast<int8_t>(v[0]);
    c.scl = static_cast<int8_t>(v[1]);
    c.touch = static_cast<int8_t>(v[2]);
    c.touchActiveHigh = v[3] == 1;
    c.buzzer = static_cast<int8_t>(v[4]);
    c.rotation = v[5] ? 2 : 0;
    c.display = v[6] ? DISPLAY_SH1106 : DISPLAY_SSD1306;
    // Пины SPI и цвет остались от прежних настроек; мусор в них не должен мешать OLED.
    const long spi[] = {c.sck, c.mosi, c.cs, c.dc, c.rst, c.bl};
    for (long p : spi) {
      if (!isPinOrNone(p)) c.sck = c.mosi = c.cs = c.dc = c.rst = c.bl = kPinNone;
    }
    if (c.color >= kColorCount) c.color = 0;
  } else {
    return false;
  }
  if (!valid(c)) return false;
  out = c;
  return true;
}

void formatConfig(const DeviceConfig& c, char* buf, size_t n) {
  snprintf(buf, n, "%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d", c.display, c.rotation, c.sda, c.scl, c.sck, c.mosi,
           c.cs, c.dc, c.rst, c.bl, c.touch, c.touchActiveHigh ? 1 : 0, c.buzzer, c.color, c.led);
}

void formatLegacyConfig(const DeviceConfig& c, char* buf, size_t n) {
  snprintf(buf, n, "%d;%d;%d;%d;%d;%d;%d", c.sda, c.scl, c.touch, c.touchActiveHigh ? 1 : 0, c.buzzer,
           c.rotation == 2 ? 1 : 0, c.display == DISPLAY_SH1106 ? 1 : 0);
}