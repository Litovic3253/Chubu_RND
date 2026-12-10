#include "motion.h"
#include <math.h>

int MotionDetector::Gate::update(float value, float threshold, float dt) {
  if (fabsf(value) < threshold * 0.55f) active = 0;
  int direction = value > threshold ? 1 : value < -threshold ? -1 : 0;
  if (direction != candidate) { candidate = direction; duration = 0; }
  duration += dt;
  if (direction && direction != active && duration >= 0.12f) {
    active = direction;
    return direction;
  }
  return 0;
}

MotionEvent MotionDetector::update(const MotionSample& s, bool wheel, float dt) {
  // Flat mount: +X forward, +Z up. Wheel mount: +Z towards driver.
  float forward = wheel ? -s.az : s.ax;
  float norm2 = s.ax*s.ax + s.ay*s.ay + s.az*s.az;
  if (!ready()) {
    if (norm2 < 0.85f || norm2 > 1.15f || fabsf(s.gx)>5 || fabsf(s.gy)>5 || fabsf(s.gz)>5 ||
        (samples_ && fabsf(forward - previousAccel_) > 0.035f)) {
      samples_ = 0;
      restAccel_ = restX_ = restY_ = bias_ = 0;
      return MotionNone;
    }
    previousAccel_ = forward;
    restAccel_ += forward / 50;
    restX_ += s.ax / 50;
    restY_ += s.ay / 50;
    bias_ += s.gz / 50;
    ++samples_;
    return MotionNone;
  }
  float blend = dt / (0.08f + dt);
  accel_ += blend * (forward - restAccel_ - accel_);
  float yaw = s.gz - bias_;
  if (wheel) {
    turn_ += yaw * dt;
    // Gravity corrects gyro drift; compare modulo one turn to preserve multi-turn steering.
    if (norm2 > 0.9f && norm2 < 1.1f && s.ax*s.ax+s.ay*s.ay > 0.25f) {
      float measured = atan2f(s.ax*restY_ - s.ay*restX_, s.ax*restX_ + s.ay*restY_) * 57.29578f;
      turn_ += remainderf(measured - turn_, 360.f) * dt / (2.f + dt);
    }
  } else {
    turn_ += blend * (yaw - turn_);
  }
  int turn = lateral_.update(turn_, wheel ? 18.f : 10.f, dt);
  int acceleration = longitudinal_.update(accel_, 0.13f, dt);
  if (turn) return turn > 0 ? TurnLeft : TurnRight;
  if (acceleration) return acceleration > 0 ? Accelerate : Brake;
  return MotionNone;
}

