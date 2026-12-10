#include <unity.h>
#include <string.h>
#include "shotcodec.h"
#include "theme.h"

void setUp() {}
void tearDown() {}

// --- Палитры ---

void test_user_palette_paints_custom_theme_only() {
  uint32_t rgb[kPaletteColours];
  TEST_ASSERT_TRUE(parsePalette("#PALETTE;FF0000;00ff00;0000FF;FFFFFF;123456", rgb));
  TEST_ASSERT_EQUAL_HEX32(0x00FF00, rgb[1]);
  char buf[64];
  formatPalette(rgb, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("FF0000;00FF00;0000FF;FFFFFF;123456", buf);
  uint16_t before[kInkCount], out[kInkCount];
  themePalette(THEME_SIMHUB, 0, before);
  themeSetPalette(rgb);
  themePalette(THEME_CUSTOM, 3, out);
  TEST_ASSERT_EQUAL_HEX16(0xF800, out[INK_VALUE]);
  TEST_ASSERT_EQUAL_HEX16(0x07E0, out[INK_LABEL]);
  TEST_ASSERT_EQUAL_HEX16(0x001F, out[INK_FRAME]);
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, out[INK_ACCENT]);
  themePalette(THEME_SIMHUB, 0, out);  // «как в SimHub» своя палитра не трогает
  TEST_ASSERT_EQUAL_MEMORY(before, out, sizeof out);
  const char* bad[] = {"#PALETTE;FF0000;00FF00;0000FF;FFFFFF", "#PALETTE;FF0000;00FF00;0000FF;FFFFFF;12345G",
                       "#PALETTE;FF0000;00FF00;0000FF;FFFFFF;1234567", "#PALETTE;FF0000;00FF00;0000FF;FFFFFF;123456;"};
  for (const char* line : bad) TEST_ASSERT_FALSE_MESSAGE(parsePalette(line, rgb), line);
  defaultPalette(rgb);
  themeSetPalette(rgb);  // как было — для остальных тестов
}

void test_mono_theme_paints_everything_with_one_colour() {
  static const uint16_t kExpected[kMonoThemes] = {0xFFFF, 0xFD60, 0x07E8, 0x073F, 0xF986, 0xFF40};
  for (uint8_t theme = 0; theme < kMonoThemes; theme++) {
    for (int page = -1; page < 32; page += 11) {
      uint16_t p[kInkCount];
      themePalette(theme, page, p);
      for (int ink = 0; ink < kInkCount; ink++) TEST_ASSERT_EQUAL_HEX16(kExpected[theme], p[ink]);
    }
  }
}

void test_colour_themes_use_traffic_light_colours_for_meaning() {
  const uint8_t themes[] = {THEME_SIMHUB, THEME_CUSTOM};
  for (uint8_t theme : themes) {
    for (int page = 0; page < 32; page++) {
      uint16_t p[kInkCount];
      themePalette(theme, page, p);
      // зелёный: в зелёном канале больше всего; красный — в красном; жёлтый — красный и зелёный без синего
      TEST_ASSERT_TRUE((p[INK_GOOD] >> 5 & 0x3F) > 40 && (p[INK_GOOD] >> 11) < 12);
      TEST_ASSERT_TRUE((p[INK_BAD] >> 11) > 26 && (p[INK_BAD] >> 5 & 0x3F) < 20);
      TEST_ASSERT_TRUE((p[INK_WARN] >> 11) > 26 && (p[INK_WARN] >> 5 & 0x3F) > 44 && (p[INK_WARN] & 0x1F) < 8);
      TEST_ASSERT_NOT_EQUAL(0, p[INK_VALUE]);   // ничего не рисуется чёрным по чёрному
      TEST_ASSERT_NOT_EQUAL(0, p[INK_LABEL]);
      TEST_ASSERT_NOT_EQUAL(0, p[INK_FRAME]);
      TEST_ASSERT_NOT_EQUAL(0, p[INK_DIM]);
    }
  }
}

void test_custom_theme_is_the_same_on_every_page() {
  uint16_t first[kInkCount], other[kInkCount];
  themePalette(THEME_CUSTOM, 0, first);
  for (int page = -1; page < 32; page++) {
    themePalette(THEME_CUSTOM, page, other);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(first, other, kInkCount);
  }
  TEST_ASSERT_NOT_EQUAL(first[INK_VALUE], first[INK_LABEL]);
  TEST_ASSERT_NOT_EQUAL(first[INK_VALUE], first[INK_ACCENT]);
}

void test_simhub_theme_gives_pages_their_own_colours() {
  uint16_t fuel[kInkCount], ferrari[kInkCount], sectors[kInkCount];
  themePalette(THEME_SIMHUB, 25, fuel);     // Fuel Box: зелёная шапка
  themePalette(THEME_SIMHUB, 16, ferrari);  // Ferrari: жёлтые рамки
  themePalette(THEME_SIMHUB, 29, sectors);  // Sector Box: оранжевые подписи
  TEST_ASSERT_TRUE((fuel[INK_ACCENT] >> 5 & 0x3F) > 44 && (fuel[INK_ACCENT] >> 11) < 12);
  TEST_ASSERT_TRUE((ferrari[INK_FRAME] >> 11) > 26 && (ferrari[INK_FRAME] >> 5 & 0x3F) > 44 && (ferrari[INK_FRAME] & 0x1F) < 8);
  TEST_ASSERT_TRUE((sectors[INK_LABEL] >> 11) > 26 && (sectors[INK_LABEL] & 0x1F) < 8);
  TEST_ASSERT_NOT_EQUAL(fuel[INK_ACCENT], ferrari[INK_ACCENT]);
}

void test_unknown_theme_or_page_falls_back_to_something_visible() {
  uint16_t p[kInkCount];
  themePalette(99, 5, p);
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, p[INK_VALUE]);
  themePalette(THEME_SIMHUB, 500, p);
  TEST_ASSERT_NOT_EQUAL(0, p[INK_VALUE]);
  themePalette(THEME_SIMHUB, -1, p);  // глазки и надписи — без страницы
  TEST_ASSERT_NOT_EQUAL(0, p[INK_ACCENT]);
}

void test_light_colour_goes_green_yellow_red_along_the_row() {
  TEST_ASSERT_EQUAL(INK_GOOD, lightInk(0, 10));
  TEST_ASSERT_EQUAL(INK_GOOD, lightInk(4, 10));
  TEST_ASSERT_EQUAL(INK_WARN, lightInk(5, 10));
  TEST_ASSERT_EQUAL(INK_WARN, lightInk(7, 10));
  TEST_ASSERT_EQUAL(INK_BAD, lightInk(8, 10));
  TEST_ASSERT_EQUAL(INK_BAD, lightInk(9, 10));
  TEST_ASSERT_EQUAL(INK_BAD, lightInk(15, 16));
  TEST_ASSERT_EQUAL(INK_GOOD, lightInk(0, 1));
}

void test_delta_colour_shows_faster_or_slower() {
  TEST_ASSERT_EQUAL(INK_GOOD, deltaInk(-312));
  TEST_ASSERT_EQUAL(INK_BAD, deltaInk(95));
  TEST_ASSERT_EQUAL(INK_VALUE, deltaInk(0));
}

// --- Сжатие цветного кадра ---

static uint8_t out[64];
static size_t outLen;
static void collect(uint8_t b, void*) {
  if (outLen < sizeof out) out[outLen++] = b;
}

static void encode(const uint8_t* values, size_t n) {
  outLen = 0;
  ShotEncoder enc(collect, nullptr);
  for (size_t i = 0; i < n; i++) enc.put(values[i]);
  enc.finish();
}

// Обратное преобразование — так же кадр разбирает программа на ПК.
static size_t decode(uint8_t* values, size_t cap) {
  size_t n = 0;
  for (size_t i = 0; i < outLen; i++) {
    uint8_t value = out[i] >> 4;
    size_t run = out[i] & 0x0F;
    if (run == 0) run = static_cast<size_t>(out[++i]) + 16;
    for (size_t k = 0; k < run && n < cap; k++) values[n++] = value;
  }
  return n;
}

void test_short_runs_take_one_byte() {
  const uint8_t v[] = {0, 0, 0, 5, 5, 1};
  encode(v, sizeof v);
  const uint8_t expected[] = {0x03, 0x52, 0x11};
  TEST_ASSERT_EQUAL_size_t(sizeof expected, outLen);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, out, sizeof expected);
}

void test_long_runs_use_an_extra_length_byte() {
  uint8_t v[320];
  memset(v, 0, sizeof v);
  encode(v, 16);
  const uint8_t sixteen[] = {0x00, 0x00};  // значение 0, длина 16 + 0
  TEST_ASSERT_EQUAL_HEX8_ARRAY(sixteen, out, 2);
  TEST_ASSERT_EQUAL_size_t(2, outLen);
  encode(v, 320);
  const uint8_t row[] = {0x00, 0xFF, 0x00, 0x21};  // 271 и ещё 49
  TEST_ASSERT_EQUAL_size_t(sizeof row, outLen);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(row, out, sizeof row);
}

void test_any_sequence_survives_a_round_trip() {
  uint8_t v[200], back[200];
  for (size_t i = 0; i < sizeof v; i++) v[i] = static_cast<uint8_t>((i / 7 + i / 40) % 16);
  for (size_t i = 60; i < 110; i++) v[i] = 0;  // длинный пробел посередине
  encode(v, sizeof v);
  TEST_ASSERT_EQUAL_size_t(sizeof v, decode(back, sizeof back));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(v, back, sizeof v);
  TEST_ASSERT_TRUE(outLen < sizeof v / 2);
}

void test_empty_frame_encodes_to_nothing() {
  encode(nullptr, 0);
  TEST_ASSERT_EQUAL_size_t(0, outLen);
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_mono_theme_paints_everything_with_one_colour);
  RUN_TEST(test_colour_themes_use_traffic_light_colours_for_meaning);
  RUN_TEST(test_custom_theme_is_the_same_on_every_page);
  RUN_TEST(test_user_palette_paints_custom_theme_only);
  RUN_TEST(test_simhub_theme_gives_pages_their_own_colours);
  RUN_TEST(test_unknown_theme_or_page_falls_back_to_something_visible);
  RUN_TEST(test_light_colour_goes_green_yellow_red_along_the_row);
  RUN_TEST(test_delta_colour_shows_faster_or_slower);
  RUN_TEST(test_short_runs_take_one_byte);
  RUN_TEST(test_long_runs_use_an_extra_length_byte);
  RUN_TEST(test_any_sequence_survives_a_round_trip);
  RUN_TEST(test_empty_frame_encodes_to_nothing);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
