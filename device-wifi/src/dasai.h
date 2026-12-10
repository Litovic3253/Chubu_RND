#pragma once
#include <stddef.h>
#include <stdint.h>

#include "dasaipack.h"
#include "gfx.h"

// Анимации Dasai из прошивки The Mochi (автор — Huy Không). Кадры лежат не в прошивке, а в наборе
// (dasaipack.h), который программа пишет в отдельный раздел флеша: только отмеченные пользователем.
// Кадр зависит только от времени с начала анимации, поэтому симулятор показывает их точно как плата.

// Набор, найденный при включении; негодный или пустой — анимаций Dasai нет.
bool dasaiBegin(const uint8_t* data, size_t size);
const DasaiPack& dasaiPack();
bool dasaiAvailable(int id);
// Длительность анимации в мс при скорости 100%; нет такой — 0.
uint32_t dasaiLength(int id);
// Кадр анимации id через t мс после её начала: 128x64, строки по 16 байт, старший бит слева; nullptr — нет.
const uint8_t* dasaiFrame(int id, uint32_t t);
// Нарисовать кадр анимации id через t мс после её начала.
void drawDasai(Gfx& d, int id, uint32_t t);
