#pragma once
#include <stdint.h>

enum MotionEvent { MotionNone = -1, Accelerate, Brake, TurnLeft, TurnRight };

struct MotionSample {
  float ax, ay, az; // g, sensor axes
  float gx, gy, gz; // degrees/second
};

// At 50 Hz. The origin is the stationary car with the wheel centered.
class MotionDetector {
 public:
  bool ready() const { return samples_ >= 50; }
  MotionEvent update(const MotionSample& s, bool wheel, float dt);
 private:
  unsigned samples_ = 0;
  float restAccel_ = 0, restX_ = 0, restY_ = 0, bias_ = 0;
  float previousAccel_ = 0, accel_ = 0, turn_ = 0;
  struct Gate {
    int active = 0, candidate = 0;
    float duration = 0;
    int update(float value, float threshold, float dt);
  } longitudinal_, lateral_;
};

