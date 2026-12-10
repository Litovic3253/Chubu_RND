#pragma once
#include <stdint.h>

#include "devconfig.h"
#include "press.h"

void inputBegin(const DeviceConfig& c);
// Сенсор и кнопка BOOT работают как одна кнопка.
PressEvent inputPoll(uint32_t now);
