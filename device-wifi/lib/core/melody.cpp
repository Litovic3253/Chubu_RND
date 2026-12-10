#include "melody.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const int kMaxDurationMs = 5000;

uint16_t noteFrequency(char letter, bool sharp, int octave) {
  static const int kSemitone[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
  letter = static_cast<char>(toupper(static_cast<unsigned char>(letter)));
  if (letter < 'A' || letter > 'G' || octave < 0 || octave > 8) return 0;
  int midi = (octave + 1) * 12 + kSemitone[letter - 'A'] + (sharp ? 1 : 0);
  return static_cast<uint16_t>(lroundf(440.0f * powf(2.0f, (midi - 69) / 12.0f)));
}

// Нота: "C4", "c#4", "D4S", "P", "R". false — не нота.
static bool parseNote(const char* s, size_t n, uint16_t& freq) {
  char letter = static_cast<char>(toupper(static_cast<unsigned char>(s[0])));
  if (n == 1 && (letter == 'P' || letter == 'R')) {
    freq = 0;
    return true;
  }
  size_t i = 1;
  bool sharp = false;
  if (i < n && s[i] == '#') {
    sharp = true;
    i++;
  }
  if (i >= n || !isdigit(static_cast<unsigned char>(s[i]))) return false;
  int octave = s[i++] - '0';
  if (i < n && (s[i] == 'S' || s[i] == 's') && !sharp) {
    sharp = true;
    i++;
  }
  if (i != n) return false;
  freq = noteFrequency(letter, sharp, octave);
  return freq != 0;
}

static bool parseMs(const char* s, size_t n, int min, uint16_t& out) {
  if (n == 0 || n > 5) return false;
  int v = 0;
  for (size_t i = 0; i < n; i++) {
    if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
    v = v * 10 + (s[i] - '0');
  }
  if (v < min || v > kMaxDurationMs) return false;
  out = static_cast<uint16_t>(v);
  return true;
}

static bool isSeparator(char c) { return c == ' ' || c == ',' || c == '\t' || c == '\n' || c == '\r'; }

int parseMelody(const char* text, Note* out, int max) {
  int count = 0;
  int field = 0;  // 0 — нота, 1 — длительность, 2 — пауза
  Note note{};
  for (const char* p = text; *p;) {
    while (*p && isSeparator(*p)) p++;
    if (!*p) break;
    const char* start = p;
    while (*p && !isSeparator(*p)) p++;
    size_t n = static_cast<size_t>(p - start);
    if (field == 0) {
      if (count >= max || !parseNote(start, n, note.freq)) return -1;
    } else if (field == 1) {
      if (!parseMs(start, n, 1, note.durMs)) return -1;
    } else {
      if (!parseMs(start, n, 0, note.restMs)) return -1;
      out[count++] = note;
    }
    field = (field + 1) % 3;
  }
  return field == 0 ? count : -1;
}

void MelodyPlayer::start(const Note* notes, int count, uint32_t nowMs) {
  notes_ = notes;
  count_ = count > 0 ? count : 0;
  startAt_ = nowMs;
}

uint16_t MelodyPlayer::update(uint32_t nowMs) {
  uint32_t t = nowMs - startAt_;
  for (int i = 0; i < count_; i++) {
    if (t < notes_[i].durMs) return notes_[i].freq;
    t -= notes_[i].durMs;
    if (t < notes_[i].restMs) return 0;
    t -= notes_[i].restMs;
  }
  count_ = 0;
  return 0;
}