#pragma once
#include <stdint.h>

#include "gfx.h"

// Надписи прошивки на экране (не подписи панелей — те повторяют панели SimHub) на английском
// или русском. Русский требует шрифтов с кириллицей.
enum Text : uint8_t {
  TXT_NO_EXTRA, TXT_UPDATE_FORMULA_IN, TXT_SIMHUB_MESSAGE_JS,
  TXT_NO_RIVALS, TXT_UPDATE_FORMULA_OR, TXT_NO_CARS_AROUND,
  TXT_NO_SECTORS, TXT_NO_SECTORS_HINT,
  TXT_NO_TRUCK, TXT_TRUCK_HINT1, TXT_TRUCK_HINT2,
  TXT_NO_PC, TXT_PC_HINT1, TXT_PC_HINT2,
  TXT_DRIVE_A_LAP, TXT_TO_DRAW_MAP,
  TXT_SOUND_ON, TXT_SOUND_OFF, TXT_BAD_DATA,
  // меню настроек (menu.h)
  TXT_MENU_TITLE, TXT_MENU_SOUND, TXT_MENU_BRIGHTNESS, TXT_MENU_MODE, TXT_MENU_VOLUME, TXT_MENU_SAVE, TXT_MENU_BACK, TXT_MENU_LED, TXT_MENU_WIFI,
  TXT_ON, TXT_OFF, TXT_NORMAL, TXT_NEGATIVE, TXT_MENU_HINT, TXT_MENU_EDIT_HINT, TXT_SAVED, TXT_CANCELED,
  TXT_MENU_ROTATION, TXT_MENU_COLOR, TXT_MENU_LANG, TXT_MENU_EMOTIONS, TXT_LANG_NAME, TXT_EMOTIONS_TITLE,
  TXT_EMOTIONS_HINT, TXT_DONE, TXT_RESTARTING,
  kTextCount
};

void textLanguage(uint8_t lang);  // LANG_EN или LANG_RU (look.h)
const char* text(Text id);
uint8_t textLang();
// Название типа свечения (theme.h) и эмоции (номер анимации Dasai) на языке надписей.
const char* colorName(uint8_t theme);
const char* emotionName(int id);
// Шрифты для надписей: мелкий (сообщения в несколько строк), крупный (всплывающая надпись) и
// заголовок. Для английского — прежние, для русского — с кириллицей.
const uint8_t* textFont();
const uint8_t* smallTextFont();  // самый мелкий: подпись на карте
const uint8_t* toastFont();
const uint8_t* titleFont();
