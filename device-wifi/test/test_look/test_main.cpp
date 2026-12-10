#include <unity.h>
#include <string.h>
#include "look.h"

void setUp() {}
void tearDown() {}

static const int kEmotions = 50;

// --- #LOOK: анимации и язык ---
// speed%;pauseS;invert;idle;intro;touch;double;lang

void test_defaults_keep_todays_behaviour() {
  LookConfig c = defaultLook();
  TEST_ASSERT_EQUAL_UINT8(100, c.speed);
  TEST_ASSERT_EQUAL_UINT8(10, c.pauseS);  // как было: следующая эмоция через 10..20 с
  TEST_ASSERT_FALSE(c.invert);
  TEST_ASSERT_EQUAL_INT8(IDLE_RANDOM, c.idle);
  TEST_ASSERT_EQUAL_INT8(ACTION_NONE, c.intro);
  TEST_ASSERT_EQUAL_INT8(ACTION_RANDOM, c.touch);
  TEST_ASSERT_EQUAL_INT8(ACTION_NEXT, c.doubleTouch);
  TEST_ASSERT_EQUAL_UINT8(LANG_EN, c.lang);
}

void test_parses_look_line() {
  LookConfig c = defaultLook();
  TEST_ASSERT_TRUE(parseLook("#LOOK;150;20;1;-1;3;-3;12;1", c, kEmotions));
  TEST_ASSERT_EQUAL_UINT8(150, c.speed);
  TEST_ASSERT_EQUAL_UINT8(20, c.pauseS);
  TEST_ASSERT_TRUE(c.invert);
  TEST_ASSERT_EQUAL_INT8(IDLE_CALM, c.idle);
  TEST_ASSERT_EQUAL_INT8(3, c.intro);
  TEST_ASSERT_EQUAL_INT8(ACTION_NEXT, c.touch);
  TEST_ASSERT_EQUAL_INT8(12, c.doubleTouch);
  TEST_ASSERT_EQUAL_UINT8(LANG_RU, c.lang);
}

void test_rejects_bad_look_and_keeps_previous() {
  LookConfig c = defaultLook();
  c.speed = 120;
  const char* bad[] = {
      "#LOOK;40;20;1;-1;3;-3;12;1",   // скорость меньше 50%
      "#LOOK;210;20;1;-1;3;-3;12;1",  // больше 200%
      "#LOOK;100;61;1;-1;3;-3;12;1",  // пауза больше минуты
      "#LOOK;100;5;2;-1;3;-3;12;1",   // инверсия не 0/1
      "#LOOK;100;5;0;50;3;-3;12;1",   // нет такой эмоции
      "#LOOK;100;5;0;-4;3;-3;12;1",   // такого режима покоя нет
      "#LOOK;100;5;0;-1;-2;-3;12;1",  // при включении — только эмоция или ничего
      "#LOOK;100;5;0;-1;-4;-3;12;1",
      "#LOOK;100;5;0;-1;3;-5;12;1",   // такого действия касания нет
      "#LOOK;100;5;0;-1;3;-3;-5;1",
      "#LOOK;100;5;0;-1;3;-3;12;2",   // нет такого языка
      "#LOOK;100;5;0;-1;3;-3;12",     // полей мало
      "#LOOK;100;5;0;-1;3;-3;12;1;0", // много
      "#LOOK;1x0;5;0;-1;3;-3;12;1",
      "#CFG;20;21;2;1;3;0;0",
  };
  for (const char* line : bad) TEST_ASSERT_FALSE_MESSAGE(parseLook(line, c, kEmotions), line);
  TEST_ASSERT_EQUAL_UINT8(120, c.speed);
}

// Случайные анимации Dasai: в покое (-3) и на касание (-4).
// Яркость экрана 1..10 — девятое поле; прежняя программа её не присылает, и она не меняется.
void test_brightness_is_ninth_field() {
  LookConfig c = defaultLook();
  TEST_ASSERT_EQUAL_UINT8(10, c.brightness);
  TEST_ASSERT_TRUE(parseLook("#LOOK;100;10;0;-2;-1;-2;-3;0;4", c, kEmotions));
  TEST_ASSERT_EQUAL_UINT8(4, c.brightness);
  TEST_ASSERT_TRUE(parseLook("#LOOK;100;10;1;-2;-1;-2;-3;0", c, kEmotions));
  TEST_ASSERT_EQUAL_UINT8(4, c.brightness);
  TEST_ASSERT_TRUE(c.invert);
  TEST_ASSERT_FALSE(parseLook("#LOOK;100;10;0;-2;-1;-2;-3;0;0", c, kEmotions));
  TEST_ASSERT_FALSE(parseLook("#LOOK;100;10;0;-2;-1;-2;-3;0;11", c, kEmotions));
  TEST_ASSERT_FALSE(parseLook("#LOOK;100;10;0;-2;-1;-2;-3;0;5;1", c, kEmotions));
  TEST_ASSERT_EQUAL_UINT8(4, c.brightness);
}

void test_parses_random_dasai_choices() {
  LookConfig c = defaultLook();
  TEST_ASSERT_TRUE(parseLook("#LOOK;100;5;0;-3;-1;-4;-4;0", c, kEmotions));
  TEST_ASSERT_EQUAL_INT8(IDLE_RANDOM_DASAI, c.idle);
  TEST_ASSERT_EQUAL_INT8(ACTION_RANDOM_DASAI, c.touch);
  TEST_ASSERT_EQUAL_INT8(ACTION_RANDOM_DASAI, c.doubleTouch);
}

void test_look_survives_a_round_trip() {
  LookConfig c = defaultLook();
  char buf[64];
  TEST_ASSERT_TRUE(parseLook("#LOOK;75;0;1;7;-1;9;-2;0", c, kEmotions));
  formatLook(c, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("75;0;1;7;-1;9;-2;0;10", buf);  // 8 полей — яркость прежняя (по умолчанию 10)
  TEST_ASSERT_TRUE(parseLook("#LOOK;75;0;1;7;-1;9;-2;0;3", c, kEmotions));
  formatLook(c, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("75;0;1;7;-1;9;-2;0;3", buf);
}

// --- Пауза между случайными эмоциями: от pause до двух pause ---

void test_pause_range_is_pause_to_twice_pause() {
  LookConfig c = defaultLook();
  TEST_ASSERT_EQUAL_UINT32(10000, pauseMinMs(c));
  TEST_ASSERT_EQUAL_UINT32(20000, pauseMaxMs(c));
  c.pauseS = 0;
  TEST_ASSERT_EQUAL_UINT32(0, pauseMinMs(c));
  TEST_ASSERT_EQUAL_UINT32(1, pauseMaxMs(c));  // random(min, max) требует max > min
}

// --- Скорость анимаций ---

void test_speed_scales_animation_time() {
  LookConfig c = defaultLook();
  TEST_ASSERT_EQUAL_UINT32(1000, animationTime(c, 1000));
  c.speed = 200;
  TEST_ASSERT_EQUAL_UINT32(2000, animationTime(c, 1000));  // вдвое быстрее — вдвое дальше по анимации
  c.speed = 50;
  TEST_ASSERT_EQUAL_UINT32(500, animationTime(c, 1000));
  TEST_ASSERT_EQUAL_UINT32(2000000000u, animationTime(c, 4000000000u));  // без переполнения
}

// --- #SOUND: чем звучать ---
// out;volume;lrck;bck;din;clips

static DeviceConfig board() {
  DeviceConfig c{};
  parseConfig("#CFG2;0;0;20;21;4;6;7;10;5;-1;2;1;3;0", c);
  return c;
}

void test_sound_defaults_to_the_buzzer_at_full_volume() {
  SoundConfig s = defaultSound();
  TEST_ASSERT_EQUAL_UINT8(SOUND_BUZZER, s.out);
  TEST_ASSERT_EQUAL_UINT8(10, s.volume);
  TEST_ASSERT_TRUE(s.clips);
}

void test_parses_sound_line() {
  SoundConfig s = defaultSound();
  TEST_ASSERT_TRUE(parseSound("#SOUND;2;6;0;1;8", board(), s));
  TEST_ASSERT_EQUAL_UINT8(SOUND_I2S, s.out);
  TEST_ASSERT_EQUAL_UINT8(6, s.volume);
  TEST_ASSERT_EQUAL_INT8(0, s.lrck);
  TEST_ASSERT_EQUAL_INT8(1, s.bck);
  TEST_ASSERT_EQUAL_INT8(8, s.din);
  TEST_ASSERT_TRUE(s.clips);  // пять полей (прежняя программа) — звуки анимаций включены
  TEST_ASSERT_TRUE(parseSound("#SOUND;2;6;0;1;8;0", board(), s));
  TEST_ASSERT_FALSE(s.clips);
  TEST_ASSERT_TRUE(parseSound("#SOUND;0;1;-1;-1;-1", board(), s));  // без звука пины не нужны
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, s.out);
}

void test_rejects_bad_sound() {
  SoundConfig s = defaultSound();
  const char* bad[] = {
      "#SOUND;3;5;0;1;8",    // нет такого вывода
      "#SOUND;1;0;0;1;8",    // громкость 1..10
      "#SOUND;1;11;0;1;8",
      "#SOUND;2;5;0;0;8",    // два вывода I2S на одном пине
      "#SOUND;2;5;0;1;-1",   // I2S без DATA
      "#SOUND;2;5;20;1;8",   // на SDA экрана
      "#SOUND;2;5;0;1;2",    // на сенсоре
      "#SOUND;2;5;19;1;8",   // USB
      "#SOUND;2;5;0;1",
      "#SOUND;2;5;0;1;8;2",  // звуки анимаций — 0 или 1
      "#SOUND;2;5;0;1;8;1;1;1",  // полей больше семи
  };
  for (const char* line : bad) TEST_ASSERT_FALSE_MESSAGE(parseSound(line, board(), s), line);
  TEST_ASSERT_EQUAL_UINT8(SOUND_BUZZER, s.out);
}

void test_i2s_pins_only_matter_when_i2s_is_chosen() {
  SoundConfig s = defaultSound();
  TEST_ASSERT_TRUE(parseSound("#SOUND;1;5;20;20;20", board(), s));  // пищалка: пины I2S не проверяются
}

void test_sound_survives_a_round_trip() {
  SoundConfig s = defaultSound();
  char buf[40];
  TEST_ASSERT_TRUE(parseSound("#SOUND;2;6;0;1;8", board(), s));
  formatSound(s, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("2;6;0;1;8;1;1", buf);
  TEST_ASSERT_TRUE(parseSound("#SOUND;1;3;-1;-1;-1;0", board(), s));
  formatSound(s, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("1;3;-1;-1;-1;0;1", buf);
  // «Звук включён» — седьмое поле; без него остаётся прежний.
  TEST_ASSERT_TRUE(parseSound("#SOUND;1;3;-1;-1;-1;0;0", board(), s));
  TEST_ASSERT_FALSE(s.on);
  TEST_ASSERT_TRUE(parseSound("#SOUND;1;4;-1;-1;-1;1", board(), s));
  TEST_ASSERT_FALSE(s.on);
  TEST_ASSERT_EQUAL_UINT8(4, s.volume);
  TEST_ASSERT_FALSE(parseSound("#SOUND;1;4;-1;-1;-1;1;2", board(), s));
}

// --- Громкость пищалки: скважность ШИМ ---

void test_buzzer_volume_maps_to_duty() {
  TEST_ASSERT_EQUAL_UINT16(512, buzzerDuty(10));  // 50% из 1024 — громче всего
  TEST_ASSERT_TRUE(buzzerDuty(1) > 0);
  TEST_ASSERT_TRUE(buzzerDuty(1) < buzzerDuty(5));
  TEST_ASSERT_TRUE(buzzerDuty(5) < buzzerDuty(10));
  TEST_ASSERT_EQUAL_UINT16(512, buzzerDuty(42));   // мусор — как максимум
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_defaults_keep_todays_behaviour);
  RUN_TEST(test_parses_look_line);
  RUN_TEST(test_rejects_bad_look_and_keeps_previous);
  RUN_TEST(test_parses_random_dasai_choices);
  RUN_TEST(test_brightness_is_ninth_field);
  RUN_TEST(test_look_survives_a_round_trip);
  RUN_TEST(test_pause_range_is_pause_to_twice_pause);
  RUN_TEST(test_speed_scales_animation_time);
  RUN_TEST(test_sound_defaults_to_the_buzzer_at_full_volume);
  RUN_TEST(test_parses_sound_line);
  RUN_TEST(test_rejects_bad_sound);
  RUN_TEST(test_i2s_pins_only_matter_when_i2s_is_chosen);
  RUN_TEST(test_sound_survives_a_round_trip);
  RUN_TEST(test_buzzer_volume_maps_to_duty);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
