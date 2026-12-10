#include "look.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static bool isUsablePin(long p) { return (p >= 0 && p <= 8) || p == 10 || p == 20 || p == 21; }

LookConfig defaultLook() { return LookConfig{100, 10, false, IDLE_RANDOM, ACTION_NONE, ACTION_RANDOM, ACTION_NEXT, LANG_EN, 10}; }

bool parseLook(const char* line, LookConfig& out, int emotionCount) {
  static const char kPrefix[] = "#LOOK;";
  if (strncmp(line, kPrefix, sizeof kPrefix - 1) != 0) return false;
  long v[9];
  v[8] = out.brightness >= 1 && out.brightness <= 10 ? out.brightness : 10;  // прежние программы присылают 8 полей
  if (!parseInts(line + sizeof kPrefix - 1, v, 9) && !parseInts(line + sizeof kPrefix - 1, v, 8)) return false;
  if (v[8] < 1 || v[8] > 10) return false;
  auto emotionOr = [emotionCount](long x, long lowest) { return x >= lowest && x < emotionCount; };
  if (v[0] < 50 || v[0] > 200 || v[1] < 0 || v[1] > 60 || (v[2] != 0 && v[2] != 1)) return false;
  if (!emotionOr(v[3], IDLE_RANDOM_DASAI) || !emotionOr(v[4], ACTION_NONE)) return false;
  if (!emotionOr(v[5], ACTION_RANDOM_DASAI) || !emotionOr(v[6], ACTION_RANDOM_DASAI) || (v[7] != LANG_EN && v[7] != LANG_RU)) return false;
  out = LookConfig{static_cast<uint8_t>(v[0]), static_cast<uint8_t>(v[1]), v[2] == 1, static_cast<int8_t>(v[3]),
                   static_cast<int8_t>(v[4]), static_cast<int8_t>(v[5]), static_cast<int8_t>(v[6]), static_cast<uint8_t>(v[7]),
                   static_cast<uint8_t>(v[8])};
  return true;
}

void formatLook(const LookConfig& c, char* buf, size_t n) {
  snprintf(buf, n, "%u;%u;%d;%d;%d;%d;%d;%u;%u", c.speed, c.pauseS, c.invert ? 1 : 0, c.idle, c.intro, c.touch, c.doubleTouch,
           c.lang, c.brightness);
}

uint32_t pauseMinMs(const LookConfig& c) { return c.pauseS * 1000u; }
uint32_t pauseMaxMs(const LookConfig& c) { return c.pauseS ? c.pauseS * 2000u : 1u; }

uint32_t animationTime(const LookConfig& c, uint32_t realMs) {
  return static_cast<uint32_t>(static_cast<uint64_t>(realMs) * c.speed / 100);
}

SoundConfig defaultSound() { return SoundConfig{SOUND_BUZZER, 10, kPinNone, kPinNone, kPinNone, true, true}; }

bool parseSound(const char* line, const DeviceConfig& board, SoundConfig& out) {
  static const char kPrefix[] = "#SOUND;";
  if (strncmp(line, kPrefix, sizeof kPrefix - 1) != 0) return false;
  long v[7];
  v[5] = 1;                // прежние версии программы присылают пять полей: звуки анимаций включены
  v[6] = out.on ? 1 : 0;   // и не знают «звук включён»: он остаётся прежним
  const char* p = line + sizeof kPrefix - 1;
  if (!parseInts(p, v, 7) && !parseInts(p, v, 6) && !parseInts(p, v, 5)) return false;
  if (v[0] < SOUND_NONE || v[0] > SOUND_I2S || v[1] < 1 || v[1] > 10 || (v[5] != 0 && v[5] != 1) || (v[6] != 0 && v[6] != 1)) return false;
  for (int i = 2; i < 5; i++) {
    if (v[i] != kPinNone && !isUsablePin(v[i])) return false;
  }
  if (v[0] == SOUND_I2S) {
    // Занятые платой пины: шина выбранного экрана, сенсор, пищалка.
    long taken[8];
    int n = 0;
    if (isOled(board.display)) {
      taken[n++] = board.sda;
      taken[n++] = board.scl;
    } else {
      const long spi[] = {board.sck, board.mosi, board.cs, board.dc, board.rst, board.bl};
      for (long p : spi) taken[n++] = p;
    }
    taken[n++] = board.touch;
    taken[n++] = board.buzzer;
    for (int i = 2; i < 5; i++) {
      if (v[i] == kPinNone) return false;
      for (int j = i + 1; j < 5; j++) {
        if (v[i] == v[j]) return false;
      }
      for (int k = 0; k < n; k++) {
        if (taken[k] != kPinNone && taken[k] == v[i]) return false;
      }
    }
  }
  out = SoundConfig{static_cast<uint8_t>(v[0]), static_cast<uint8_t>(v[1]), static_cast<int8_t>(v[2]),
                    static_cast<int8_t>(v[3]), static_cast<int8_t>(v[4]), v[5] == 1, v[6] == 1};
  return true;
}

void formatSound(const SoundConfig& s, char* buf, size_t n) {
  snprintf(buf, n, "%u;%u;%d;%d;%d;%d;%d", s.out, s.volume, s.lrck, s.bck, s.din, s.clips ? 1 : 0, s.on ? 1 : 0);
}

uint16_t buzzerDuty(uint8_t volume) {
  if (volume < 1 || volume > 10) volume = 10;
  return static_cast<uint16_t>(512u * volume * volume / 100);
}