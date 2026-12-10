#include <unity.h>
#include "format.h"

void setUp() {}
void tearDown() {}

static char buf[16];

void test_lap_time() {
  formatLapTime(83412, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("1:23.412", buf);
  formatLapTime(59999, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("0:59.999", buf);
  formatLapTime(3723004, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("62:03.004", buf);
}

void test_lap_time_missing() {
  formatLapTime(0, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("--:--.---", buf);
  formatLapTime(-5, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("--:--.---", buf);
}

void test_delta() {
  formatDelta(-312, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("-0.312", buf);
  formatDelta(1204, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("+1.204", buf);
  formatDelta(0, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("+0.000", buf);
}

void test_delta_clamped() {
  formatDelta(150000, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("+99.999", buf);
  formatDelta(-150000, buf, sizeof buf);
  TEST_ASSERT_EQUAL_STRING("-99.999", buf);
}

void test_shift_point() {
  TEST_ASSERT_TRUE(isShiftPoint(8075, 8500));
  TEST_ASSERT_TRUE(isShiftPoint(9000, 8500));
  TEST_ASSERT_FALSE(isShiftPoint(8074, 8500));
  TEST_ASSERT_FALSE(isShiftPoint(5000, 0));
  TEST_ASSERT_FALSE(isShiftPoint(5000, -1));
}

void test_rpm_bar() {
  TEST_ASSERT_EQUAL_INT(63, rpmBarWidth(4250, 8500, 126));
  TEST_ASSERT_EQUAL_INT(126, rpmBarWidth(8500, 8500, 126));
  TEST_ASSERT_EQUAL_INT(126, rpmBarWidth(9000, 8500, 126));
  TEST_ASSERT_EQUAL_INT(0, rpmBarWidth(-5, 8500, 126));
  TEST_ASSERT_EQUAL_INT(0, rpmBarWidth(100, 0, 126));
}

void test_shift_lights_fill_between_60_and_95_percent() {
  TEST_ASSERT_EQUAL_INT(0, shiftLightCount(0, 8500, 10));
  TEST_ASSERT_EQUAL_INT(0, shiftLightCount(5100, 8500, 10));   // ровно 60%
  TEST_ASSERT_EQUAL_INT(4, shiftLightCount(6587, 8500, 10));
  TEST_ASSERT_EQUAL_INT(5, shiftLightCount(6588, 8500, 10));   // середина диапазона
  TEST_ASSERT_EQUAL_INT(10, shiftLightCount(8075, 8500, 10));  // ровно 95% — шифт-пойнт
  TEST_ASSERT_EQUAL_INT(10, shiftLightCount(9000, 8500, 10));
}

void test_shift_lights_off_without_max_rpm() {
  TEST_ASSERT_EQUAL_INT(0, shiftLightCount(7000, 0, 10));
  TEST_ASSERT_EQUAL_INT(0, shiftLightCount(7000, -1, 10));
  TEST_ASSERT_EQUAL_INT(0, shiftLightCount(-100, 8500, 10));
}

void test_delta_bar_is_signed_and_clamped() {
  TEST_ASSERT_EQUAL_INT(0, deltaBarPixels(0, 1000, 60));
  TEST_ASSERT_EQUAL_INT(30, deltaBarPixels(500, 1000, 60));
  TEST_ASSERT_EQUAL_INT(-15, deltaBarPixels(-250, 1000, 60));
  TEST_ASSERT_EQUAL_INT(60, deltaBarPixels(5000, 1000, 60));
  TEST_ASSERT_EQUAL_INT(-60, deltaBarPixels(-5000, 1000, 60));
  TEST_ASSERT_EQUAL_INT(0, deltaBarPixels(500, 0, 60));
}

void test_tach_scale_is_10k_like_the_real_cluster_when_engine_fits() {
  TEST_ASSERT_EQUAL_INT32(10000, tachScaleMax(8500));
  TEST_ASSERT_EQUAL_INT32(10000, tachScaleMax(10000));
  TEST_ASSERT_EQUAL_INT32(10000, tachScaleMax(0));    // обороты отсечки неизвестны
  TEST_ASSERT_EQUAL_INT32(10000, tachScaleMax(-5));
}

void test_tach_scale_grows_in_2k_steps_for_high_revving_engines() {
  TEST_ASSERT_EQUAL_INT32(12000, tachScaleMax(10001));
  TEST_ASSERT_EQUAL_INT32(18000, tachScaleMax(17500));
  TEST_ASSERT_EQUAL_INT32(18000, tachScaleMax(18000));
  TEST_ASSERT_EQUAL_INT32(20000, tachScaleMax(18001));
}

void test_frame_first_at_zero_rpm_and_last_at_shift_point() {
  TEST_ASSERT_EQUAL_INT(0, frameForRpm(0, 8500, 17));
  TEST_ASSERT_EQUAL_INT(16, frameForRpm(8075, 8500, 17));  // ровно 95% — отсечка
  TEST_ASSERT_EQUAL_INT(16, frameForRpm(8500, 8500, 17));
  TEST_ASSERT_EQUAL_INT(16, frameForRpm(12000, 8500, 17));
}

void test_frames_advance_evenly_up_to_shift_point() {
  TEST_ASSERT_EQUAL_INT(7, frameForRpm(4037, 8500, 17));
  TEST_ASSERT_EQUAL_INT(8, frameForRpm(4038, 8500, 17));   // середина пути до отсечки
  TEST_ASSERT_EQUAL_INT(15, frameForRpm(8074, 8500, 17));  // последний кадр только на отсечке
  TEST_ASSERT_EQUAL_INT(1, frameForRpm(505, 8500, 17));
  TEST_ASSERT_EQUAL_INT(0, frameForRpm(504, 8500, 17));
}

void test_frame_is_first_without_usable_rpm() {
  TEST_ASSERT_EQUAL_INT(0, frameForRpm(5000, 0, 17));   // обороты отсечки неизвестны
  TEST_ASSERT_EQUAL_INT(0, frameForRpm(5000, -1, 17));
  TEST_ASSERT_EQUAL_INT(0, frameForRpm(-300, 8500, 17));
  TEST_ASSERT_EQUAL_INT(0, frameForRpm(9000, 8500, 1));  // единственный кадр
  TEST_ASSERT_EQUAL_INT(0, frameForRpm(9000, 8500, 0));
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_frame_first_at_zero_rpm_and_last_at_shift_point);
  RUN_TEST(test_frames_advance_evenly_up_to_shift_point);
  RUN_TEST(test_frame_is_first_without_usable_rpm);
  RUN_TEST(test_tach_scale_is_10k_like_the_real_cluster_when_engine_fits);
  RUN_TEST(test_tach_scale_grows_in_2k_steps_for_high_revving_engines);
  RUN_TEST(test_shift_lights_fill_between_60_and_95_percent);
  RUN_TEST(test_shift_lights_off_without_max_rpm);
  RUN_TEST(test_delta_bar_is_signed_and_clamped);
  RUN_TEST(test_lap_time);
  RUN_TEST(test_lap_time_missing);
  RUN_TEST(test_delta);
  RUN_TEST(test_delta_clamped);
  RUN_TEST(test_shift_point);
  RUN_TEST(test_rpm_bar);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
