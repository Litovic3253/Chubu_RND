#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "protocol.h"

void setUp() {}
void tearDown() {}

static const char* kCar = "&C;92;104;315;63;84;265;1260;87;12;0;-135;42;3;2;24;31;55;1;2;287;91200;1830;565;1";
static const char* kTel = "$4;187;7420;8500;83412;92110;91054;-312;5;20;3";

static bool feedStr(LineReader& r, const char* s, Telemetry& t, Extras& x) {
  bool got = false;
  for (; *s; s++) got = r.feed(*s, t, &x) || got;
  return got;
}

void test_parses_car_line() {
  Extras x{};
  TEST_ASSERT_FALSE(x.hasCar);
  TEST_ASSERT_TRUE(parseExtra(kCar, x));
  TEST_ASSERT_TRUE(x.hasCar);
  TEST_ASSERT_EQUAL_INT32(92, x.car.waterTemp);
  TEST_ASSERT_EQUAL_INT32(104, x.car.oilTemp);
  TEST_ASSERT_EQUAL_INT32(315, x.car.fuel10);
  TEST_ASSERT_EQUAL_INT32(63, x.car.fuelPct);
  TEST_ASSERT_EQUAL_INT32(84, x.car.fuelLaps10);
  TEST_ASSERT_EQUAL_INT32(265, x.car.fuelPerLap100);
  TEST_ASSERT_EQUAL_INT32(1260, x.car.fuelTimeS);
  TEST_ASSERT_EQUAL_INT32(87, x.car.throttle);
  TEST_ASSERT_EQUAL_INT32(12, x.car.brake);
  TEST_ASSERT_EQUAL_INT32(0, x.car.clutch);
  TEST_ASSERT_EQUAL_INT32(-135, x.car.gLong100);
  TEST_ASSERT_EQUAL_INT32(42, x.car.gLat100);
  TEST_ASSERT_EQUAL_INT32(3, x.car.tc);
  TEST_ASSERT_EQUAL_INT32(2, x.car.abs);
  TEST_ASSERT_EQUAL_INT32(24, x.car.airTemp);
  TEST_ASSERT_EQUAL_INT32(31, x.car.roadTemp);
  TEST_ASSERT_EQUAL_INT32(55, x.car.turbo);
  TEST_ASSERT_EQUAL_INT32(1, x.car.drs);
  TEST_ASSERT_EQUAL_INT32(2, x.car.flag);
  TEST_ASSERT_EQUAL_INT32(287, x.car.maxSpeed);
  TEST_ASSERT_EQUAL_INT32(91200, x.car.estLapMs);
  TEST_ASSERT_EQUAL_INT32(1830, x.car.sessionLeftS);
  TEST_ASSERT_EQUAL_INT32(565, x.car.brakeBias10);
  TEST_ASSERT_EQUAL_INT32(1, x.car.pit);
}

void test_parses_sector_line() {
  Extras x{};
  TEST_ASSERT_TRUE(parseExtra("&S;2;31420;-120;85;31420;0;0;31540;29880;30690;31335;29700;30510", x));
  TEST_ASSERT_TRUE(x.hasSectors);
  TEST_ASSERT_EQUAL_INT32(2, x.sectors.index);
  TEST_ASSERT_EQUAL_INT32(31420, x.sectors.lastSectorMs);
  TEST_ASSERT_EQUAL_INT32(-120, x.sectors.selfDeltaMs);
  TEST_ASSERT_EQUAL_INT32(85, x.sectors.bestDeltaMs);
  TEST_ASSERT_EQUAL_INT32(31420, x.sectors.cur[0]);
  TEST_ASSERT_EQUAL_INT32(0, x.sectors.cur[2]);
  TEST_ASSERT_EQUAL_INT32(29880, x.sectors.last[1]);
  TEST_ASSERT_EQUAL_INT32(30510, x.sectors.best[2]);
}

void test_parses_rival_lines_by_slot() {
  Extras x{};
  TEST_ASSERT_TRUE(parseExtra("&R;0;2;-1840;90120;VERSTAPPEN", x));
  TEST_ASSERT_TRUE(parseExtra("&R;3;4;650;91555;Leclerc", x));
  TEST_ASSERT_TRUE(x.hasRivals);
  TEST_ASSERT_EQUAL_INT32(2, x.rivals[0].pos);
  TEST_ASSERT_EQUAL_INT32(-1840, x.rivals[0].gapMs);
  TEST_ASSERT_EQUAL_INT32(90120, x.rivals[0].bestMs);
  TEST_ASSERT_EQUAL_STRING("VERSTAPPEN", x.rivals[0].name);
  TEST_ASSERT_EQUAL_INT32(4, x.rivals[3].pos);
  TEST_ASSERT_EQUAL_STRING("Leclerc", x.rivals[3].name);
  TEST_ASSERT_EQUAL_INT32(0, x.rivals[1].pos);  // слот не приходил — пустой
}

void test_rival_name_is_cut_and_cleaned() {
  Extras x{};
  // Длинное имя обрезается, непечатные символы заменяются; ';' внутри имени — часть имени.
  TEST_ASSERT_TRUE(parseExtra("&R;1;7;-300;0;Raikkonen-Junior;x", x));
  TEST_ASSERT_EQUAL_STRING("Raikkonen-", x.rivals[1].name);
  TEST_ASSERT_TRUE(parseExtra("&R;1;7;-300;0;A\tB\x7f" "C", x));
  TEST_ASSERT_EQUAL_STRING("A?B?C", x.rivals[1].name);
  TEST_ASSERT_TRUE(parseExtra("&R;1;0;0;0;", x));  // пустой слот: соперника больше нет
  TEST_ASSERT_EQUAL_INT32(0, x.rivals[1].pos);
  TEST_ASSERT_EQUAL_STRING("", x.rivals[1].name);
}

void test_rejects_rival_with_bad_slot() {
  Extras x{};
  TEST_ASSERT_FALSE(parseExtra("&R;6;2;-1840;90120;NAME", x));
  TEST_ASSERT_FALSE(parseExtra("&R;-1;2;-1840;90120;NAME", x));
  TEST_ASSERT_FALSE(x.hasRivals);
}

void test_parses_truck_line() {
  Extras x{};
  TEST_ASSERT_TRUE(parseExtra("&T;90;0;1;134;412;3;11;85;Rotterdam", x));
  TEST_ASSERT_TRUE(x.hasTruck);
  TEST_ASSERT_EQUAL_INT32(90, x.truck.speedLimit);
  TEST_ASSERT_EQUAL_INT32(0, x.truck.blinkLeft);
  TEST_ASSERT_EQUAL_INT32(1, x.truck.blinkRight);
  TEST_ASSERT_EQUAL_INT32(134, x.truck.etaMin);
  TEST_ASSERT_EQUAL_INT32(412, x.truck.restMin);
  TEST_ASSERT_EQUAL_INT32(3, x.truck.wearTruck);
  TEST_ASSERT_EQUAL_INT32(11, x.truck.wearTrailer);
  TEST_ASSERT_EQUAL_INT32(85, x.truck.cruise);
  TEST_ASSERT_EQUAL_STRING("Rotterdam", x.truck.city);
}

void test_parses_pc_line() {
  Extras x{};
  TEST_ASSERT_TRUE(parseExtra("&P;61;37;54;68;92;1450;144;21;7", x));
  TEST_ASSERT_TRUE(x.hasPc);
  TEST_ASSERT_EQUAL_INT32(61, x.pc.cpuTemp);
  TEST_ASSERT_EQUAL_INT32(37, x.pc.cpuLoad);
  TEST_ASSERT_EQUAL_INT32(54, x.pc.memLoad);
  TEST_ASSERT_EQUAL_INT32(68, x.pc.gpuTemp);
  TEST_ASSERT_EQUAL_INT32(92, x.pc.gpuLoad);
  TEST_ASSERT_EQUAL_INT32(1450, x.pc.gpuFan);
  TEST_ASSERT_EQUAL_INT32(144, x.pc.fps);
  TEST_ASSERT_EQUAL_INT32(21, x.pc.hour);
  TEST_ASSERT_EQUAL_INT32(7, x.pc.minute);
}

void test_short_or_garbled_line_is_rejected_and_keeps_previous() {
  Extras x{};
  TEST_ASSERT_TRUE(parseExtra(kCar, x));
  TEST_ASSERT_FALSE(parseExtra("&C;92;104;315", x));                 // полей меньше, чем нужно
  TEST_ASSERT_FALSE(parseExtra("&C;92;oops;315;63;84;265;1260;87;12;0;-135;42;3;2;24;31;55;1;2;287;91200;1830;565;1", x));
  TEST_ASSERT_FALSE(parseExtra("&P;61;37", x));
  TEST_ASSERT_FALSE(parseExtra("&", x));
  TEST_ASSERT_FALSE(parseExtra("$4;187", x));                        // не наша строка
  TEST_ASSERT_EQUAL_INT32(104, x.car.oilTemp);                       // прежние данные целы
  TEST_ASSERT_FALSE(x.hasPc);
}

void test_extra_numeric_fields_from_newer_formula_are_ignored() {
  Extras x{};
  TEST_ASSERT_TRUE(parseExtra("&P;61;37;54;68;92;1450;144;21;7;999;888", x));
  TEST_ASSERT_EQUAL_INT32(7, x.pc.minute);
}

void test_unknown_block_from_newer_formula_is_skipped_silently() {
  Extras x{};
  TEST_ASSERT_TRUE(parseExtra("&Z;1;2;3", x));
  TEST_ASSERT_FALSE(x.hasCar || x.hasSectors || x.hasRivals || x.hasTruck || x.hasPc);
}

void test_reader_routes_lines_to_telemetry_and_extras() {
  LineReader r;
  Telemetry t{};
  Extras x{};
  char stream[512];
  snprintf(stream, sizeof stream, "%s\n%s\r\n&R;0;2;-1840;90120;VERSTAPPEN\n&Z;new\n", kTel, kCar);
  TEST_ASSERT_TRUE(feedStr(r, stream, t, x));
  TEST_ASSERT_EQUAL_INT32(187, t.speed);
  TEST_ASSERT_EQUAL_INT32(92, x.car.waterTemp);
  TEST_ASSERT_EQUAL_STRING("VERSTAPPEN", x.rivals[0].name);
  TEST_ASSERT_EQUAL_UINT32(0, r.rejectCount());
}

void test_reader_extras_line_alone_is_not_telemetry() {
  LineReader r;
  Telemetry t{};
  Extras x{};
  TEST_ASSERT_FALSE(feedStr(r, "&P;61;37;54;68;92;1450;144;21;7\n", t, x));
  TEST_ASSERT_TRUE(x.hasPc);
  TEST_ASSERT_EQUAL_UINT32(0, r.rejectCount());
}

void test_reader_rejects_broken_extras_line() {
  LineReader r;
  Telemetry t{};
  Extras x{};
  TEST_ASSERT_FALSE(feedStr(r, "&C;1;2\n", t, x));
  TEST_ASSERT_EQUAL_UINT32(1, r.rejectCount());
  TEST_ASSERT_EQUAL_STRING("&C;1;2", r.lastRejected());
}

void test_reader_without_extras_keeps_old_behaviour() {
  LineReader r;
  Telemetry t{};
  bool got = false;
  for (const char* s = "&P;61;37;54;68;92;1450;144;21;7\n"; *s; s++) got = r.feed(*s, t) || got;
  TEST_ASSERT_FALSE(got);
  TEST_ASSERT_EQUAL_UINT32(1, r.rejectCount());
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_parses_car_line);
  RUN_TEST(test_parses_sector_line);
  RUN_TEST(test_parses_rival_lines_by_slot);
  RUN_TEST(test_rival_name_is_cut_and_cleaned);
  RUN_TEST(test_rejects_rival_with_bad_slot);
  RUN_TEST(test_parses_truck_line);
  RUN_TEST(test_parses_pc_line);
  RUN_TEST(test_short_or_garbled_line_is_rejected_and_keeps_previous);
  RUN_TEST(test_extra_numeric_fields_from_newer_formula_are_ignored);
  RUN_TEST(test_unknown_block_from_newer_formula_is_skipped_silently);
  RUN_TEST(test_reader_routes_lines_to_telemetry_and_extras);
  RUN_TEST(test_reader_extras_line_alone_is_not_telemetry);
  RUN_TEST(test_reader_rejects_broken_extras_line);
  RUN_TEST(test_reader_without_extras_keeps_old_behaviour);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
