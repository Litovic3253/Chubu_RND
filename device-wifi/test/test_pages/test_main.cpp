#include <unity.h>
#include "pages.h"

void setUp() {}
void tearDown() {}

static const int kCount = 11;
static const uint32_t kAll = 0x7FF;

void test_normalize_keeps_valid_selection() {
  TEST_ASSERT_EQUAL_HEX16(0x005, pagesNormalize(0x005, kCount));
  TEST_ASSERT_EQUAL_HEX16(kAll, pagesNormalize(kAll, kCount));
  TEST_ASSERT_EQUAL_HEX16(0x400, pagesNormalize(0x400, kCount));  // только последняя
}

void test_normalize_drops_bits_for_pages_that_do_not_exist() {
  TEST_ASSERT_EQUAL_HEX16(kAll, pagesNormalize(0xFFFF, kCount));
  TEST_ASSERT_EQUAL_HEX16(0x001, pagesNormalize(0x10001, kCount));
}

void test_normalize_enables_everything_when_nothing_is_selected() {
  TEST_ASSERT_EQUAL_HEX16(kAll, pagesNormalize(0, kCount));
  TEST_ASSERT_EQUAL_HEX16(kAll, pagesNormalize(0xF800, kCount));  // выбраны только несуществующие
}

void test_next_skips_disabled_pages_and_wraps() {
  uint32_t mask = 0x025;  // страницы 0, 2, 5
  TEST_ASSERT_EQUAL_INT(2, pagesNext(0, mask, kCount));
  TEST_ASSERT_EQUAL_INT(5, pagesNext(2, mask, kCount));
  TEST_ASSERT_EQUAL_INT(0, pagesNext(5, mask, kCount));
}

void test_next_from_a_disabled_page_goes_to_the_following_enabled_one() {
  uint32_t mask = 0x025;
  TEST_ASSERT_EQUAL_INT(2, pagesNext(1, mask, kCount));
  TEST_ASSERT_EQUAL_INT(0, pagesNext(9, mask, kCount));
}

void test_next_with_all_pages_is_plain_cycling() {
  TEST_ASSERT_EQUAL_INT(1, pagesNext(0, kAll, kCount));
  TEST_ASSERT_EQUAL_INT(0, pagesNext(10, kAll, kCount));
}

void test_next_with_single_page_stays_on_it() {
  TEST_ASSERT_EQUAL_INT(3, pagesNext(3, 0x008, kCount));
  TEST_ASSERT_EQUAL_INT(3, pagesNext(7, 0x008, kCount));
}

void test_nearest_keeps_enabled_page_and_moves_off_disabled_one() {
  uint32_t mask = 0x025;
  TEST_ASSERT_EQUAL_INT(2, pagesNearest(2, mask, kCount));
  TEST_ASSERT_EQUAL_INT(2, pagesNearest(1, mask, kCount));
  TEST_ASSERT_EQUAL_INT(0, pagesNearest(6, mask, kCount));  // после 5 включённых нет — по кругу
}

void test_garbage_inputs_do_not_break_paging() {
  TEST_ASSERT_EQUAL_INT(0, pagesNearest(-3, kAll, kCount));
  TEST_ASSERT_EQUAL_INT(0, pagesNearest(200, kAll, kCount));
  TEST_ASSERT_EQUAL_INT(1, pagesNext(-3, kAll, kCount));
  TEST_ASSERT_EQUAL_INT(1, pagesNext(0, 0, kCount));       // пустая маска = все страницы
  TEST_ASSERT_EQUAL_INT(0, pagesNearest(0, 0, kCount));
}

void test_thirty_two_pages_use_the_whole_mask() {
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu, pagesNormalize(0xFFFFFFFFu, 32));
  TEST_ASSERT_EQUAL_HEX32(0x80000000u, pagesNormalize(0x80000000u, 32));  // только последняя
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu, pagesNormalize(0, 32));
  TEST_ASSERT_EQUAL_INT(31, pagesNext(4, 0x80000010u, 32));
  TEST_ASSERT_EQUAL_INT(4, pagesNext(31, 0x80000010u, 32));
  TEST_ASSERT_EQUAL_INT(0, pagesNext(31, 0xFFFFFFFFu, 32));
  TEST_ASSERT_EQUAL_INT(31, pagesNearest(20, 0x80000001u, 32));
}

void test_upgrade_enables_new_pages_when_all_old_ones_were_on() {
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu, pagesUpgrade(0x7FF, 11, 32));
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu, pagesUpgrade(0xFFFF, 11, 32));  // значение по умолчанию старой прошивки
}

void test_upgrade_keeps_a_deliberate_selection() {
  TEST_ASSERT_EQUAL_HEX32(0x025u, pagesUpgrade(0x025, 11, 32));
  TEST_ASSERT_EQUAL_HEX32(0x400u, pagesUpgrade(0xFC00, 11, 32));  // лишние биты старой маски отброшены
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_normalize_keeps_valid_selection);
  RUN_TEST(test_normalize_drops_bits_for_pages_that_do_not_exist);
  RUN_TEST(test_normalize_enables_everything_when_nothing_is_selected);
  RUN_TEST(test_next_skips_disabled_pages_and_wraps);
  RUN_TEST(test_next_from_a_disabled_page_goes_to_the_following_enabled_one);
  RUN_TEST(test_next_with_all_pages_is_plain_cycling);
  RUN_TEST(test_next_with_single_page_stays_on_it);
  RUN_TEST(test_nearest_keeps_enabled_page_and_moves_off_disabled_one);
  RUN_TEST(test_garbage_inputs_do_not_break_paging);
  RUN_TEST(test_thirty_two_pages_use_the_whole_mask);
  RUN_TEST(test_upgrade_enables_new_pages_when_all_old_ones_were_on);
  RUN_TEST(test_upgrade_keeps_a_deliberate_selection);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
