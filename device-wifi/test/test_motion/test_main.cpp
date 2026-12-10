#include <unity.h>
#include <math.h>
#include "motion.h"

void setUp() {}
void tearDown() {}

static MotionEvent hold(MotionDetector& d, MotionSample s, bool wheel, int samples) {
  MotionEvent last = MotionNone;
  for (int i = 0; i < samples; i++) {
    MotionEvent event = d.update(s, wheel, .02f);
    if (event != MotionNone) {
      TEST_ASSERT_EQUAL_INT(MotionNone, last); // sustained motion triggers once
      last = event;
    }
  }
  return last;
}

void fixed_mount_events() {
  MotionDetector d;
  MotionSample s = {0,0,1,0,0,0};
  hold(d,s,false,50);
  TEST_ASSERT_TRUE(d.ready());
  s.ax = .25f; TEST_ASSERT_EQUAL_INT(Accelerate, hold(d,s,false,40));
  s.ax = -.25f; TEST_ASSERT_EQUAL_INT(Brake, hold(d,s,false,40));
  s.ax = 0; s.gz = 20; TEST_ASSERT_EQUAL_INT(TurnLeft, hold(d,s,false,40));
  s.gz = -20; TEST_ASSERT_EQUAL_INT(TurnRight, hold(d,s,false,40));
}

void wheel_position_and_return() {
  MotionDetector d;
  MotionSample s = {0,1,0,0,0,0};
  hold(d,s,true,50);
  float angle = 0;
  for (int leg=0; leg<3; ++leg) {
    s.gz = leg == 0 ? 50 : -50;
    int count = 0;
    for (int i=0;i<45;i++) {
      angle += s.gz * .02f;
      s.ax = sinf(angle * .0174533f); s.ay = cosf(angle * .0174533f);
      MotionEvent event = d.update(s,true,.02f);
      if (event != MotionNone) {
        TEST_ASSERT_EQUAL_INT(leg == 0 ? TurnLeft : TurnRight, event);
        count++;
      }
    }
    TEST_ASSERT_EQUAL_INT(leg == 1 ? 0 : 1, count);
  }
  s.gz = 0; s.az = -.25f; TEST_ASSERT_EQUAL_INT(Accelerate, hold(d,s,true,40));
  s.az = .25f; TEST_ASSERT_EQUAL_INT(Brake, hold(d,s,true,40));
}

void rejects_moving_calibration_and_short_shock() {
  MotionDetector d;
  MotionSample s = {0,0,1,0,0,30};
  hold(d,s,false,60); TEST_ASSERT_FALSE(d.ready());
  s.gz = 1; hold(d,s,false,60); TEST_ASSERT_TRUE(d.ready());
  s.ax = .7f; TEST_ASSERT_EQUAL_INT(MotionNone, hold(d,s,false,1));
  s.ax = 0; TEST_ASSERT_EQUAL_INT(MotionNone, hold(d,s,false,40));
}

static int tests() {
  UNITY_BEGIN();
  RUN_TEST(fixed_mount_events);
  RUN_TEST(wheel_position_and_return);
  RUN_TEST(rejects_moving_calibration_and_short_shock);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); tests(); }
void loop() {}
#else
int main() { return tests(); }
#endif

