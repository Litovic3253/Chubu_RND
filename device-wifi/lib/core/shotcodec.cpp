#include "shotcodec.h"

static const uint16_t kMaxRun = 271;

void ShotEncoder::flush() {
  if (run_ == 0) return;
  if (run_ < 16) {
    emit_(static_cast<uint8_t>(value_ << 4 | run_), ctx_);
  } else {
    emit_(static_cast<uint8_t>(value_ << 4), ctx_);
    emit_(static_cast<uint8_t>(run_ - 16), ctx_);
  }
  run_ = 0;
}

void ShotEncoder::put(uint8_t value) {
  value &= 0x0F;
  if (run_ > 0 && (value != value_ || run_ == kMaxRun)) flush();
  value_ = value;
  run_++;
}

void ShotEncoder::finish() { flush(); }