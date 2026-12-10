#pragma once
#include <stdint.h>

// Мелодии для пищалки: строка «нота длительность пауза», например "C4 100 20 D4S 150 0".
// Нота — буква A..G, октава 0..8 и диез: "D4S" или "D#4"; "P" или "R" — пауза. Длительность и
// пауза — миллисекунды. Разделители — пробелы, запятые, переводы строки.

struct Note {
  uint16_t freq;    // Гц, 0 — тишина
  uint16_t durMs;
  uint16_t restMs;  // тишина после ноты
};

const int kMaxNotes = 64;

// Частота ноты (ля первой октавы — 440 Гц), 0 — нет такой ноты.
uint16_t noteFrequency(char letter, bool sharp, int octave);
// Разбирает мелодию в out. Возвращает число нот (0 — пустая строка, это тишина) или -1, если
// строка испорчена или нот больше max.
int parseMelody(const char* text, Note* out, int max);

// Играет мелодию по времени, не задерживая цикл: update() говорит, какую частоту звучать сейчас.
// Ноты не копируются — массив должен жить, пока мелодия играет.
class MelodyPlayer {
 public:
  void start(const Note* notes, int count, uint32_t nowMs);
  void stop() { count_ = 0; }
  bool playing() const { return count_ > 0; }
  // Частота в момент now; 0 — пауза или мелодия кончилась.
  uint16_t update(uint32_t nowMs);

 private:
  const Note* notes_ = nullptr;
  int count_ = 0;
  uint32_t startAt_ = 0;
};