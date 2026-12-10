#include <unity.h>
#include "press.h"

void setUp() {}
void tearDown() {}

#define NONE(d, raw, t) TEST_ASSERT_TRUE((d).update((raw), (t)) == PressEvent::None)

// Одно касание: нажатие в t, отпускание в t+100; антидребезг срабатывает через 35 мс.
static void tap(PressDetector& d, uint32_t t) {
  NONE(d, true, t);
  NONE(d, true, t + 35);
  NONE(d, false, t + 100);
}

void test_single_tap_fires_short_after_multitap_window() {
  PressDetector d;
  NONE(d, false, 0);
  tap(d, 10);
  NONE(d, false, 145);  // отпускание засчитано, ждём возможного второго касания
  NONE(d, false, 600);
  TEST_ASSERT_TRUE(d.update(false, 650) == PressEvent::Short);
  NONE(d, false, 2000);
}

void test_triple_tap_fires_triple_and_no_short() {
  PressDetector d;
  NONE(d, false, 0);
  tap(d, 10);
  NONE(d, false, 145);
  tap(d, 300);
  NONE(d, false, 435);
  tap(d, 600);
  TEST_ASSERT_TRUE(d.update(false, 735) == PressEvent::Triple);
  NONE(d, false, 1300);
  NONE(d, false, 3000);
}

// Два касания — отдельное событие Double; приходит, когда ясно, что третьего не будет.
void test_double_tap_fires_double_after_window() {
  PressDetector d;
  NONE(d, false, 0);
  tap(d, 10);
  NONE(d, false, 145);
  tap(d, 300);
  NONE(d, false, 435);
  NONE(d, false, 900);
  TEST_ASSERT_TRUE(d.update(false, 940) == PressEvent::Double);
  NONE(d, false, 2000);
}

void test_slow_taps_are_separate_shorts() {
  PressDetector d;
  NONE(d, false, 0);
  tap(d, 10);
  NONE(d, false, 145);
  TEST_ASSERT_TRUE(d.update(false, 650) == PressEvent::Short);
  tap(d, 1000);
  NONE(d, false, 1135);
  TEST_ASSERT_TRUE(d.update(false, 1640) == PressEvent::Short);
  tap(d, 2000);
  NONE(d, false, 2135);
  TEST_ASSERT_TRUE(d.update(false, 2640) == PressEvent::Short);
}

void test_window_does_not_expire_while_finger_is_down() {
  PressDetector d;
  NONE(d, false, 0);
  tap(d, 10);
  NONE(d, false, 145);
  NONE(d, true, 600);   // второе касание началось до конца окна
  NONE(d, true, 700);   // окно бы уже истекло, но палец на сенсоре
  NONE(d, false, 800);
  NONE(d, false, 835);
  TEST_ASSERT_TRUE(d.update(false, 1340) == PressEvent::Double);  // оба касания — одна серия
}

void test_long_press_fires_once_while_held() {
  PressDetector d;
  NONE(d, false, 0);
  NONE(d, true, 10);
  NONE(d, true, 45);
  NONE(d, true, 1000);
  TEST_ASSERT_TRUE(d.update(true, 1545) == PressEvent::Long);
  NONE(d, true, 3000);
  NONE(d, false, 3100);
  NONE(d, false, 3135);
  NONE(d, false, 4000);
}

void test_long_press_discards_earlier_taps() {
  PressDetector d;
  NONE(d, false, 0);
  tap(d, 10);
  NONE(d, false, 145);
  NONE(d, true, 300);
  NONE(d, true, 335);
  TEST_ASSERT_TRUE(d.update(true, 1835) == PressEvent::Long);
  NONE(d, false, 1900);
  NONE(d, false, 1935);
  NONE(d, false, 3000);
}

void test_bounce_is_ignored() {
  PressDetector d;
  NONE(d, false, 0);
  NONE(d, true, 10);
  NONE(d, false, 20);
  NONE(d, true, 25);
  NONE(d, false, 35);
  NONE(d, false, 100);
  NONE(d, false, 1000);
}

void test_stuck_at_boot_gives_no_events_until_released() {
  PressDetector d;
  NONE(d, true, 0);
  NONE(d, true, 50);
  NONE(d, true, 2000);
  NONE(d, true, 5000);
  NONE(d, false, 5100);
  NONE(d, false, 5140);
  NONE(d, false, 6000);
  tap(d, 6100);
  NONE(d, false, 6235);
  TEST_ASSERT_TRUE(d.update(false, 6740) == PressEvent::Short);
}

void test_survives_millis_wraparound() {
  PressDetector d;
  NONE(d, false, 0xFFFFFF00u);
  NONE(d, true, 0xFFFFFFF0u);
  NONE(d, true, 0x00000020u);
  NONE(d, false, 0x00000100u);
  NONE(d, false, 0x00000130u);
  TEST_ASSERT_TRUE(d.update(false, 0x00000330u) == PressEvent::Short);
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_single_tap_fires_short_after_multitap_window);
  RUN_TEST(test_triple_tap_fires_triple_and_no_short);
  RUN_TEST(test_double_tap_fires_double_after_window);
  RUN_TEST(test_slow_taps_are_separate_shorts);
  RUN_TEST(test_window_does_not_expire_while_finger_is_down);
  RUN_TEST(test_long_press_fires_once_while_held);
  RUN_TEST(test_long_press_discards_earlier_taps);
  RUN_TEST(test_bounce_is_ignored);
  RUN_TEST(test_stuck_at_boot_gives_no_events_until_released);
  RUN_TEST(test_survives_millis_wraparound);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
