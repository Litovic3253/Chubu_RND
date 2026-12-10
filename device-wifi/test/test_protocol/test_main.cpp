#include <unity.h>
#include <string.h>
#include "protocol.h"

void setUp() {}
void tearDown() {}

static const char* kGood = "$4;187;7420;8500;83412;92110;91054;-312;5;20;3";

static bool feedStr(LineReader& r, const char* s, Telemetry& t) {
  bool got = false;
  for (; *s; s++) got = r.feed(*s, t) || got;
  return got;
}

void test_parses_valid_line() {
  Telemetry t{};
  TEST_ASSERT_TRUE(parseLine(kGood, t));
  TEST_ASSERT_EQUAL_CHAR('4', t.gear);
  TEST_ASSERT_EQUAL_INT32(187, t.speed);
  TEST_ASSERT_EQUAL_INT32(7420, t.rpm);
  TEST_ASSERT_EQUAL_INT32(8500, t.maxRpm);
  TEST_ASSERT_EQUAL_INT32(83412, t.curLapMs);
  TEST_ASSERT_EQUAL_INT32(92110, t.lastLapMs);
  TEST_ASSERT_EQUAL_INT32(91054, t.bestLapMs);
  TEST_ASSERT_EQUAL_INT32(-312, t.deltaMs);
  TEST_ASSERT_EQUAL_INT32(5, t.lap);
  TEST_ASSERT_EQUAL_INT32(20, t.totalLaps);
  TEST_ASSERT_EQUAL_INT32(3, t.position);
}

void test_accepts_reverse_and_neutral() {
  Telemetry t{};
  TEST_ASSERT_TRUE(parseLine("$R;0;900;8500;0;0;0;0;1;0;1", t));
  TEST_ASSERT_EQUAL_CHAR('R', t.gear);
  TEST_ASSERT_TRUE(parseLine("$N;0;900;8500;0;0;0;0;1;0;1", t));
  TEST_ASSERT_EQUAL_CHAR('N', t.gear);
}

void test_truncates_decimals_with_dot_or_comma() {
  Telemetry t{};
  TEST_ASSERT_TRUE(parseLine("$3;187.9;7420,5;8500.0;1;2;3;-312.7;5;20;3", t));
  TEST_ASSERT_EQUAL_INT32(187, t.speed);
  TEST_ASSERT_EQUAL_INT32(7420, t.rpm);
  TEST_ASSERT_EQUAL_INT32(8500, t.maxRpm);
  TEST_ASSERT_EQUAL_INT32(-312, t.deltaMs);
}

void test_rejects_bad_lines_and_keeps_previous_value() {
  Telemetry t{};
  t.speed = 42;
  TEST_ASSERT_FALSE(parseLine("4;187;7420;8500;1;2;3;4;5;20;3", t));         // нет '$'
  TEST_ASSERT_FALSE(parseLine("$4;187;7420;8500;1;2;3;4;5;20", t));          // 10 полей
  TEST_ASSERT_FALSE(parseLine("$4;187;7420;8500;1;2;3;4;5;20;3;9", t));      // 12 полей
  TEST_ASSERT_FALSE(parseLine("$4;abc;7420;8500;1;2;3;4;5;20;3", t));        // не число
  TEST_ASSERT_FALSE(parseLine("$4;;7420;8500;1;2;3;4;5;20;3", t));           // пустое поле
  TEST_ASSERT_FALSE(parseLine("$X;187;7420;8500;1;2;3;4;5;20;3", t));        // передача
  TEST_ASSERT_FALSE(parseLine("$10;187;7420;8500;1;2;3;4;5;20;3", t));       // передача 2 симв.
  TEST_ASSERT_FALSE(parseLine("$4;1234567890;7420;8500;1;2;3;4;5;20;3", t)); // переполнение
  TEST_ASSERT_FALSE(parseLine("$", t));
  TEST_ASSERT_EQUAL_INT32(42, t.speed);
}

// Расширенная строка: к 11 базовым полям добавлены позиция на круге, координаты и шины.
static const char* kExt =
    "$4;187;7420;8500;83412;92110;91054;-312;5;20;3;"
    "5021;437;-1250;386;"
    "81;83;78;79;"
    "271;273;265;266;"
    "97;96;99;98";

void test_base_line_has_no_extended_data() {
  Telemetry t{};
  t.hasExt = true;
  TEST_ASSERT_TRUE(parseLine(kGood, t));
  TEST_ASSERT_FALSE(t.hasExt);
}

void test_parses_extended_line() {
  Telemetry t{};
  TEST_ASSERT_TRUE(parseLine(kExt, t));
  TEST_ASSERT_TRUE(t.hasExt);
  TEST_ASSERT_EQUAL_CHAR('4', t.gear);
  TEST_ASSERT_EQUAL_INT32(3, t.position);
  TEST_ASSERT_EQUAL_INT32(5021, t.trackId);
  TEST_ASSERT_EQUAL_INT32(437, t.trackPos);
  TEST_ASSERT_EQUAL_INT32(-1250, t.carX);
  TEST_ASSERT_EQUAL_INT32(386, t.carZ);
  TEST_ASSERT_EQUAL_INT32(81, t.tyreTemp[0]);
  TEST_ASSERT_EQUAL_INT32(79, t.tyreTemp[3]);
  TEST_ASSERT_EQUAL_INT32(271, t.tyrePress[0]);
  TEST_ASSERT_EQUAL_INT32(266, t.tyrePress[3]);
  TEST_ASSERT_EQUAL_INT32(97, t.tyreWear[0]);
  TEST_ASSERT_EQUAL_INT32(98, t.tyreWear[3]);
}

void test_rejects_partially_extended_line() {
  Telemetry t{};
  t.speed = 42;
  // 26 полей: не базовая (11) и не расширенная (27) строка
  TEST_ASSERT_FALSE(parseLine(
      "$4;187;7420;8500;83412;92110;91054;-312;5;20;3;5021;437;-1250;386;81;83;78;79;271;273;265;266;97;96;99", t));
  // 28 полей
  TEST_ASSERT_FALSE(parseLine(
      "$4;187;7420;8500;83412;92110;91054;-312;5;20;3;5021;437;-1250;386;81;83;78;79;271;273;265;266;97;96;99;98;1", t));
  TEST_ASSERT_EQUAL_INT32(42, t.speed);
}

void test_reader_accepts_longest_realistic_extended_line() {
  LineReader r;
  Telemetry t{};
  const char* longest =
      "$R;999;19999;19999;3599999;3599999;3599999;-99999;999;999;99;"
      "9999;1000;-32000;-32000;199;199;199;199;999;999;999;999;100;100;100;100\n";
  TEST_ASSERT_TRUE(feedStr(r, longest, t));
  TEST_ASSERT_EQUAL_INT32(-32000, t.carZ);
}

void test_reader_handles_chunks_and_crlf() {
  LineReader r;
  Telemetry t{};
  TEST_ASSERT_FALSE(feedStr(r, "$4;187;74", t));
  TEST_ASSERT_FALSE(feedStr(r, "20;8500;83412;92110;91054;-312;5;20;3\r", t));
  TEST_ASSERT_TRUE(r.feed('\n', t));
  TEST_ASSERT_EQUAL_INT32(7420, t.rpm);
}

void test_reader_resyncs_on_dollar() {
  LineReader r;
  Telemetry t{};
  TEST_ASSERT_TRUE(feedStr(r, "$4;18$5;200;7000;8500;1;2;3;4;5;20;3\n", t));
  TEST_ASSERT_EQUAL_CHAR('5', t.gear);
  TEST_ASSERT_EQUAL_INT32(200, t.speed);
}

void test_reader_parses_two_lines_in_a_row() {
  LineReader r;
  Telemetry t{};
  TEST_ASSERT_TRUE(feedStr(r, "$1;10;1000;8500;1;2;3;4;5;20;3\n", t));
  TEST_ASSERT_TRUE(feedStr(r, "$2;20;2000;8500;1;2;3;4;5;20;3\n", t));
  TEST_ASSERT_EQUAL_CHAR('2', t.gear);
}

// Команды с мелодиями длинные: строка до 400 символов принимается целиком.
void test_reader_keeps_lines_up_to_400_chars() {
  TEST_ASSERT_EQUAL_size_t(400, kMaxLineLen);
  LineReader r;
  Telemetry t{};
  char line[402];
  memset(line, 'C', sizeof line);
  line[0] = '#';
  line[400] = '\n';
  line[401] = 0;
  TEST_ASSERT_FALSE(feedStr(r, line, t));
  TEST_ASSERT_EQUAL_UINT32(1, r.rejectCount());  // не телеметрия — уходит обработчику команд
  TEST_ASSERT_EQUAL_size_t(400, strlen(r.lastRejected()));
}

void test_reader_drops_overlong_line_then_recovers() {
  LineReader r;
  Telemetry t{};
  char big[kMaxLineLen + 100];
  memset(big, '1', sizeof big);
  big[0] = '$';
  big[sizeof big - 2] = '\n';
  big[sizeof big - 1] = 0;
  TEST_ASSERT_FALSE(feedStr(r, big, t));
  TEST_ASSERT_EQUAL_UINT32(1, r.rejectCount());
  TEST_ASSERT_TRUE(feedStr(r, "$4;187;7420;8500;83412;92110;91054;-312;5;20;3\n", t));
}

void test_reader_records_rejected_line() {
  LineReader r;
  Telemetry t{};
  TEST_ASSERT_EQUAL_UINT32(0, r.rejectCount());
  TEST_ASSERT_EQUAL_STRING("", r.lastRejected());
  TEST_ASSERT_FALSE(feedStr(r, "hello;world\n", t));
  TEST_ASSERT_EQUAL_UINT32(1, r.rejectCount());
  TEST_ASSERT_EQUAL_STRING("hello;world", r.lastRejected());
  TEST_ASSERT_FALSE(feedStr(r, "\n\r\n", t));  // пустые строки не считаются
  TEST_ASSERT_EQUAL_UINT32(1, r.rejectCount());
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_parses_valid_line);
  RUN_TEST(test_accepts_reverse_and_neutral);
  RUN_TEST(test_truncates_decimals_with_dot_or_comma);
  RUN_TEST(test_rejects_bad_lines_and_keeps_previous_value);
  RUN_TEST(test_base_line_has_no_extended_data);
  RUN_TEST(test_parses_extended_line);
  RUN_TEST(test_rejects_partially_extended_line);
  RUN_TEST(test_reader_accepts_longest_realistic_extended_line);
  RUN_TEST(test_reader_handles_chunks_and_crlf);
  RUN_TEST(test_reader_resyncs_on_dollar);
  RUN_TEST(test_reader_parses_two_lines_in_a_row);
  RUN_TEST(test_reader_keeps_lines_up_to_400_chars);
  RUN_TEST(test_reader_drops_overlong_line_then_recovers);
  RUN_TEST(test_reader_records_rejected_line);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
