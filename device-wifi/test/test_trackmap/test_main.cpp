#include <unity.h>
#include "trackmap.h"

void setUp() {}
void tearDown() {}

void test_empty_map_has_no_points_and_cannot_project() {
  TrackMap m;
  int px = -1, py = -1;
  TEST_ASSERT_EQUAL_INT(0, m.count());
  TEST_ASSERT_FALSE(m.project(10, 10, 81, 61, px, py));
  TEST_ASSERT_FALSE(m.point(0, 81, 61, px, py));
}

void test_points_fill_buckets_and_repeat_does_not_grow() {
  TrackMap m;
  m.add(7, 0, 100, 100);
  m.add(7, 500, 200, 100);
  TEST_ASSERT_EQUAL_INT(2, m.count());
  m.add(7, 500, 205, 102);  // та же точка круга на следующем круге
  TEST_ASSERT_EQUAL_INT(2, m.count());
}

void test_ignores_samples_without_data() {
  TrackMap m;
  m.add(7, -1, 100, 100);    // позиция вне круга
  m.add(7, 1001, 100, 100);
  m.add(7, 300, 0, 0);       // игра не отдаёт координаты
  TEST_ASSERT_EQUAL_INT(0, m.count());
}

void test_projection_keeps_aspect_ratio_and_centres() {
  TrackMap m;
  m.add(7, 0, 0, 1);
  m.add(7, 250, 100, 0);
  m.add(7, 500, 100, 50);
  m.add(7, 750, 1, 50);
  int px, py;
  // Трасса 100×50 в области 81×61: масштаб 0.8, по вертикали поля по 10 пикселей.
  TEST_ASSERT_TRUE(m.project(0, 0, 81, 61, px, py));
  TEST_ASSERT_EQUAL_INT(0, px);
  TEST_ASSERT_EQUAL_INT(10, py);
  TEST_ASSERT_TRUE(m.project(100, 50, 81, 61, px, py));
  TEST_ASSERT_EQUAL_INT(80, px);
  TEST_ASSERT_EQUAL_INT(50, py);
  TEST_ASSERT_TRUE(m.project(50, 25, 81, 61, px, py));
  TEST_ASSERT_EQUAL_INT(40, px);
  TEST_ASSERT_EQUAL_INT(30, py);
}

void test_single_point_projects_to_centre() {
  TrackMap m;
  m.add(7, 100, 500, -300);
  int px, py;
  TEST_ASSERT_TRUE(m.project(500, -300, 81, 61, px, py));
  TEST_ASSERT_EQUAL_INT(40, px);
  TEST_ASSERT_EQUAL_INT(30, py);
}

void test_car_outside_recorded_track_is_clamped_to_area() {
  TrackMap m;
  m.add(7, 0, 0, 50);
  m.add(7, 500, 100, 0);
  int px, py;
  TEST_ASSERT_TRUE(m.project(5000, -5000, 81, 61, px, py));
  TEST_ASSERT_EQUAL_INT(80, px);
  TEST_ASSERT_EQUAL_INT(0, py);
}

void test_point_returns_stored_bucket_on_screen() {
  TrackMap m;
  m.add(7, 0, 0, 50);
  m.add(7, 500, 100, 0);
  int px, py;
  int first = 0;
  int mid = TrackMap::kBuckets / 2;
  TEST_ASSERT_TRUE(m.point(first, 81, 61, px, py));
  TEST_ASSERT_EQUAL_INT(0, px);
  TEST_ASSERT_TRUE(m.point(mid, 81, 61, px, py));
  TEST_ASSERT_EQUAL_INT(80, px);
  TEST_ASSERT_FALSE(m.point(1, 81, 61, px, py));
  TEST_ASSERT_FALSE(m.point(-1, 81, 61, px, py));
  TEST_ASSERT_FALSE(m.point(TrackMap::kBuckets, 81, 61, px, py));
}

void test_new_track_resets_the_map() {
  TrackMap m;
  m.add(7, 0, 5, 5);
  m.add(7, 250, 100, 0);
  m.add(7, 500, 100, 50);
  TEST_ASSERT_EQUAL_INT(3, m.count());
  m.add(8, 250, 1100, 900);  // другой идентификатор трассы
  TEST_ASSERT_EQUAL_INT(1, m.count());
  m.add(8, 500, 1200, 900);
  TEST_ASSERT_EQUAL_INT(2, m.count());
}

void test_huge_coordinates_do_not_overflow() {
  TrackMap m;
  m.add(7, 0, -2000000, 2000000);
  m.add(7, 500, 2000000, -2000000);
  int px, py;
  TEST_ASSERT_TRUE(m.project(0, 0, 81, 61, px, py));
  TEST_ASSERT_TRUE(px >= 0 && px <= 80);
  TEST_ASSERT_TRUE(py >= 0 && py <= 60);
}

static int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_empty_map_has_no_points_and_cannot_project);
  RUN_TEST(test_points_fill_buckets_and_repeat_does_not_grow);
  RUN_TEST(test_ignores_samples_without_data);
  RUN_TEST(test_projection_keeps_aspect_ratio_and_centres);
  RUN_TEST(test_single_point_projects_to_centre);
  RUN_TEST(test_car_outside_recorded_track_is_clamped_to_area);
  RUN_TEST(test_point_returns_stored_bucket_on_screen);
  RUN_TEST(test_new_track_resets_the_map);
  RUN_TEST(test_huge_coordinates_do_not_overflow);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
