#pragma once
#include <stddef.h>
#include <stdint.h>

// Сжатие цветного кадра для команды #SHOT: точки идут строками слева направо сверху вниз,
// значение точки — 0 (не светится) или номер краски + 1 (1..15). Подряд идущие одинаковые
// значения сворачиваются в серию:
//   байт VN — значение V, длина серии N (1..15);
//   байт V0 и за ним байт L — значение V, длина серии L + 16 (16..271).
class ShotEncoder {
 public:
  ShotEncoder(void (*emit)(uint8_t byte, void* ctx), void* ctx) : emit_(emit), ctx_(ctx) {}
  void put(uint8_t value);
  void finish();

 private:
  void flush();
  void (*emit_)(uint8_t, void*);
  void* ctx_;
  uint8_t value_ = 0;
  uint16_t run_ = 0;
};