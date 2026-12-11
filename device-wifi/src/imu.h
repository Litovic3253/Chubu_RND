#pragma once
#include <Preferences.h>
#include "devconfig.h"
#include "look.h"

void imuBegin(Preferences& prefs, const DeviceConfig& board, const SoundConfig& sound);
bool imuCommand(const char* line, Preferences& prefs, const DeviceConfig& board, const SoundConfig& sound);
bool imuPinsCompatible(const DeviceConfig& board, const SoundConfig& sound);
bool imuCalibrate();
const char* imuStatus();
int imuPoll(uint32_t now);

