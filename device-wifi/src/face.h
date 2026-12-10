#pragma once
#include "gfx.h"
#include "look.h"

// Анимация Dasai, которая идёт в покое по кругу, — «Обычные глазки» (держат взгляд и моргают).
// Программа записывает её на плату всегда; нет её в наборе — в покое экран пуст.
static const int kIdleEmotion = 9;

// Глазки. В покое по кругу идут «Обычные глазки»; время от времени и по касанию показывают эмоции
// (emotions.h), с ПК — выбранную. Что именно и как быстро — настройки LookConfig.
class Face {
 public:
  // Новые настройки действуют сразу: расписание случайных эмоций пересчитывается от now.
  void configure(const LookConfig& look, uint32_t now);
  // Случайная эмоция из записанных на плату.
  void poke(uint32_t now);
  // Следующая эмоция по списку после прошлой.
  void next(uint32_t now);
  // Действие касания из настроек: ACTION_RANDOM_DASAI, ACTION_NEXT, ACTION_RANDOM, ACTION_NONE или номер эмоции.
  void act(int8_t action, uint32_t now);
  // Показать эмоцию emotion с момента now; несуществующая — ничего не меняет.
  void play(int emotion, uint32_t now);
  const uint8_t* frame(uint32_t now);
  // Эмоция, начавшаяся после прошлого вызова (чтобы сыграть её звук), или -1.
  int takeStarted();
  // Какие эмоции выпадают сами (случайно и «следующая»): бит i — эмоция i. Выбранные в настройках
  // явно (при включении, на касание, в покое) играют всё равно.
  void setEnabled(uint64_t mask) { enabled_ = mask; }

 private:
  int pick();
  bool showable(int e) const;
  void scheduleNext(uint32_t now);

  LookConfig look_ = defaultLook();

  int8_t emotion_ = -1;  // идущая эмоция, -1 — покой
  int8_t last_ = -1;     // прошлая, чтобы не повторяться подряд
  int8_t started_ = -1;
  uint32_t emotionAt_ = 0;
  uint32_t idleAt_ = 0;  // с какого момента идут «Обычные глазки»
  uint32_t nextEmotionAt_ = 8000;
  uint64_t enabled_ = ~0ull;
};
