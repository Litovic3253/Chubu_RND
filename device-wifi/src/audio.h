#pragma once
#include <stdint.h>

#include "dasaipack.h"
#include "devconfig.h"
#include "look.h"

// Звук: мелодии (melody.h) на пищалку или на усилитель I2S, не задерживая цикл.

// Запускает выбранный вывод; повторный вызов перенастраивает его на лету.
void audioBegin(const DeviceConfig& board, const SoundConfig& sound);
// Начинает мелодию. false — строка испорчена (тогда ничего не играет).
bool audioPlay(const char* melody);
void audioStop();
// Звук анимации Dasai: PCM — только на усилитель I2S, мелодия — на любой вывод. Данные не копируются
// (лежат в наборе во флеше). false — этим выводом не сыграть.
bool audioPlayClip(const DasaiSound& clip);
// Вызывать на каждом проходе цикла.
void audioUpdate(uint32_t nowMs);
// Currently driven output frequency for USB diagnostics (zero during a rest).
uint16_t audioFrequency();
