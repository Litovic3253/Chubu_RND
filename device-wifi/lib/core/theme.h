#pragma once
#include <stddef.h>
#include <stdint.h>

// Цвета цветных экранов. Кадр рисуется «красками» (Ink) — ролями, а не цветами; какой цвет у
// каждой краски, определяет тип свечения (theme):
//   0..5, 8..15 — одноцветные: все краски одного цвета (белый, жёлто-оранжевый, зелёный, голубой,
//   красный, жёлтый; чёрный — на белом фоне, красно-оранжевый, оранжевый, жёлто-зелёный, синий,
//   сине-фиолетовый, фиолетовый, красно-фиолетовый);
//   THEME_SIMHUB — у каждой панели свои цвета, близкие к панели SimHub, с которой она сделана;
//   THEME_CUSTOM — своя палитра, одна на все панели.

enum Ink : uint8_t {
  INK_VALUE = 0,  // значения и крупные цифры
  INK_LABEL,      // мелкие подписи
  INK_FRAME,      // рамки, линии, шкалы
  INK_ACCENT,     // главное на панели: передача, плашки, шапки таблиц, метка на карте
  INK_BAR,        // заполнение шкал
  INK_NEEDLE,     // стрелки приборов
  INK_GOOD,       // зелёный: быстрее лучшего круга, начало ряда шифт-огней
  INK_WARN,       // жёлтый
  INK_BAD,        // красный: медленнее, красная зона, отсечка
  INK_INFO,       // синий
  INK_DIM,        // приглушённый: погашенные огни
  kInkCount
};

const uint8_t kMonoThemes = 6;  // прежние одноцветные 0..5; новые одноцветные — с THEME_BLACK
const uint8_t THEME_SIMHUB = 6;
const uint8_t THEME_CUSTOM = 7;
// Добавлены позже (номера прежних не меняются): чёрный — чёрное на белом фоне; остальные — цвета круга.
const uint8_t THEME_BLACK = 8;
const uint8_t kThemeCount = 16;

// Одноцветный тип: все краски одного цвета (все, кроме «как в SimHub» и «своей»).
inline bool themeMono(uint8_t theme) { return theme != THEME_SIMHUB && theme != THEME_CUSTOM; }
// Тип рисует тёмным по светлому: кадр выводится наоборот (чёрный).
inline bool themeInverted(uint8_t theme) { return theme == THEME_BLACK; }
// Порядок типов в меню устройства: белый, чёрный, цвета по кругу от красного, потом цветные.
static const uint8_t kThemeMenuOrder[kThemeCount] = {0, 8, 4, 9, 10, 1, 5, 11, 2, 3, 12, 13, 14, 15, 6, 7};

// Цвета красок (RGB565) для типа свечения и страницы. page < 0 — кадр без страницы (глазки, надписи).
void themePalette(uint8_t theme, int page, uint16_t out[kInkCount]);

// Своя палитра (THEME_CUSTOM): пять цветов RGB 0xRRGGBB — значения, подписи, рамки, акцент, шкалы.
// Задаётся с ПК: "#PALETTE?" -> "PALETTE;RRGGBB;RRGGBB;RRGGBB;RRGGBB;RRGGBB", "#PALETTE;…" — записать.
static const int kPaletteColours = 5;
void defaultPalette(uint32_t out[kPaletteColours]);
void themeSetPalette(const uint32_t rgb[kPaletteColours]);
bool parsePalette(const char* line, uint32_t out[kPaletteColours]);  // "#PALETTE;…"
void formatPalette(const uint32_t rgb[kPaletteColours], char* buf, size_t n);  // "RRGGBB;…"

// Краска i-го огня из count в ряду шифт-огней: зелёные, к концу жёлтые и красные.
uint8_t lightInk(int i, int count);
// Краска отрыва от лучшего круга: быстрее — зелёный, медленнее — красный.
uint8_t deltaInk(int32_t deltaMs);