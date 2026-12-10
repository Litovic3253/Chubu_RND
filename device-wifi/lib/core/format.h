#pragma once
#include <stddef.h>
#include <stdint.h>

// "1:23.412"; при ms <= 0 — "--:--.---". Буфер не меньше 12 байт.
void formatLapTime(int32_t ms, char* buf, size_t n);
// "+0.312" / "-1.204", ограничено ±99.999. Буфер не меньше 8 байт.
void formatDelta(int32_t ms, char* buf, size_t n);
// true при rpm >= 95% от maxRpm; при maxRpm <= 0 всегда false.
bool isShiftPoint(int32_t rpm, int32_t maxRpm);
// Ширина заполнения полоски оборотов, 0..fullWidth.
int rpmBarWidth(int32_t rpm, int32_t maxRpm, int fullWidth);
// Сколько шифт-индикаторов из count горит: 0 до 60% оборотов, все — с 95% (шифт-пойнт).
int shiftLightCount(int32_t rpm, int32_t maxRpm, int count);
// Верх шкалы стрелочного тахометра: 10000, как на настоящей приборке, а для моторов,
// которые крутятся выше, — ближайшее кратное 2000 сверху.
int32_t tachScaleMax(int32_t maxRpm);
// Номер кадра анимации по оборотам: 0 при нуле, count-1 — с шифт-пойнта (95%), между ними
// равномерно. Без известных оборотов отсечки — всегда 0.
int frameForRpm(int32_t rpm, int32_t maxRpm, int count);
// Длина полосы дельты в пикселях со знаком: ±rangeMs соответствует ±halfWidth, дальше обрезается.
int deltaBarPixels(int32_t deltaMs, int32_t rangeMs, int halfWidth);
