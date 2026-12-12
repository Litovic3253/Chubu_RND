#pragma once
#include "gfx.h"

// Эмоции глазок — анимации Dasai (dasai.h): эмоция N — анимация Dasai N. Своих, нарисованных кодом,
// больше нет. Для настроек, касаний и команды #EMO это просто эмоции; анимации, которой нет в
// записанном на плату наборе, нет и среди эмоций (emotionAvailable). Кадр зависит только от времени
// с начала эмоции, поэтому симулятор рисует их точно как плата.

extern const uint8_t kEmotionCount;  // все места Dasai, записанные на плату или нет
inline bool retiredEmotion(int id) { return id == 7 || id == 8; }
bool emotionAvailable(int emotion);
// Длительность эмоции в миллисекундах; для несуществующей — 0.
uint16_t emotionLength(int emotion);
// Кадр эмоции через t мс после её начала (0 <= t < emotionLength).
void drawEmotion(Gfx& d, int emotion, uint32_t t);
