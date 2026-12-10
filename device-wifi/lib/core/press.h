#pragma once
#include <stdint.h>

enum class PressEvent : uint8_t { None, Short, Double, Long, Triple };

// Short  — одно касание; приходит через полсекунды после отпускания, когда ясно,
//          что серия не продолжается.
// Double — два касания подряд; приходит так же, через полсекунды после второго.
// Triple — три касания подряд; приходит сразу при третьем отпускании.
// Long   — удержание 1,5 с; приходит один раз, пока палец ещё на сенсоре.
class PressDetector {
 public:
  // raw — «нажато» по сырому уровню входа. Вызывать на каждом проходе цикла.
  PressEvent update(bool raw, uint32_t nowMs);

 private:
  bool armed_ = false;  // после включения ждём, пока вход хоть раз будет отпущен
  bool lastRaw_ = false;
  bool stable_ = false;
  bool longFired_ = false;
  uint8_t taps_ = 0;    // касаний в текущей серии
  uint32_t changedAt_ = 0;
  uint32_t downAt_ = 0;
  uint32_t releasedAt_ = 0;
};
