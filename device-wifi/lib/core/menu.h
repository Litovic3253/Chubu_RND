#pragma once
#include <stdint.h>

#include "press.h"

// Меню настроек на самом устройстве — одной сенсорной кнопкой.
//
//   удержание (меню закрыто)  — открыть меню;
//   касание / двойное касание — следующий / предыдущий пункт;
//   удержание на пункте       — пункт становится активным: касание / двойное касание меняют значение
//                               вперёд / назад, повторное удержание — запомнить значение пункта;
//   удержание на «Эмоциях»    — список эмоций: касание / двойное касание — следующая / предыдущая,
//                               удержание — включить или выключить, удержание на «Готово» — назад в меню;
//   удержание на «Сохранить»  — записать всё в память платы и выйти;
//   удержание на «Назад»      — вернуть всё как было при открытии и выйти;
//   30 с без касаний          — как «Назад».
// Пока меню открыто, изменения сразу видны и слышны (shown()), но в память не пишутся (поворот
// экрана — только после «Сохранить», с перезапуском).
// Те же настройки меняются и с ПК: #LOOK (яркость, негатив, язык), #SOUND (громкость, звук),
// #CFG2 (поворот, цвет), #EMOMASK (эмоции).

enum MenuItem : uint8_t {
  MENU_SOUND, MENU_BRIGHTNESS, MENU_MODE, MENU_VOLUME, MENU_ROTATION, MENU_COLOR, MENU_LANG, MENU_EMOTIONS,
  MENU_SAVE, MENU_BACK, MENU_LED, MENU_WIFI, kMenuItems
};

struct DeviceSettings {
  bool sound;          // звук включён
  uint8_t brightness;  // 1..10
  bool invert;         // негатив
  uint8_t volume;      // 1..10
  uint8_t rotation;    // поворот экрана в четвертях оборота (0..3)
  uint8_t color;       // тип свечения цветного экрана (theme.h)
  uint8_t lang;        // LANG_EN / LANG_RU (look.h)
  uint64_t emotions;   // бит i — эмоция i включена (выпадает сама)
  bool led;
};

// Что умеет это устройство.
struct MenuOptions {
  bool colour;              // цветной экран: есть пункт «Цвет»
  uint8_t rotations;        // какие повороты можно: бит i — i четвертей оборота
  const uint8_t* emotions;  // номера эмоций в разделе «Эмоции» (какие есть на плате)
  uint8_t emotionCount;
  bool ledAvailable;
};

enum class MenuResult : uint8_t {
  None,     // ничего не изменилось
  Moved,    // курсор или режим правки — перерисовать
  Changed,  // поменялось значение — применить shown() на время
  Save,     // записать shown() и закрыть
  Cancel,   // вернуть saved() и закрыть
  Wifi,     // открыть настройки Wi-Fi и закрыть
};

static const uint32_t kMenuTimeoutMs = 30000;

class SettingsMenu {
 public:
  void open(const DeviceSettings& current, const MenuOptions& options, uint32_t now);
  bool isOpen() const { return open_; }
  MenuResult press(PressEvent e, uint32_t now);
  // Вызывать на каждом проходе цикла: долго без касаний — Cancel.
  MenuResult tick(uint32_t now);

  uint8_t cursor() const { return cursor_; }
  bool editing() const { return editing_; }
  bool visible(uint8_t item) const { return item < kMenuItems && (item != MENU_LED || options_.ledAvailable) && (item != MENU_COLOR || options_.colour); }
  uint8_t visibleCount() const;
  uint8_t visibleIndex(uint8_t item) const;  // номер пункта среди видимых
  // Раздел «Эмоции» открыт; строка курсора: 0..emotionCount-1 — эмоция, emotionCount — «Готово».
  bool inEmotions() const { return editing_ && cursor_ == MENU_EMOTIONS; }
  uint8_t emotionCursor() const { return emoCursor_; }
  const MenuOptions& options() const { return options_; }
  bool emotionOn(uint8_t row) const { return row < options_.emotionCount && ((shown_.emotions >> options_.emotions[row]) & 1); }
  const DeviceSettings& shown() const { return shown_; }  // что видно сейчас (с правкой пункта)
  const DeviceSettings& saved() const { return saved_; }  // как было при открытии

 private:
  void step(int dir);  // изменить значение активного пункта

  bool open_ = false;
  bool editing_ = false;
  uint8_t cursor_ = 0;
  uint8_t emoCursor_ = 0;
  MenuOptions options_{};
  DeviceSettings saved_{};
  DeviceSettings pending_{};  // подтверждённые удержанием значения пунктов
  DeviceSettings shown_{};    // pending_ и правка активного пункта
  uint32_t lastAt_ = 0;
};
