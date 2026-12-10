#pragma once
#include <stddef.h>
#include <stdint.h>

#include "screen.h"
#include "theme.h"

const int8_t kPinNone = -1;
// Сколько типов свечения у цветных экранов: одноцветные и цветные (theme.h).
const uint8_t kColorCount = kThemeCount;

// Что к чему подключено. Задаётся с ПК строкой "#CFG2;..." и хранится в памяти платы.
struct DeviceConfig {
  uint8_t display;   // DisplayKind
  uint8_t rotation;  // четверти оборота, 0..3
  int8_t sda, scl;   // OLED, шина I2C
  int8_t sck, mosi;  // цветной экран, шина SPI
  int8_t cs;         // kPinNone — у модуля нет вывода CS
  int8_t dc;
  int8_t rst;        // kPinNone — сброс не подключён
  int8_t bl;         // kPinNone — подсветка подключена к питанию
  int8_t touch;      // kPinNone — сенсора нет
  bool touchActiveHigh;
  int8_t buzzer;     // kPinNone — пищалки нет
  uint8_t color;     // тип свечения цветного экрана, 0..kColorCount-1 (theme.h)
  int8_t led;
};

// Принимает оба формата; при ошибке out не меняется.
//   "#CFG2;DISPLAY;ROT;SDA;SCL;SCK;MOSI;CS;DC;RST;BL;TOUCH;TOUCH_HIGH;BUZZER;COLOR"
//   "#CFG;SDA;SCL;TOUCH;TOUCH_HIGH;BUZZER;ROT180;SH1106" — прежний, только для OLED: пины SPI и
//     цвет в out остаются как были.
// Пины: 0..8, 10, 20, 21 (9 — кнопка BOOT, 18/19 — USB, 11..17 — флеш). Обязательны пины шины
// выбранного экрана (I2C: SDA и SCL; SPI: SCK, MOSI и DC); они, сенсор и пищалка — все разные.
// Пины другой шины хранятся как есть и на совпадения не проверяются.
bool parseConfig(const char* line, DeviceConfig& out);

// Поля настроек через ';' в порядке строки "#CFG2" (без префикса). Буфер не меньше 64 байт.
void formatConfig(const DeviceConfig& c, char* buf, size_t n);
// То же в порядке прежней строки "#CFG" — для программ, которые нового формата не знают.
void formatLegacyConfig(const DeviceConfig& c, char* buf, size_t n);