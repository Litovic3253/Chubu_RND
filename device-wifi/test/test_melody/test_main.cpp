#include <unity.h>
#include <string.h>
#include "melody.h"

void setUp() {}
void tearDown() {}

static Note notes[kMaxNotes];

void test_note_frequencies_follow_equal_temperament() {
  TEST_ASSERT_EQUAL_UINT16(440, noteFrequency('A', false, 4));
  TEST_ASSERT_EQUAL_UINT16(262, noteFrequency('C', false, 4));
  TEST_ASSERT_EQUAL_UINT16(277, noteFrequency('C', true, 4));
  TEST_ASSERT_EQUAL_UINT16(880, noteFrequency('A', false, 5));
  TEST_ASSERT_EQUAL_UINT16(3136, noteFrequency('G', false, 7));
  TEST_ASSERT_EQUAL_UINT16(0, noteFrequency('H', false, 4));
  TEST_ASSERT_EQUAL_UINT16(0, noteFrequency('C', false, 9));
}

void test_parses_note_duration_rest_triplets() {
  int n = parseMelody("C4 100 20 D4S 150 0 A5 80 30", notes, kMaxNotes);
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_EQUAL_UINT16(262, notes[0].freq);
  TEST_ASSERT_EQUAL_UINT16(100, notes[0].durMs);
  TEST_ASSERT_EQUAL_UINT16(20, notes[0].restMs);
  TEST_ASSERT_EQUAL_UINT16(311, notes[1].freq);  // ре-диез: S после октавы
  TEST_ASSERT_EQUAL_UINT16(0, notes[1].restMs);
  TEST_ASSERT_EQUAL_UINT16(880, notes[2].freq);
}

void test_accepts_other_spellings() {
  TEST_ASSERT_EQUAL_INT(4, parseMelody("d#4 100 20, c4 50 0\n e5 10 10\tP 200 0", notes, kMaxNotes));
  TEST_ASSERT_EQUAL_UINT16(311, notes[0].freq);  // диез решёткой перед октавой, строчные буквы
  TEST_ASSERT_EQUAL_UINT16(659, notes[2].freq);
  TEST_ASSERT_EQUAL_UINT16(0, notes[3].freq);    // P — пауза
  TEST_ASSERT_EQUAL_UINT16(200, notes[3].durMs);
  TEST_ASSERT_EQUAL_INT(1, parseMelody("R 300 0", notes, kMaxNotes));
  TEST_ASSERT_EQUAL_UINT16(0, notes[0].freq);
}

void test_empty_melody_is_silence_not_an_error() {
  TEST_ASSERT_EQUAL_INT(0, parseMelody("", notes, kMaxNotes));
  TEST_ASSERT_EQUAL_INT(0, parseMelody("   ", notes, kMaxNotes));
}

void test_rejects_broken_melodies() {
  TEST_ASSERT_EQUAL_INT(-1, parseMelody("C4 100", notes, kMaxNotes));        // нет паузы
  TEST_ASSERT_EQUAL_INT(-1, parseMelody("H4 100 20", notes, kMaxNotes));     // нет такой ноты
  TEST_ASSERT_EQUAL_INT(-1, parseMelody("C 100 20", notes, kMaxNotes));      // нет октавы
  TEST_ASSERT_EQUAL_INT(-1, parseMelody("C4 abc 20", notes, kMaxNotes));
  TEST_ASSERT_EQUAL_INT(-1, parseMelody("C4 0 20", notes, kMaxNotes));       // нулевая длительность
  TEST_ASSERT_EQUAL_INT(-1, parseMelody("C4 9000 20", notes, kMaxNotes));    // дольше 5 с
  TEST_ASSERT_EQUAL_INT(-1, parseMelody("C4 100 -5", notes, kMaxNotes));
}

void test_too_long_melody_is_rejected() {
  char text[kMaxNotes * 12 + 32] = "";
  for (int i = 0; i <= kMaxNotes; i++) strcat(text, "C4 10 10 ");
  TEST_ASSERT_EQUAL_INT(-1, parseMelody(text, notes, kMaxNotes));
}

void test_player_plays_notes_and_rests_in_time() {
  int n = parseMelody("A4 100 50 C5 200 0", notes, kMaxNotes);
  MelodyPlayer p;
  TEST_ASSERT_FALSE(p.playing());
  p.start(notes, n, 1000);
  TEST_ASSERT_TRUE(p.playing());
  TEST_ASSERT_EQUAL_UINT16(440, p.update(1000));
  TEST_ASSERT_EQUAL_UINT16(440, p.update(1099));
  TEST_ASSERT_EQUAL_UINT16(0, p.update(1100));    // пауза после ноты
  TEST_ASSERT_EQUAL_UINT16(0, p.update(1149));
  TEST_ASSERT_EQUAL_UINT16(523, p.update(1150));
  TEST_ASSERT_EQUAL_UINT16(523, p.update(1349));
  TEST_ASSERT_EQUAL_UINT16(0, p.update(1350));
  TEST_ASSERT_FALSE(p.playing());
}

void test_player_catches_up_after_a_slow_loop() {
  int n = parseMelody("A4 10 10 B4 10 10 C5 100 0", notes, kMaxNotes);
  MelodyPlayer p;
  p.start(notes, n, 0);
  TEST_ASSERT_EQUAL_UINT16(523, p.update(45));  // две первые ноты пролетели, пока цикл был занят
}

void test_player_stops_and_handles_empty_melody() {
  MelodyPlayer p;
  p.start(notes, 0, 0);
  TEST_ASSERT_FALSE(p.playing());
  TEST_ASSERT_EQUAL_UINT16(0, p.update(10));
  int n = parseMelody("A4 1000 0", notes, kMaxNotes);
  p.start(notes, n, 0);
  p.stop();
  TEST_ASSERT_FALSE(p.playing());
  TEST_ASSERT_EQUAL_UINT16(0, p.update(10));
}

void test_player_survives_millis_wraparound() {
  int n = parseMelody("A4 100 0", notes, kMaxNotes);
  MelodyPlayer p;
  p.start(notes, n, 0xFFFFFFF0u);
  TEST_ASSERT_EQUAL_UINT16(440, p.update(0x00000010u));
  TEST_ASSERT_EQUAL_UINT16(0, p.update(0x00000060u));
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_note_frequencies_follow_equal_temperament);
  RUN_TEST(test_parses_note_duration_rest_triplets);
  RUN_TEST(test_accepts_other_spellings);
  RUN_TEST(test_empty_melody_is_silence_not_an_error);
  RUN_TEST(test_rejects_broken_melodies);
  RUN_TEST(test_too_long_melody_is_rejected);
  RUN_TEST(test_player_plays_notes_and_rests_in_time);
  RUN_TEST(test_player_catches_up_after_a_slow_loop);
  RUN_TEST(test_player_stops_and_handles_empty_melody);
  RUN_TEST(test_player_survives_millis_wraparound);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
