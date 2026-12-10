#include "settings.h"

#include <Arduino.h>

#include "config.h"

static int8_t pin(Preferences& prefs, const char* key, int8_t fallback) {
  return prefs.isKey(key) ? prefs.getChar(key, fallback) : fallback;
}

DeviceConfig loadDeviceConfig(Preferences& prefs) {
  DeviceConfig c;
  c.sda = pin(prefs, "sda", DEFAULT_SDA);
  c.scl = pin(prefs, "scl", DEFAULT_SCL);
  c.touch = pin(prefs, "touch", kPinNone);
  c.touchActiveHigh = prefs.isKey("touchHi") ? prefs.getBool("touchHi", true) : true;
  c.buzzer = pin(prefs, "buzzer", kPinNone);
  if (prefs.isKey("disp")) {
    c.display = prefs.getUChar("disp", DISPLAY_SSD1306);
    c.rotation = prefs.getUChar("rot", 0);
  } else {
    // Прежняя прошивка: два флага вместо типа экрана и угла.
    c.display = prefs.isKey("sh1106") && prefs.getBool("sh1106", false) ? DISPLAY_SH1106 : DISPLAY_SSD1306;
    c.rotation = prefs.isKey("rot180") && prefs.getBool("rot180", false) ? 2 : 0;
  }
  c.sck = pin(prefs, "sck", kPinNone);
  c.mosi = pin(prefs, "mosi", kPinNone);
  c.cs = pin(prefs, "cs", kPinNone);
  c.dc = pin(prefs, "dc", kPinNone);
  c.rst = pin(prefs, "rst", kPinNone);
  c.bl = pin(prefs, "bl", kPinNone);
  c.color = prefs.isKey("color") ? prefs.getUChar("color", 0) : 0;

  // Память могла быть повреждена или записана будущей прошивкой: с настройками, которые не
  // проходят проверку, экран не запустить — возвращаемся к OLED на штатных ножках.
  c.led = pin(prefs, "ledPin", 1);
  char line[80] = "#CFG2;";
  formatConfig(c, line + 6, sizeof line - 6);
  DeviceConfig checked = c;
  if (!parseConfig(line, checked)) {
    c.led = kPinNone;
    formatConfig(c, line + 6, sizeof line - 6);
    if (parseConfig(line, checked)) return c;
    c.display = DISPLAY_SSD1306;
    c.rotation = 0;
    c.sda = DEFAULT_SDA;
    c.scl = DEFAULT_SCL;
    c.sck = c.mosi = c.cs = c.dc = c.rst = c.bl = c.touch = c.buzzer = kPinNone;
    c.color = 0;
  }
  return c;
}

void saveDeviceConfig(Preferences& prefs, const DeviceConfig& c) {
  prefs.putUChar("disp", c.display);
  prefs.putUChar("rot", c.rotation);
  prefs.putChar("sda", c.sda);
  prefs.putChar("scl", c.scl);
  prefs.putChar("sck", c.sck);
  prefs.putChar("mosi", c.mosi);
  prefs.putChar("cs", c.cs);
  prefs.putChar("dc", c.dc);
  prefs.putChar("rst", c.rst);
  prefs.putChar("bl", c.bl);
  prefs.putChar("ledPin", c.led);
  prefs.putChar("touch", c.touch);
  prefs.putBool("touchHi", c.touchActiveHigh);
  prefs.putChar("buzzer", c.buzzer);
  prefs.putUChar("color", c.color);
}

void printDeviceConfig(const char* tag, const DeviceConfig& c, bool legacy) {
  char buf[80];
  if (legacy) formatLegacyConfig(c, buf, sizeof buf); else formatConfig(c, buf, sizeof buf);
  Serial.printf("%s;%s\n", tag, buf);
}