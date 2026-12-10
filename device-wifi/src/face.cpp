#include "face.h"

#include <Arduino.h>

#include "emotions.h"
#include "dasai.h"


// Эмоции, которые выпадают случайно и по порядку: записанные на плату и не выключенные в меню
// устройства, кроме «Обычных глазок» (это покой).
bool Face::showable(int e) const {
  return e >= 0 && e < kEmotionCount && e != kIdleEmotion && emotionAvailable(e) && ((enabled_ >> e) & 1);
}

// Случайная эмоция, кроме прошлой (если на плате только она — она же; если нет ни одной — -1).
int Face::pick() {
  int choices = 0;
  for (int e = 0; e < kEmotionCount; e++) choices += showable(e) && e != last_;
  if (choices == 0) return showable(last_) ? last_ : -1;
  int k = static_cast<int>(random(0, choices));
  for (int e = 0; e < kEmotionCount; e++) {
    if (showable(e) && e != last_ && k-- == 0) return e;
  }
  return -1;
}

void Face::poke(uint32_t now) { play(pick(), now); }

// Следующая из тех, что есть на плате.
void Face::next(uint32_t now) {
  for (int step = 1; step <= kEmotionCount; step++) {
    int e = (last_ + step) % kEmotionCount;
    if (showable(e)) {
      play(e, now);
      return;
    }
  }
}

void Face::act(int8_t action, uint32_t now) {
  if (action == ACTION_NEXT) next(now);
  else if (action == ACTION_RANDOM || action == ACTION_RANDOM_DASAI) poke(now);
  else play(action, now);  // ACTION_NONE и несуществующие play() пропускает
}

// Когда сама начнётся следующая эмоция: в покое со случайными эмоциями — через паузу из настроек,
// с выбранной эмоцией — она же снова через ту же паузу, в покое без эмоций — никогда.
void Face::scheduleNext(uint32_t now) {
  nextEmotionAt_ = look_.idle == IDLE_CALM ? 0xFFFFFFFFu : now + random(pauseMinMs(look_), pauseMaxMs(look_));
}

void Face::configure(const LookConfig& look, uint32_t now) {
  look_ = look;
  scheduleNext(now);
}

void Face::play(int emotion, uint32_t now) {
  if (emotion < 0 || emotion >= kEmotionCount || !emotionAvailable(emotion)) return;
  emotion_ = static_cast<int8_t>(emotion);
  last_ = emotion_;
  started_ = emotion_;
  emotionAt_ = now;
}

int Face::takeStarted() {
  int e = started_;
  started_ = -1;
  return e;
}

const uint8_t* Face::frame(uint32_t now) {
  if (emotion_ >= 0) {
    uint32_t t = animationTime(look_, now - emotionAt_);
    if (t < emotionLength(emotion_)) {
      return dasaiFrame(emotion_, t);
    }
    // Эмоция кончилась: снова «Обычные глазки» с начала, следующая эмоция — не сразу.
    emotion_ = -1;
    idleAt_ = now;
    scheduleNext(now);
  }
  if (now >= nextEmotionAt_) {
    play(look_.idle >= 0 ? look_.idle : pick(), now);
    if (emotion_ >= 0) {
      return dasaiFrame(emotion_, 0);
    }
    scheduleNext(now);  // эмоции нет на плате (не записана в набор Dasai) — остаются «Обычные глазки»
  }
  uint32_t length = emotionLength(kIdleEmotion);
  return length ? dasaiFrame(kIdleEmotion, animationTime(look_, now - idleAt_) % length) : nullptr;
}
