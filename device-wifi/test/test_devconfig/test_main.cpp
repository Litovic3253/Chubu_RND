#include <unity.h>
#include "devconfig.h"

void setUp() {}
void tearDown() {}

void test_parses_full_config() {
  DeviceConfig c{};
  TEST_ASSERT_TRUE(parseConfig("#CFG;20;21;2;1;3;1;0", c));
  TEST_ASSERT_EQUAL_INT8(20, c.sda);
  TEST_ASSERT_EQUAL_INT8(21, c.scl);
  TEST_ASSERT_EQUAL_INT8(2, c.touch);
  TEST_ASSERT_TRUE(c.touchActiveHigh);
  TEST_ASSERT_EQUAL_INT8(3, c.buzzer);
  TEST_ASSERT_EQUAL_UINT8(2, c.rotation);  // старый флаг «повернуть на 180»
  TEST_ASSERT_EQUAL_UINT8(DISPLAY_SSD1306, c.display);
}

void test_touch_and_buzzer_may_be_absent() {
  DeviceConfig c{};
  TEST_ASSERT_TRUE(parseConfig("#CFG;5;6;-1;0;-1;0;1", c));
  TEST_ASSERT_EQUAL_INT8(kPinNone, c.touch);
  TEST_ASSERT_EQUAL_INT8(kPinNone, c.buzzer);
  TEST_ASSERT_FALSE(c.touchActiveHigh);
  TEST_ASSERT_EQUAL_UINT8(0, c.rotation);
  TEST_ASSERT_EQUAL_UINT8(DISPLAY_SH1106, c.display);
}

void test_rejects_malformed_lines_and_keeps_previous_value() {
  DeviceConfig c{};
  c.sda = 7;
  TEST_ASSERT_FALSE(parseConfig("CFG;20;21;2;1;3;0;0", c));       // нет '#'
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;2;1;3;0", c));        // мало полей
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;2;1;3;0;0;0", c));    // много полей
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;x;1;3;0;0", c));      // не число
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;;1;3;0;0", c));       // пустое поле
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;2;2;3;0;0", c));      // флаг не 0/1
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;2;1;3;0;7", c));      // флаг не 0/1
  TEST_ASSERT_FALSE(parseConfig("#CFG", c));
  TEST_ASSERT_EQUAL_INT8(7, c.sda);
}

void test_rejects_pins_that_would_break_the_board() {
  DeviceConfig c{};
  TEST_ASSERT_FALSE(parseConfig("#CFG;18;21;2;1;3;0;0", c));   // USB D-
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;19;2;1;3;0;0", c));   // USB D+
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;12;1;3;0;0", c));  // флеш
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;2;1;17;0;0", c));  // флеш
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;9;1;3;0;0", c));   // кнопка BOOT
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;2;1;22;0;0", c));  // такой ножки нет
  TEST_ASSERT_FALSE(parseConfig("#CFG;-1;21;2;1;3;0;0", c));   // экран обязателен
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;-1;2;1;3;0;0", c));
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;-2;1;3;0;0", c));
}

void test_rejects_two_devices_on_one_pin() {
  DeviceConfig c{};
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;20;2;1;3;0;0", c));
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;20;1;3;0;0", c));
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;2;1;21;0;0", c));
  TEST_ASSERT_FALSE(parseConfig("#CFG;20;21;3;1;3;0;0", c));
  TEST_ASSERT_TRUE(parseConfig("#CFG;20;21;-1;1;-1;0;0", c));  // два «нет» — не конфликт
}

// --- Новый формат "#CFG2": экран, поворот, пины I2C и SPI, сенсор, пищалка, цвет ---
// display;rot;sda;scl;sck;mosi;cs;dc;rst;bl;touch;touchHigh;buzzer;color

void test_v2_parses_tft_config() {
  DeviceConfig c{};
  TEST_ASSERT_TRUE(parseConfig("#CFG2;3;1;-1;-1;4;6;7;10;5;8;2;1;3;2", c));
  TEST_ASSERT_EQUAL_UINT8(DISPLAY_ST7789, c.display);
  TEST_ASSERT_EQUAL_UINT8(1, c.rotation);
  TEST_ASSERT_EQUAL_INT8(4, c.sck);
  TEST_ASSERT_EQUAL_INT8(6, c.mosi);
  TEST_ASSERT_EQUAL_INT8(7, c.cs);
  TEST_ASSERT_EQUAL_INT8(10, c.dc);
  TEST_ASSERT_EQUAL_INT8(5, c.rst);
  TEST_ASSERT_EQUAL_INT8(8, c.bl);
  TEST_ASSERT_EQUAL_INT8(2, c.touch);
  TEST_ASSERT_TRUE(c.touchActiveHigh);
  TEST_ASSERT_EQUAL_INT8(3, c.buzzer);
  TEST_ASSERT_EQUAL_UINT8(2, c.color);
}

void test_v2_parses_oled_config() {
  DeviceConfig c{};
  TEST_ASSERT_TRUE(parseConfig("#CFG2;1;2;20;21;-1;-1;-1;-1;-1;-1;2;1;3;0", c));
  TEST_ASSERT_EQUAL_UINT8(DISPLAY_SH1106, c.display);
  TEST_ASSERT_EQUAL_UINT8(2, c.rotation);
  TEST_ASSERT_EQUAL_INT8(20, c.sda);
  TEST_ASSERT_EQUAL_INT8(21, c.scl);
}

void test_v2_chip_select_reset_and_backlight_are_optional() {
  DeviceConfig c{};
  TEST_ASSERT_TRUE(parseConfig("#CFG2;4;0;-1;-1;4;6;-1;10;-1;-1;-1;1;-1;0", c));
  TEST_ASSERT_EQUAL_INT8(kPinNone, c.cs);
  TEST_ASSERT_EQUAL_INT8(kPinNone, c.rst);
  TEST_ASSERT_EQUAL_INT8(kPinNone, c.bl);
}

void test_v2_tft_needs_clock_data_and_dc() {
  DeviceConfig c{};
  TEST_ASSERT_FALSE(parseConfig("#CFG2;2;0;-1;-1;-1;6;7;10;5;-1;2;1;3;0", c));  // нет SCK
  TEST_ASSERT_FALSE(parseConfig("#CFG2;2;0;-1;-1;4;-1;7;10;5;-1;2;1;3;0", c));  // нет MOSI
  TEST_ASSERT_FALSE(parseConfig("#CFG2;2;0;-1;-1;4;6;7;-1;5;-1;2;1;3;0", c));   // нет DC
  TEST_ASSERT_FALSE(parseConfig("#CFG2;0;0;-1;21;-1;-1;-1;-1;-1;-1;2;1;3;0", c));  // OLED без SDA
}

void test_v2_rejects_rotation_the_screen_cannot_do() {
  DeviceConfig c{};
  TEST_ASSERT_FALSE(parseConfig("#CFG2;0;1;20;21;-1;-1;-1;-1;-1;-1;2;1;3;0", c));  // OLED боком
  TEST_ASSERT_FALSE(parseConfig("#CFG2;3;4;-1;-1;4;6;7;10;5;-1;2;1;3;0", c));
  TEST_ASSERT_FALSE(parseConfig("#CFG2;5;0;-1;-1;4;6;7;10;5;-1;2;1;3;0", c));      // нет такого экрана
  TEST_ASSERT_FALSE(parseConfig("#CFG2;3;0;-1;-1;4;6;7;10;5;-1;2;1;3;16", c));     // нет такого типа свечения
  TEST_ASSERT_TRUE(parseConfig("#CFG2;3;0;-1;-1;4;6;7;10;5;-1;2;1;3;7", c));       // «своя цветная»
  TEST_ASSERT_TRUE(parseConfig("#CFG2;3;0;-1;-1;4;6;7;10;5;-1;2;1;3;15", c));      // последний — красно-фиолетовый
}

void test_v2_rejects_two_devices_on_one_pin() {
  DeviceConfig c{};
  TEST_ASSERT_FALSE(parseConfig("#CFG2;3;0;-1;-1;4;4;7;10;5;-1;2;1;3;0", c));   // SCK = MOSI
  TEST_ASSERT_FALSE(parseConfig("#CFG2;3;0;-1;-1;4;6;7;10;5;-1;10;1;3;0", c));  // сенсор на DC
  TEST_ASSERT_FALSE(parseConfig("#CFG2;3;0;-1;-1;4;6;7;10;5;3;2;1;3;0", c));    // подсветка на пищалке
  TEST_ASSERT_FALSE(parseConfig("#CFG2;3;0;-1;-1;4;6;7;10;19;-1;2;1;3;0", c));  // RST на USB
}

// Пины шины, которой у выбранного экрана нет, не мешают: их можно оставить от прежнего экрана.
void test_v2_pins_of_the_other_bus_are_kept_but_not_checked_for_conflicts() {
  DeviceConfig c{};
  TEST_ASSERT_TRUE(parseConfig("#CFG2;3;0;20;21;20;21;7;10;5;-1;2;1;3;0", c));  // SPI на бывших ножках I2C
  TEST_ASSERT_EQUAL_INT8(20, c.sda);
  TEST_ASSERT_EQUAL_INT8(20, c.sck);
  TEST_ASSERT_TRUE(parseConfig("#CFG2;0;0;20;21;20;21;7;10;5;-1;2;1;3;0", c));  // и наоборот
}

void test_v2_line_survives_a_round_trip() {
  const char* lines[] = {"#CFG2;3;1;-1;-1;4;6;7;10;5;8;2;1;3;2", "#CFG2;0;2;20;21;-1;-1;-1;-1;-1;-1;-1;0;-1;0",
                         "#CFG2;4;3;20;21;4;6;-1;10;-1;-1;2;1;3;5"};
  for (const char* line : lines) {
    DeviceConfig c{};
    char buf[64];
    TEST_ASSERT_TRUE(parseConfig(line, c));
    formatConfig(c, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING(line + 6, buf);
  }
}

void test_legacy_line_selects_oled_and_keeps_tft_pins() {
  DeviceConfig c{};
  TEST_ASSERT_TRUE(parseConfig("#CFG2;3;1;-1;-1;4;6;7;10;5;8;2;1;3;2", c));
  TEST_ASSERT_TRUE(parseConfig("#CFG;20;21;2;1;3;0;1", c));
  TEST_ASSERT_EQUAL_UINT8(DISPLAY_SH1106, c.display);
  TEST_ASSERT_EQUAL_UINT8(0, c.rotation);
  TEST_ASSERT_EQUAL_INT8(4, c.sck);
  TEST_ASSERT_EQUAL_UINT8(2, c.color);
}

void test_legacy_format_of_a_config() {
  DeviceConfig c{};
  char buf[40];
  TEST_ASSERT_TRUE(parseConfig("#CFG;20;21;2;1;3;1;0", c));
  formatLegacyConfig(c, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("20;21;2;1;3;1;0", buf);
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_parses_full_config);
  RUN_TEST(test_touch_and_buzzer_may_be_absent);
  RUN_TEST(test_rejects_malformed_lines_and_keeps_previous_value);
  RUN_TEST(test_rejects_pins_that_would_break_the_board);
  RUN_TEST(test_rejects_two_devices_on_one_pin);
  RUN_TEST(test_v2_parses_tft_config);
  RUN_TEST(test_v2_parses_oled_config);
  RUN_TEST(test_v2_chip_select_reset_and_backlight_are_optional);
  RUN_TEST(test_v2_tft_needs_clock_data_and_dc);
  RUN_TEST(test_v2_rejects_rotation_the_screen_cannot_do);
  RUN_TEST(test_v2_rejects_two_devices_on_one_pin);
  RUN_TEST(test_v2_pins_of_the_other_bus_are_kept_but_not_checked_for_conflicts);
  RUN_TEST(test_v2_line_survives_a_round_trip);
  RUN_TEST(test_legacy_line_selects_oled_and_keeps_tft_pins);
  RUN_TEST(test_legacy_format_of_a_config);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
