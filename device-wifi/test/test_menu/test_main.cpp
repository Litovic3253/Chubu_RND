#include <unity.h>

#include "menu.h"
#include "theme.h"

void setUp() {}
void tearDown() {}

static const DeviceSettings kStart{true, 7, false, 5, 0, 0, 1, ~0ull};
static const uint8_t kIds[] = {0, 1, 2, 5, 40};  // эмоции на плате
static const MenuOptions kTft{true, 0x0F, kIds, 5};   // цветной экран: все повороты, есть «Цвет»
static const MenuOptions kOled{false, 0x05, kIds, 5};  // OLED: только 0° и 180°, «Цвета» нет

static SettingsMenu opened(const MenuOptions& o = kTft) {
  SettingsMenu m;
  m.open(kStart, o, 1000);
  return m;
}

void test_opens_on_first_item_with_current_values() {
  SettingsMenu m = opened();
  TEST_ASSERT_TRUE(m.isOpen());
  TEST_ASSERT_EQUAL_UINT8(MENU_SOUND, m.cursor());
  TEST_ASSERT_FALSE(m.editing());
  TEST_ASSERT_EQUAL_UINT8(7, m.shown().brightness);
}

void test_tap_moves_forward_double_back_and_wraps() {
  SettingsMenu m = opened();
  TEST_ASSERT_EQUAL(MenuResult::Moved, m.press(PressEvent::Short, 1100));
  TEST_ASSERT_EQUAL_UINT8(MENU_BRIGHTNESS, m.cursor());
  m.press(PressEvent::Double, 1200);
  m.press(PressEvent::Double, 1300);  // с первого пункта — на последний
  TEST_ASSERT_EQUAL_UINT8(MENU_WIFI, m.cursor());
  m.press(PressEvent::Short, 1400);
  TEST_ASSERT_EQUAL_UINT8(MENU_SOUND, m.cursor());
}

void test_hold_activates_item_taps_change_hold_confirms() {
  SettingsMenu m = opened();
  m.press(PressEvent::Short, 1100);                                   // яркость
  TEST_ASSERT_EQUAL(MenuResult::Moved, m.press(PressEvent::Long, 1200));
  TEST_ASSERT_TRUE(m.editing());
  TEST_ASSERT_EQUAL(MenuResult::Changed, m.press(PressEvent::Short, 1300));
  TEST_ASSERT_EQUAL_UINT8(8, m.shown().brightness);                   // видно сразу
  m.press(PressEvent::Short, 1400);
  m.press(PressEvent::Short, 1500);
  m.press(PressEvent::Short, 1600);                                   // 10 -> 1 по кругу
  TEST_ASSERT_EQUAL_UINT8(1, m.shown().brightness);
  m.press(PressEvent::Double, 1700);                                  // назад: 1 -> 10
  TEST_ASSERT_EQUAL_UINT8(10, m.shown().brightness);
  m.press(PressEvent::Long, 1800);
  TEST_ASSERT_FALSE(m.editing());
  TEST_ASSERT_EQUAL_UINT8(MENU_BRIGHTNESS, m.cursor());               // курсор остался на пункте
  TEST_ASSERT_EQUAL_UINT8(10, m.shown().brightness);
}

void test_switches_toggle() {
  SettingsMenu m = opened();
  m.press(PressEvent::Long, 1100);   // звук
  m.press(PressEvent::Short, 1200);
  TEST_ASSERT_FALSE(m.shown().sound);
  m.press(PressEvent::Long, 1300);
  m.press(PressEvent::Short, 1400);
  m.press(PressEvent::Short, 1500);  // режим
  m.press(PressEvent::Long, 1600);
  m.press(PressEvent::Double, 1700);
  TEST_ASSERT_TRUE(m.shown().invert);
}

static void goTo(SettingsMenu& m, uint8_t item, uint32_t& t) {
  while (m.cursor() != item) m.press(PressEvent::Short, t += 100);
}

void test_save_keeps_confirmed_values() {
  SettingsMenu m = opened();
  uint32_t t = 1000;
  goTo(m, MENU_VOLUME, t);
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);  // 6
  m.press(PressEvent::Long, t += 100);
  goTo(m, MENU_SAVE, t);
  TEST_ASSERT_EQUAL(MenuResult::Save, m.press(PressEvent::Long, t += 100));
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_EQUAL_UINT8(6, m.shown().volume);
  TEST_ASSERT_EQUAL_UINT8(7, m.shown().brightness);
}

void test_back_restores_everything() {
  SettingsMenu m = opened();
  uint32_t t = 1000;
  goTo(m, MENU_MODE, t);
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  m.press(PressEvent::Long, t += 100);
  TEST_ASSERT_TRUE(m.shown().invert);
  goTo(m, MENU_BACK, t);
  TEST_ASSERT_EQUAL(MenuResult::Cancel, m.press(PressEvent::Long, t += 100));
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_FALSE(m.shown().invert);
  TEST_ASSERT_EQUAL_UINT8(5, m.saved().volume);
}

void test_wifi_action_closes_menu_without_changing_settings() {
  SettingsMenu m = opened();
  uint32_t t = 1000;
  goTo(m, MENU_WIFI, t);
  TEST_ASSERT_EQUAL(MenuResult::Wifi, m.press(PressEvent::Long, t += 100));
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_FALSE(m.editing());
  TEST_ASSERT_EQUAL_UINT8(kStart.brightness, m.shown().brightness);
  TEST_ASSERT_EQUAL_UINT8(kStart.volume, m.shown().volume);
}

void test_unconfirmed_edit_is_not_saved() {
  // Значение меняли, но не подтвердили удержанием — «Сохранить» его не записывает.
  SettingsMenu m = opened();
  uint32_t t = 1000;
  goTo(m, MENU_VOLUME, t);
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  TEST_ASSERT_EQUAL_UINT8(6, m.shown().volume);
  m.press(PressEvent::Long, t += 100);   // подтвердили 6
  m.press(PressEvent::Long, t += 100);   // снова правка
  m.press(PressEvent::Short, t += 100);  // 7, не подтверждено
  TEST_ASSERT_EQUAL_UINT8(7, m.shown().volume);
  TEST_ASSERT_TRUE(m.editing());
}

void test_timeout_cancels() {
  SettingsMenu m = opened();
  m.press(PressEvent::Long, 2000);
  m.press(PressEvent::Short, 2100);
  TEST_ASSERT_EQUAL(MenuResult::None, m.tick(2100 + kMenuTimeoutMs - 1));
  TEST_ASSERT_EQUAL(MenuResult::Cancel, m.tick(2100 + kMenuTimeoutMs));
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_TRUE(m.shown().sound);
}

void test_rotation_colour_language() {
  SettingsMenu m = opened();
  uint32_t t = 1000;
  goTo(m, MENU_ROTATION, t);
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  TEST_ASSERT_EQUAL_UINT8(1, m.shown().rotation);  // 90°
  m.press(PressEvent::Double, t += 100);
  m.press(PressEvent::Double, t += 100);
  TEST_ASSERT_EQUAL_UINT8(3, m.shown().rotation);  // 0° -> 270° по кругу
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  TEST_ASSERT_EQUAL_UINT8(MENU_COLOR, m.cursor());
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  TEST_ASSERT_EQUAL_UINT8(THEME_BLACK, m.shown().color);  // после белого — чёрный (порядок меню)
  m.press(PressEvent::Double, t += 100);
  m.press(PressEvent::Double, t += 100);
  TEST_ASSERT_EQUAL_UINT8(THEME_CUSTOM, m.shown().color);  // перед белым — «своя»
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  TEST_ASSERT_EQUAL_UINT8(0, m.shown().lang);
  m.press(PressEvent::Long, t += 100);
  goTo(m, MENU_SAVE, t);
  TEST_ASSERT_EQUAL(MenuResult::Save, m.press(PressEvent::Long, t += 100));
  TEST_ASSERT_EQUAL_UINT8(3, m.shown().rotation);
  TEST_ASSERT_EQUAL_UINT8(THEME_CUSTOM, m.shown().color);
  TEST_ASSERT_EQUAL_UINT8(0, m.shown().lang);
}

void test_oled_has_no_colour_and_only_two_rotations() {
  SettingsMenu m = opened(kOled);
  TEST_ASSERT_FALSE(m.visible(MENU_COLOR));
  TEST_ASSERT_EQUAL_UINT8(kMenuItems - 2, m.visibleCount());  // без «Цвета» и недоступного LED
  uint32_t t = 1000;
  for (int i = 0; i < 20; i++) {
    m.press(PressEvent::Short, t += 100);
    TEST_ASSERT_TRUE(m.cursor() != MENU_COLOR);
  }
  goTo(m, MENU_ROTATION, t);
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Short, t += 100);
  TEST_ASSERT_EQUAL_UINT8(2, m.shown().rotation);  // 0° -> 180°, боком нельзя
  m.press(PressEvent::Short, t += 100);
  TEST_ASSERT_EQUAL_UINT8(0, m.shown().rotation);
  TEST_ASSERT_EQUAL_UINT8(MENU_LANG - 1, m.visibleIndex(MENU_LANG));
}

void test_emotions_section_toggles_and_done_keeps() {
  SettingsMenu m = opened();
  uint32_t t = 1000;
  goTo(m, MENU_EMOTIONS, t);
  m.press(PressEvent::Long, t += 100);
  TEST_ASSERT_TRUE(m.inEmotions());
  TEST_ASSERT_EQUAL_UINT8(0, m.emotionCursor());
  m.press(PressEvent::Short, t += 100);
  m.press(PressEvent::Short, t += 100);  // строка 2 — эмоция 2
  TEST_ASSERT_EQUAL(MenuResult::Changed, m.press(PressEvent::Long, t += 100));
  TEST_ASSERT_FALSE(m.emotionOn(2));
  TEST_ASSERT_TRUE(m.shown().emotions == (~0ull ^ (1ull << 2)));
  m.press(PressEvent::Double, t += 100);
  m.press(PressEvent::Double, t += 100);
  m.press(PressEvent::Double, t += 100);  // с первой — на «Готово»
  TEST_ASSERT_EQUAL_UINT8(5, m.emotionCursor());
  m.press(PressEvent::Short, t += 100);   // и по кругу — на первую
  TEST_ASSERT_EQUAL_UINT8(0, m.emotionCursor());
  m.press(PressEvent::Double, t += 100);
  m.press(PressEvent::Long, t += 100);    // «Готово»
  TEST_ASSERT_FALSE(m.inEmotions());
  TEST_ASSERT_EQUAL_UINT8(MENU_EMOTIONS, m.cursor());
  goTo(m, MENU_SAVE, t);
  TEST_ASSERT_EQUAL(MenuResult::Save, m.press(PressEvent::Long, t += 100));
  TEST_ASSERT_TRUE(m.shown().emotions == (~0ull ^ (1ull << 2)));
}

void test_emotions_dropped_by_back() {
  SettingsMenu m = opened();
  uint32_t t = 1000;
  goTo(m, MENU_EMOTIONS, t);
  m.press(PressEvent::Long, t += 100);
  m.press(PressEvent::Long, t += 100);  // выключили эмоцию 0
  m.press(PressEvent::Double, t += 100);
  m.press(PressEvent::Long, t += 100);  // «Готово»
  goTo(m, MENU_BACK, t);
  TEST_ASSERT_EQUAL(MenuResult::Cancel, m.press(PressEvent::Long, t += 100));
  TEST_ASSERT_TRUE(m.shown().emotions == ~0ull);
}

void test_closed_menu_ignores_presses() {
  SettingsMenu m;
  TEST_ASSERT_EQUAL(MenuResult::None, m.press(PressEvent::Long, 100));
  TEST_ASSERT_EQUAL(MenuResult::None, m.tick(100000));
  TEST_ASSERT_FALSE(m.isOpen());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_opens_on_first_item_with_current_values);
  RUN_TEST(test_tap_moves_forward_double_back_and_wraps);
  RUN_TEST(test_hold_activates_item_taps_change_hold_confirms);
  RUN_TEST(test_switches_toggle);
  RUN_TEST(test_save_keeps_confirmed_values);
  RUN_TEST(test_back_restores_everything);
  RUN_TEST(test_wifi_action_closes_menu_without_changing_settings);
  RUN_TEST(test_unconfirmed_edit_is_not_saved);
  RUN_TEST(test_timeout_cancels);
  RUN_TEST(test_rotation_colour_language);
  RUN_TEST(test_oled_has_no_colour_and_only_two_rotations);
  RUN_TEST(test_emotions_section_toggles_and_done_keeps);
  RUN_TEST(test_emotions_dropped_by_back);
  RUN_TEST(test_closed_menu_ignores_presses);
  return UNITY_END();
}
