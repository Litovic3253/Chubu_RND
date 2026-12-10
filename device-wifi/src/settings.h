#pragma once
#include <Preferences.h>

#include "devconfig.h"

// Читает настройки платы из памяти; если их ещё не задавали — значения по умолчанию.
// Настройки, записанные прошивкой, которая знала только OLED, читаются как есть.
DeviceConfig loadDeviceConfig(Preferences& prefs);
void saveDeviceConfig(Preferences& prefs, const DeviceConfig& c);
// Печатает "<tag>;поля" в формате строки "#CFG2" или, при legacy, прежней "#CFG".
void printDeviceConfig(const char* tag, const DeviceConfig& c, bool legacy);