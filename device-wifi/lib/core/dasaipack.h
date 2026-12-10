#pragma once
#include <stddef.h>
#include <stdint.h>

// Набор анимаций Dasai — отдельно от прошивки, в разделе флеша "spiffs" (0x290000, 1,4 МБ). Программа
// собирает его из отмеченных пользователем анимаций и пишет туда; прошивка только читает.
//
// Формат (все числа little-endian):
//   0  "DSAI"
//   4  u8  версия = 2
//   5  u8  мест в каталоге (kDasaiSlots) — номер анимации меньше него
//   6  u8  анимаций в наборе
//   7  u8  звуков в наборе
//   8  u32 размер набора целиком
//   12 u32 CRC-32 (как zlib) байтов с 16 до конца набора
//   16 по 8 байт на анимацию, по возрастанию номера: u8 номер, u8 кадров, u8 звук (номер в таблице
//      звуков, 0xFF — без звука), u8 сколько раз звук играет подряд, u32 где начинается (от начала
//      набора). Там: u16 длительность каждого кадра в мс (при скорости 100%), за ними кадры.
//   дальше по 12 байт на звук: u8 вид (1 — PCM 8 кГц, 8 бит без знака, моно; 2 — мелодия «нота
//      длительность пауза» текстом, melody.h), 3 байта 0, u32 где начинается, u32 длина в байтах.
//      Один звук может принадлежать нескольким анимациям.
//   Кадр 128x64: байт 0 — XOR с прошлым кадром, 1 — как есть; дальше 1024 байта в порядке столбцов
//   (16 столбцов по 8 точек, в каждом 64 строки сверху вниз), свёрнутые в серии:
//     0x00..0x3F — (c + 1) нулевых байт; 0x40..0x7F — следующий байт (c - 0x40 + 2) раз;
//     0x80..0xFF — (c - 0x80 + 1) байт как есть.
// Делает набор tools/dasai/make_dasai.py (каталог со всеми) и app/src/core/dasaipack.ts (выбранные).

// Мест в каталоге: номер анимации Dasai — 0..kDasaiSlots-1, он же номер эмоции.
static const uint8_t kDasaiSlots = 64;

uint32_t dasaiCrc32(const uint8_t* data, size_t n);

enum : uint8_t { DASAI_SOUND_NONE = 0, DASAI_SOUND_PCM = 1, DASAI_SOUND_MELODY = 2 };
static const uint32_t kDasaiPcmRate = 8000;

struct DasaiSound {
  uint8_t kind;          // DASAI_SOUND_*
  uint8_t repeats;       // сколько раз подряд
  const uint8_t* data;   // PCM или текст мелодии (без нуля в конце)
  uint32_t size;
};

class DasaiPack {
 public:
  // Проверяет набор целиком (заголовок, CRC, границы); негодный — набор пуст. Данные не копируются.
  bool open(const uint8_t* data, size_t size);
  void close() { data_ = nullptr; count_ = 0; sounds_ = 0; }
  uint8_t count() const { return count_; }
  // Есть ли анимация с этим номером.
  bool has(int id) const { return find(id) >= 0; }
  // Номер idx-й анимации набора (0..count-1).
  int idAt(int idx) const;
  // Длительность анимации в мс при скорости 100%; нет такой — 0.
  uint32_t length(int id) const;
  // Номер кадра через t мс после начала; последний, если t дальше конца; нет анимации — -1.
  int frameAt(int id, uint32_t t) const;
  // Звук анимации; нет анимации или звука — kind = DASAI_SOUND_NONE.
  DasaiSound sound(int id) const;
  // Распакованный кадр (1024 байта, строки по 16 байт, старший бит — левая точка) или nullptr.
  // Кадры сжаты относительно прошлого: следующий кадр — один шаг, назад — с начала анимации.
  const uint8_t* frame(int id, int index);

 private:
  int find(int id) const;
  const uint8_t* entry(int idx) const { return data_ + 16 + idx * 8; }
  uint32_t u32(uint32_t at) const;
  uint16_t frameMs(int idx, int frame) const;
  bool unpack();

  const uint8_t* data_ = nullptr;
  uint32_t size_ = 0;
  uint8_t count_ = 0;
  uint8_t sounds_ = 0;
  uint8_t buf_[1024];
  int clip_ = -1;   // чей кадр в buf_ (индекс в наборе)
  int index_ = -1;  // какой
  uint32_t next_ = 0;
};
