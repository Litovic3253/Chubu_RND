#include "dasaipack.h"

#include <string.h>

uint32_t dasaiCrc32(const uint8_t* data, size_t n) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) {
    crc ^= data[i];
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

uint32_t DasaiPack::u32(uint32_t at) const {
  return data_[at] | (data_[at + 1] << 8) | (static_cast<uint32_t>(data_[at + 2]) << 16) | (static_cast<uint32_t>(data_[at + 3]) << 24);
}

bool DasaiPack::open(const uint8_t* data, size_t size) {
  close();
  clip_ = index_ = -1;
  if (!data || size < 16 || memcmp(data, "DSAI", 4) != 0 || data[4] != 2 || data[5] != kDasaiSlots) return false;
  data_ = data;
  uint32_t total = u32(8);
  uint8_t count = data[6], sounds = data[7];
  uint32_t head = 16u + count * 8u + sounds * 12u;
  bool ok = total >= head && total <= size && u32(12) == dasaiCrc32(data + 16, total - 16);
  int lastId = -1;
  for (int i = 0; ok && i < count; i++) {
    const uint8_t* e = data + 16 + i * 8;
    uint32_t at = u32(16 + i * 8 + 4);
    // номера по возрастанию, кадры есть, таблица длительностей и хотя бы байт данных — внутри набора,
    // звук — из таблицы и играет хотя бы раз
    ok = e[0] > lastId && e[0] < kDasaiSlots && e[1] > 0 && at >= head && at + e[1] * 2u < total &&
         (e[2] == 0xFF || (e[2] < sounds && e[3] > 0));
    lastId = e[0];
  }
  for (int i = 0; ok && i < sounds; i++) {
    uint32_t s = 16 + count * 8 + i * 12;
    uint32_t at = u32(s + 4), len = u32(s + 8);
    ok = (data[s] == DASAI_SOUND_PCM || data[s] == DASAI_SOUND_MELODY) && at >= head && len <= total && at <= total - len;
  }
  if (!ok) {
    data_ = nullptr;
    return false;
  }
  size_ = total;
  count_ = count;
  sounds_ = sounds;
  return true;
}

int DasaiPack::find(int id) const {
  for (int i = 0; i < count_; i++) {
    if (entry(i)[0] == id) return i;
  }
  return -1;
}

DasaiSound DasaiPack::sound(int id) const {
  DasaiSound none{DASAI_SOUND_NONE, 0, nullptr, 0};
  int idx = find(id);
  if (idx < 0 || entry(idx)[2] == 0xFF) return none;
  uint32_t s = 16 + count_ * 8 + entry(idx)[2] * 12;
  return DasaiSound{data_[s], entry(idx)[3], data_ + u32(s + 4), u32(s + 8)};
}

int DasaiPack::idAt(int idx) const { return idx >= 0 && idx < count_ ? entry(idx)[0] : -1; }

uint16_t DasaiPack::frameMs(int idx, int frame) const {
  uint32_t at = u32(16 + idx * 8 + 4) + frame * 2;
  return data_[at] | (data_[at + 1] << 8);
}

uint32_t DasaiPack::length(int id) const {
  int idx = find(id);
  if (idx < 0) return 0;
  uint32_t total = 0;
  for (int i = 0; i < entry(idx)[1]; i++) total += frameMs(idx, i);
  return total;
}

int DasaiPack::frameAt(int id, uint32_t t) const {
  int idx = find(id);
  if (idx < 0) return -1;
  int frames = entry(idx)[1];
  for (int i = 0; i < frames; i++) {
    uint16_t ms = frameMs(idx, i);
    if (t < ms) return i;
    t -= ms;
  }
  return frames - 1;
}

// Распаковать кадр с позиции next_ поверх buf_ (там прошлый кадр). Испорченные данные (выход за набор)
// не читаются за его пределами: кадр остаётся недорисованным, и только.
bool DasaiPack::unpack() {
  uint32_t pos = next_;
  if (pos >= size_) return false;
  bool delta = data_[pos++] == 0;
  int k = 0;  // байт в порядке столбцов: столбец k / 64, строка k % 64
  while (k < 1024) {
    if (pos >= size_) return false;
    uint8_t c = data_[pos++];
    int n;
    bool literal = false;
    uint8_t fill = 0;
    if (c < 0x40) {
      n = c + 1;
    } else if (c < 0x80) {
      if (pos >= size_) return false;
      n = c - 0x40 + 2;
      fill = data_[pos++];
    } else {
      n = c - 0x80 + 1;
      literal = true;
      if (pos + n > size_) return false;
    }
    for (int i = 0; i < n && k < 1024; i++, k++) {
      uint8_t v = literal ? data_[pos + i] : fill;
      uint8_t& out = buf_[(k & 63) * 16 + (k >> 6)];
      out = delta ? out ^ v : v;
    }
    if (literal) pos += n;
  }
  next_ = pos;
  return true;
}

const uint8_t* DasaiPack::frame(int id, int index) {
  int idx = find(id);
  if (idx < 0 || index < 0 || index >= entry(idx)[1]) return nullptr;
  if (idx != clip_ || index < index_) {
    memset(buf_, 0, sizeof buf_);
    clip_ = idx;
    index_ = -1;
    next_ = u32(16 + idx * 8 + 4) + entry(idx)[1] * 2;
  }
  while (index_ < index) {
    if (!unpack()) {
      clip_ = -1;  // при следующем вызове — снова с начала
      return nullptr;
    }
    index_++;
  }
  return buf_;
}
