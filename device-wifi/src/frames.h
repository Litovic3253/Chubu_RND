#pragma once
#include <Arduino.h>

// Кадры 128x64 для страницы из картинок: от нулевых оборотов (первый) до отсечки (последний).
// Формат image2cpp: строки сверху вниз, 16 байт на строку, старший бит — левый пиксель.
// Данные лежат в frames.cpp, который генерирует tools/gen_frames.py.
extern const int kFrameCount;
extern const uint8_t* const kFrames[];
