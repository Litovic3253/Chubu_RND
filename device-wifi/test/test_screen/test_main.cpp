#include <unity.h>
#include "screen.h"

void setUp() {}
void tearDown() {}

static void assertGeometry(uint8_t kind, uint8_t turns, int w, int h, bool round) {
  ScreenGeometry g = screenGeometry(kind, turns);
  TEST_ASSERT_EQUAL_INT(w, g.width);
  TEST_ASSERT_EQUAL_INT(h, g.height);
  TEST_ASSERT_EQUAL(round, g.round);
}

void test_oled_is_always_landscape() {
  assertGeometry(DISPLAY_SSD1306, 0, 128, 64, false);
  assertGeometry(DISPLAY_SH1106, 2, 128, 64, false);
  TEST_ASSERT_TRUE(rotationAllowed(DISPLAY_SSD1306, 0));
  TEST_ASSERT_TRUE(rotationAllowed(DISPLAY_SSD1306, 2));
  TEST_ASSERT_FALSE(rotationAllowed(DISPLAY_SSD1306, 1));  // столбик 64x128 панелям не подходит
  TEST_ASSERT_FALSE(rotationAllowed(DISPLAY_SH1106, 3));
}

void test_rectangular_tft_turns_between_portrait_and_landscape() {
  assertGeometry(DISPLAY_ST7735, 0, 128, 160, false);
  assertGeometry(DISPLAY_ST7735, 1, 160, 128, false);
  assertGeometry(DISPLAY_ST7735, 2, 128, 160, false);
  assertGeometry(DISPLAY_ST7735, 3, 160, 128, false);
  assertGeometry(DISPLAY_ST7789, 0, 240, 320, false);
  assertGeometry(DISPLAY_ST7789, 1, 320, 240, false);
  assertGeometry(DISPLAY_ST7789, 3, 320, 240, false);
  for (uint8_t t = 0; t < 4; t++) {
    TEST_ASSERT_TRUE(rotationAllowed(DISPLAY_ST7735, t));
    TEST_ASSERT_TRUE(rotationAllowed(DISPLAY_ST7789, t));
  }
}

void test_round_screen_is_a_square_in_any_rotation() {
  for (uint8_t t = 0; t < 4; t++) {
    assertGeometry(DISPLAY_GC9A01, t, 240, 240, true);
    TEST_ASSERT_TRUE(rotationAllowed(DISPLAY_GC9A01, t));
  }
}

void test_unknown_kind_or_rotation_is_rejected() {
  TEST_ASSERT_FALSE(rotationAllowed(kDisplayKindCount, 0));
  TEST_ASSERT_FALSE(rotationAllowed(DISPLAY_ST7789, 4));
  assertGeometry(kDisplayKindCount, 0, 128, 64, false);  // неизвестный экран — как OLED, лишь бы что-то показать
}

void test_oled_panel_is_the_whole_screen() {
  PanelPlacement p = panelPlacement(screenGeometry(DISPLAY_SSD1306, 0));
  TEST_ASSERT_EQUAL_INT(0, p.x);
  TEST_ASSERT_EQUAL_INT(0, p.y);
  TEST_ASSERT_EQUAL_INT(1000, p.scale1000);
}

// Панель 128x64 в масштабе занимает всю ширину прямоугольного экрана и остаётся целиком на нём.
void test_panel_fills_the_width_of_rectangular_screens() {
  const uint8_t kinds[] = {DISPLAY_ST7735, DISPLAY_ST7789};
  for (uint8_t kind : kinds) {
    for (uint8_t t = 0; t < 4; t++) {
      ScreenGeometry g = screenGeometry(kind, t);
      PanelPlacement p = panelPlacement(g);
      TEST_ASSERT_EQUAL_INT(0, p.x);
      TEST_ASSERT_EQUAL_INT(g.width, p.width);
      TEST_ASSERT_EQUAL_INT(g.width / 2, p.height);
      TEST_ASSERT_EQUAL_INT(g.width * 1000 / 128, p.scale1000);
      TEST_ASSERT_TRUE(p.y > 0);                      // сверху место под шифт-огни
      TEST_ASSERT_TRUE(p.y + p.height < g.height);    // снизу — под дополнительные данные
    }
  }
}

void test_scales_are_the_expected_ones() {
  TEST_ASSERT_EQUAL_INT(1000, panelPlacement(screenGeometry(DISPLAY_ST7735, 0)).scale1000);
  TEST_ASSERT_EQUAL_INT(1250, panelPlacement(screenGeometry(DISPLAY_ST7735, 1)).scale1000);
  TEST_ASSERT_EQUAL_INT(1875, panelPlacement(screenGeometry(DISPLAY_ST7789, 0)).scale1000);
  TEST_ASSERT_EQUAL_INT(2500, panelPlacement(screenGeometry(DISPLAY_ST7789, 1)).scale1000);
  TEST_ASSERT_EQUAL_INT(1500, panelPlacement(screenGeometry(DISPLAY_GC9A01, 0)).scale1000);
}

// На круглом экране панель стоит по центру, и все её углы видны: лежат внутри круга,
// не заходя на кольцо оборотов по краю.
void test_round_panel_is_centered_inside_the_ring() {
  ScreenGeometry g = screenGeometry(DISPLAY_GC9A01, 0);
  PanelPlacement p = panelPlacement(g);
  TEST_ASSERT_EQUAL_INT(g.width, 2 * p.x + p.width);
  TEST_ASSERT_EQUAL_INT(g.height, 2 * p.y + p.height);
  long dx = p.width / 2, dy = p.height / 2;
  long inner = g.width / 2 - kRoundRingWidth;
  TEST_ASSERT_TRUE(dx * dx + dy * dy <= inner * inner);
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_oled_is_always_landscape);
  RUN_TEST(test_rectangular_tft_turns_between_portrait_and_landscape);
  RUN_TEST(test_round_screen_is_a_square_in_any_rotation);
  RUN_TEST(test_unknown_kind_or_rotation_is_rejected);
  RUN_TEST(test_oled_panel_is_the_whole_screen);
  RUN_TEST(test_panel_fills_the_width_of_rectangular_screens);
  RUN_TEST(test_scales_are_the_expected_ones);
  RUN_TEST(test_round_panel_is_centered_inside_the_ring);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
