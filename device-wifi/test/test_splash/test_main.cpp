#include <unity.h>
#include <stdio.h>
#include <string.h>

#include "splash.h"
#include "splashfx.h"
#include "dasaipack.h"

void setUp() {}
void tearDown() {}

void test_default_is_off() {
  SplashConfig c = defaultSplash();
  TEST_ASSERT_FALSE(c.on);
  TEST_ASSERT_EQUAL_STRING("", c.text);
}

void test_parses_and_formats() {
  SplashConfig c = defaultSplash();
  TEST_ASSERT_TRUE(parseSplash("#SPLASH;1;2;800;6;2000;Honda", c));
  TEST_ASSERT_TRUE(c.on);
  TEST_ASSERT_EQUAL_UINT8(SPLASH_SLIDE, c.effect);
  TEST_ASSERT_EQUAL_UINT16(800, c.appearMs);
  TEST_ASSERT_EQUAL_UINT8(6, c.smooth);
  TEST_ASSERT_EQUAL_UINT16(2000, c.holdMs);
  TEST_ASSERT_EQUAL_STRING("Honda", c.text);
  char buf[96];
  formatSplash(c, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("1;2;800;6;2000;0;0;0;1500;1500;Honda", buf);  // прежний вид — с шрифтом и логотипом по умолчанию
}

void test_word_may_have_spaces_and_cyrillic() {
  SplashConfig c = defaultSplash();
  TEST_ASSERT_TRUE(parseSplash("#SPLASH;1;0;1500;8;1500;Лада Веста", c));
  TEST_ASSERT_EQUAL_STRING("Лада Веста", c.text);
  TEST_ASSERT_EQUAL_INT(10, utf8Count(c.text));
  TEST_ASSERT_EQUAL_INT(8, utf8ByteOf(c.text, 4));  // пробел после четырёх русских букв по 2 байта
  TEST_ASSERT_TRUE(parseSplash("#SPLASH;0;0;1500;8;1500;", c));  // выключена — слово может быть пустым
}

void test_rejects_bad_lines_and_keeps_previous() {
  SplashConfig c = defaultSplash();
  TEST_ASSERT_TRUE(parseSplash("#SPLASH;1;0;1500;8;1500;Mazda", c));
  const char* bad[] = {
      "#SPLASH;1;0;1500;8;1500;",          // включена без слова
      "#SPLASH;2;0;1500;8;1500;Lada",      // вкл — 0 или 1
      "#SPLASH;1;12;1500;8;1500;Lada",     // нет такого способа
      "#SPLASH;1;0;50;8;1500;Lada",        // появление 100..10000 мс
      "#SPLASH;1;0;20000;8;1500;Lada",
      "#SPLASH;1;0;1500;0;1500;Lada",      // плавность 1..10
      "#SPLASH;1;0;1500;11;1500;Lada",
      "#SPLASH;1;0;1500;8;10001;Lada",     // держать 0..10000 мс
      "#SPLASH;1;0;1500;8;Lada",           // полей мало
      "#SPLASH;1;0;1500;8;1500;Lada;GT",   // «;» в слове нельзя
      "#SPLASH;1;0;1500;8;1500;Ω",         // знака нет в шрифте
      "#SPLASH;1;0;1500;8;1500;abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxy",  // длиннее 48 байт
      "#SPLASH;1;0;1500;8;1500;\xC3",      // испорченный UTF-8
  };
  for (const char* line : bad) TEST_ASSERT_FALSE_MESSAGE(parseSplash(line, c), line);
  TEST_ASSERT_EQUAL_STRING("Mazda", c.text);
}

void test_progress_eases_and_steps_by_smoothness() {
  SplashConfig c = defaultSplash();
  c.appearMs = 1000;
  c.smooth = 10;  // 64 ступени — почти непрерывно
  TEST_ASSERT_EQUAL_INT(0, splashProgress(c, 0));
  TEST_ASSERT_EQUAL_INT(1000, splashProgress(c, 1000));
  TEST_ASSERT_EQUAL_INT(1000, splashProgress(c, 5000));
  int mid = splashProgress(c, 500);
  TEST_ASSERT_INT_WITHIN(20, 500, mid);
  TEST_ASSERT_TRUE(splashProgress(c, 100) < 100);  // мягкий разгон: в начале медленнее
  int last = -1;
  for (uint32_t t = 0; t <= 1000; t += 10) {  // не убывает
    int p = splashProgress(c, t);
    TEST_ASSERT_TRUE(p >= last);
    last = p;
  }
  c.smooth = 1;  // 2 ступени: ничего — половина — целиком
  TEST_ASSERT_EQUAL_INT(0, splashProgress(c, 300));
  TEST_ASSERT_EQUAL_INT(500, splashProgress(c, 700));
  c.holdMs = 2000;
  strcpy(c.text, "Lada");
  TEST_ASSERT_EQUAL_UINT32(3000, splashLength(c, false));
}

void test_new_format_with_font_and_logo() {
  SplashConfig c = defaultSplash();
  TEST_ASSERT_TRUE(parseSplash("#SPLASH;1;9;800;6;2000;3;2;11;900;2500;Honda", c));
  TEST_ASSERT_EQUAL_UINT8(SPLASH_BOUNCE, c.effect);
  TEST_ASSERT_EQUAL_UINT8(3, c.font);
  TEST_ASSERT_EQUAL_UINT8(SHOW_WORD_LOGO, c.show);
  TEST_ASSERT_EQUAL_UINT8(SPLASH_GLITCH, c.logoEffect);
  TEST_ASSERT_EQUAL_UINT16(900, c.logoAppearMs);
  TEST_ASSERT_EQUAL_UINT16(2500, c.logoHoldMs);
  char buf[128];
  formatSplash(c, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("1;9;800;6;2000;3;2;11;900;2500;Honda", buf);
  // только логотип — слово может быть пустым
  TEST_ASSERT_TRUE(parseSplash("#SPLASH;1;0;1500;8;1500;0;1;0;1500;1500;", c));
  const char* bad[] = {
      "#SPLASH;1;0;1500;8;1500;9;0;0;1500;1500;Lada",    // нет такого шрифта
      "#SPLASH;1;0;1500;8;1500;0;4;0;1500;1500;Lada",    // что показывать — 0..3
      "#SPLASH;1;0;1500;8;1500;0;1;12;1500;1500;Lada",   // способ логотипа
      "#SPLASH;1;0;1500;8;1500;0;1;0;99;1500;Lada",      // появление логотипа
      "#SPLASH;1;0;1500;8;1500;0;1;0;1500;10001;Lada",   // держать логотип
      "#SPLASH;1;0;1500;8;1500;0;2;0;1500;1500;",        // слово, потом логотип — слово нужно
      "#SPLASH;1;0;1500;8;1500;0;2;0;1500;Lada",         // полей не 5 и не 10
  };
  for (const char* line : bad) TEST_ASSERT_FALSE_MESSAGE(parseSplash(line, c), line);
}

void test_parts_follow_show_and_logo() {
  SplashConfig c = defaultSplash();
  TEST_ASSERT_TRUE(parseSplash("#SPLASH;1;0;1000;8;500;0;3;5;2000;1000;Honda", c));  // логотип, потом слово
  SplashPart parts[2];
  TEST_ASSERT_EQUAL_INT(2, splashParts(c, true, parts));
  TEST_ASSERT_TRUE(parts[0].logo);
  TEST_ASSERT_EQUAL_UINT8(5, parts[0].effect);
  TEST_ASSERT_FALSE(parts[1].logo);
  TEST_ASSERT_EQUAL_UINT32(4500, splashLength(c, true));
  TEST_ASSERT_EQUAL_INT(1, splashParts(c, false, parts));  // логотипа нет — только слово
  TEST_ASSERT_EQUAL_UINT32(1500, splashLength(c, false));
  uint32_t local = 0;
  TEST_ASSERT_EQUAL_INT(0, splashPartAt(c, true, 2999, local));
  TEST_ASSERT_EQUAL_INT(1, splashPartAt(c, true, 3200, local));
  TEST_ASSERT_EQUAL_UINT32(200, local);
  TEST_ASSERT_EQUAL_INT(-1, splashPartAt(c, true, 4500, local));
  c.show = SHOW_LOGO;
  TEST_ASSERT_EQUAL_INT(0, splashParts(c, false, parts));  // показывать нечего
}

static void hexChunk(const uint8_t* data, size_t off, char* line) {
  int n = sprintf(line, "#LOGO;%u;", static_cast<unsigned>(off));
  for (size_t i = 0; i < kLogoChunk; i++) n += sprintf(line + n, "%02X", data[off + i]);
}

void test_logo_upload_checks_every_chunk_and_crc() {
  static uint8_t src[kLogoBytes], out[kLogoBytes];
  for (size_t i = 0; i < kLogoBytes; i++) src[i] = static_cast<uint8_t>(i * 7 + 3);
  memset(out, 0, sizeof out);
  LogoUpload up;
  char line[400];
  for (size_t off = 0; off + kLogoChunk < kLogoBytes; off += kLogoChunk) {
    hexChunk(src, off, line);
    TEST_ASSERT_TRUE(up.chunk(line));
  }
  char commit[40];
  sprintf(commit, "#LOGO!;%lu", static_cast<unsigned long>(dasaiCrc32(src, kLogoBytes)));
  TEST_ASSERT_FALSE(up.commit(commit, out));  // последнего куска нет
  hexChunk(src, kLogoBytes - kLogoChunk, line);
  TEST_ASSERT_TRUE(up.chunk(line));
  TEST_ASSERT_FALSE(up.commit("#LOGO!;12345", out));  // crc не та
  TEST_ASSERT_TRUE(up.commit(commit, out));
  TEST_ASSERT_EQUAL_MEMORY(src, out, kLogoBytes);
  TEST_ASSERT_FALSE(up.chunk("#LOGO;5;00"));     // смещение не кратно куску
  TEST_ASSERT_FALSE(up.chunk("#LOGO;1024;00"));  // за концом
  line[20] = 'G';
  TEST_ASSERT_FALSE(up.chunk(line));  // не hex
  char reply[300];
  TEST_ASSERT_TRUE(logoChunkReply(out, "#LOGO?;128", reply, sizeof reply));
  hexChunk(src, 128, line);
  TEST_ASSERT_EQUAL_STRING(line + 1, reply);  // "LOGO;128;<hex>" — как кусок, который был прислан
  TEST_ASSERT_TRUE(logoPixel(src, 0, 0) == ((src[0] & 0x80) != 0));
}

// Простое содержимое для проверки способов: прямоугольник 20x10, куски — 4 полосы по 5 точек.
struct Box {
  FxBuf* out;
};
static void boxDraw(void* ctx, int piece, bool, int dx, int dy) {
  FxBuf& o = *static_cast<Box*>(ctx)->out;
  for (int y = 20; y < 30; y++) {
    for (int x = 40; x < 60; x++) {
      if (piece < 0 || (x - 40) / 5 == piece) o.set(x + dx, y + dy);
    }
  }
}
static void boxSpan(void*, int piece, bool rows, int* a, int* b) {
  *a = rows ? 20 : 40 + piece * 5;
  *b = rows ? 30 : 45 + piece * 5;
}

void test_every_effect_ends_with_the_whole_picture() {
  static uint8_t bits[128 * 64 / 8], scratch[128 * 64 / 8], want[128 * 64 / 8];
  FxBuf out{bits, 128, 64};
  Box box{&out};
  FxContent c{4, true, 40, 20, 20, 10, &box, boxDraw, boxSpan};
  memset(bits, 0, sizeof bits);
  boxDraw(&box, -1, false, 0, 0);
  memcpy(want, bits, sizeof want);
  for (uint8_t fx = 0; fx < kSplashEffects; fx++) {
    memset(bits, 0, sizeof bits);
    int glow = splashCompose(out, scratch, c, fx, 1000, 300);  // t=300 — курсор машинки погашен
    TEST_ASSERT_EQUAL_MEMORY_MESSAGE(want, bits, sizeof bits, "кадр в конце — весь рисунок");
    TEST_ASSERT_EQUAL_INT(1000, glow);
    memset(bits, 0, sizeof bits);
    splashCompose(out, scratch, c, fx, 0, 0);  // в начале рисунка на месте ещё нет
    TEST_ASSERT_FALSE_MESSAGE(memcmp(want, bits, sizeof bits) == 0, "в начале — не весь рисунок");
  }
  TEST_ASSERT_EQUAL_INT(0, fxBounce(0));
  TEST_ASSERT_EQUAL_INT(750, fxBounce(545));  // первое касание земли и отскок
  TEST_ASSERT_EQUAL_INT(1000, fxBounce(1000));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_new_format_with_font_and_logo);
  RUN_TEST(test_parts_follow_show_and_logo);
  RUN_TEST(test_logo_upload_checks_every_chunk_and_crc);
  RUN_TEST(test_every_effect_ends_with_the_whole_picture);
  RUN_TEST(test_default_is_off);
  RUN_TEST(test_parses_and_formats);
  RUN_TEST(test_word_may_have_spaces_and_cyrillic);
  RUN_TEST(test_rejects_bad_lines_and_keeps_previous);
  RUN_TEST(test_progress_eases_and_steps_by_smoothness);
  return UNITY_END();
}
