#include "format.h"

#include <stdio.h>

static const int32_t kShiftPercent = 95;
static const int32_t kDeltaLimitMs = 99999;

void formatLapTime(int32_t ms, char* buf, size_t n) {
  if (ms <= 0) {
    snprintf(buf, n, "--:--.---");
    return;
  }
  long minutes = ms / 60000;
  long seconds = (ms / 1000) % 60;
  long millis = ms % 1000;
  snprintf(buf, n, "%ld:%02ld.%03ld", minutes, seconds, millis);
}

void formatDelta(int32_t ms, char* buf, size_t n) {
  char sign = ms < 0 ? '-' : '+';
  int32_t a = ms < 0 ? -ms : ms;
  if (a > kDeltaLimitMs) a = kDeltaLimitMs;
  snprintf(buf, n, "%c%ld.%03ld", sign, static_cast<long>(a / 1000), static_cast<long>(a % 1000));
}

bool isShiftPoint(int32_t rpm, int32_t maxRpm) {
  if (maxRpm <= 0) return false;
  return static_cast<int64_t>(rpm) * 100 >= static_cast<int64_t>(maxRpm) * kShiftPercent;
}

int shiftLightCount(int32_t rpm, int32_t maxRpm, int count) {
  static const int64_t kFirstLightPercent = 60;
  if (maxRpm <= 0) return 0;
  int64_t above = static_cast<int64_t>(rpm) * 100 - static_cast<int64_t>(maxRpm) * kFirstLightPercent;
  int64_t span = static_cast<int64_t>(maxRpm) * (kShiftPercent - kFirstLightPercent);
  if (above <= 0) return 0;
  if (above >= span) return count;
  return static_cast<int>(above * count / span);
}

int32_t tachScaleMax(int32_t maxRpm) {
  static const int32_t kClusterMax = 10000, kStep = 2000;
  if (maxRpm <= kClusterMax) return kClusterMax;
  return (maxRpm + kStep - 1) / kStep * kStep;
}

int frameForRpm(int32_t rpm, int32_t maxRpm, int count) {
  if (count <= 1 || maxRpm <= 0 || rpm <= 0) return 0;
  int64_t last = count - 1;
  int64_t frame = static_cast<int64_t>(rpm) * 100 * last / (static_cast<int64_t>(maxRpm) * kShiftPercent);
  return static_cast<int>(frame > last ? last : frame);
}

int deltaBarPixels(int32_t deltaMs, int32_t rangeMs, int halfWidth) {
  if (rangeMs <= 0) return 0;
  if (deltaMs > rangeMs) deltaMs = rangeMs;
  if (deltaMs < -rangeMs) deltaMs = -rangeMs;
  return static_cast<int>(static_cast<int64_t>(deltaMs) * halfWidth / rangeMs);
}

int rpmBarWidth(int32_t rpm, int32_t maxRpm, int fullWidth) {
  if (maxRpm <= 0 || rpm <= 0) return 0;
  if (rpm >= maxRpm) return fullWidth;
  return static_cast<int>(static_cast<int64_t>(rpm) * fullWidth / maxRpm);
}
