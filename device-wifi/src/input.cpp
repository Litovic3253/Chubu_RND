#include "input.h"

#include <Arduino.h>

#include "config.h"

static PressDetector detector;
static int8_t touchPin = kPinNone;
static bool touchActiveHigh = true;

void inputBegin(const DeviceConfig& c) {
  touchPin = c.touch;
  touchActiveHigh = c.touchActiveHigh;
  if (touchPin != kPinNone) pinMode(touchPin, touchActiveHigh ? INPUT_PULLDOWN : INPUT_PULLUP);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
}

PressEvent inputPoll(uint32_t now) {
  bool touch = touchPin != kPinNone && digitalRead(touchPin) == (touchActiveHigh ? HIGH : LOW);
  bool button = digitalRead(PIN_BUTTON) == LOW;
  return detector.update(touch || button, now);
}
