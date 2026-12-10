#include "press.h"

static const uint32_t kDebounceMs = 30;
static const uint32_t kLongPressMs = 1500;
static const uint32_t kMultiTapWindowMs = 500;

PressEvent PressDetector::update(bool raw, uint32_t nowMs) {
  if (!armed_) {
    if (raw) return PressEvent::None;
    armed_ = true;
  }
  if (raw != lastRaw_) {
    lastRaw_ = raw;
    changedAt_ = nowMs;
  }
  if (raw != stable_ && nowMs - changedAt_ >= kDebounceMs) {
    stable_ = raw;
    if (stable_) {
      downAt_ = nowMs;
      longFired_ = false;
    } else if (!longFired_) {
      releasedAt_ = nowMs;
      if (++taps_ == 3) {
        taps_ = 0;
        return PressEvent::Triple;
      }
    }
  }
  if (stable_ && !longFired_ && nowMs - downAt_ >= kLongPressMs) {
    longFired_ = true;
    taps_ = 0;
    return PressEvent::Long;
  }
  // Серия закончилась, только если палец не на сенсоре и окно истекло.
  if (taps_ > 0 && !stable_ && !lastRaw_ && nowMs - releasedAt_ >= kMultiTapWindowMs) {
    PressEvent ev = taps_ == 2 ? PressEvent::Double : PressEvent::Short;
    taps_ = 0;
    return ev;
  }
  return PressEvent::None;
}
