#pragma once
#include <stddef.h>
#include <stdint.h>

#include "devconfig.h"

// Настройки, которые раньше были только в веб-настройщике The Mochi, — в формате этой прошивки.

// --- Анимации, вид и язык: "#LOOK;speed;pause;invert;idle;intro;touch;double;lang;brightness"
// (brightness можно не передавать — тогда остаётся прежняя) ---

// Что глазки делают в покое (idle): номер эмоции — показывают её по кругу, или:
// случайные эмоции время от времени / только моргают. IDLE_RANDOM_DASAI — то же, что IDLE_RANDOM:
// осталось с версии, где кроме Dasai были свои эмоции; принимается, чтобы сохранённые настройки не сбросились.
enum : int8_t { IDLE_RANDOM_DASAI = -3, IDLE_RANDOM = -2, IDLE_CALM = -1 };
// Что делают касание и двойное касание на глазках (touch, double) и что показать при включении (intro):
// номер эмоции, или:
// следующая / случайная / ничего; при включении — только номер или ничего. ACTION_RANDOM_DASAI — то же,
// что ACTION_RANDOM (см. выше).
enum : int8_t { ACTION_RANDOM_DASAI = -4, ACTION_NEXT = -3, ACTION_RANDOM = -2, ACTION_NONE = -1 };
enum : uint8_t { LANG_EN = 0, LANG_RU = 1 };

struct LookConfig {
  uint8_t speed;      // скорость анимаций, 50..200 %
  uint8_t pauseS;     // пауза между случайными эмоциями, 0..60 с
  bool invert;        // негатив — весь экран
  int8_t idle;
  int8_t intro;
  int8_t touch;
  int8_t doubleTouch;
  uint8_t lang;       // язык надписей на экране
  uint8_t brightness; // яркость экрана, 1..10
};
// Сколько байт занимала LookConfig до яркости — так она лежит в памяти платы после прошлых версий.
static const size_t kLookConfigV1Size = 8;

LookConfig defaultLook();
bool parseLook(const char* line, LookConfig& out, int emotionCount);
void formatLook(const LookConfig& c, char* buf, size_t n);
// Пауза до следующей случайной эмоции — случайно от pause до двух pause (в мс; max всегда > min).
uint32_t pauseMinMs(const LookConfig& c);
uint32_t pauseMaxMs(const LookConfig& c);
// Время анимации с учётом скорости: при 200% анимация идёт вдвое быстрее.
uint32_t animationTime(const LookConfig& c, uint32_t realMs);

// --- Звук: "#SOUND;out;volume;lrck;bck;din;clips;on" (clips можно не передавать — тогда 1,
// on — тогда остаётся прежний) ---

enum : uint8_t { SOUND_NONE = 0, SOUND_BUZZER = 1, SOUND_I2S = 2 };  // пищалка — на пине из #CFG2

struct SoundConfig {
  uint8_t out;
  uint8_t volume;           // 1..10
  int8_t lrck, bck, din;    // усилитель I2S (например MAX98357A)
  bool clips;               // звуки анимаций Dasai (WAV — только на I2S, мелодии — и на пищалке)
  bool on;                  // звук включён (меню на устройстве или программа)
};
// Сколько байт занимала SoundConfig до поля clips — так она лежит в памяти платы после прошлых версий.
static const size_t kSoundConfigV1Size = 5;
static const size_t kSoundConfigV2Size = 6;  // со звуками анимаций, без «звук включён»

SoundConfig defaultSound();
// Пины I2S проверяются, только если выбран I2S: обязательны, разные и не заняты экраном, сенсором и пищалкой.
bool parseSound(const char* line, const DeviceConfig& board, SoundConfig& out);
void formatSound(const SoundConfig& s, char* buf, size_t n);
// Скважность ШИМ пищалки (из 1024) для громкости: громкость на слух растёт примерно с квадратом.
uint16_t buzzerDuty(uint8_t volume);