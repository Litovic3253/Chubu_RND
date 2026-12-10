#include "menu.h"

#include "theme.h"

void SettingsMenu::open(const DeviceSettings& current, const MenuOptions& options, uint32_t now) {
  open_ = true;
  editing_ = false;
  cursor_ = 0;
  emoCursor_ = 0;
  options_ = options;
  if (options_.rotations == 0) options_.rotations = 1;
  saved_ = pending_ = shown_ = current;
  lastAt_ = now;
}

uint8_t SettingsMenu::visibleCount() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < kMenuItems; i++) n += visible(i);
  return n;
}

uint8_t SettingsMenu::visibleIndex(uint8_t item) const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < item && i < kMenuItems; i++) n += visible(i);
  return n;
}

// 1..10 по кругу.
static uint8_t cycle10(uint8_t v, int dir) {
  int next = static_cast<int>(v) + dir;
  if (next > 10) next = 1;
  if (next < 1) next = 10;
  return static_cast<uint8_t>(next);
}

// Следующий разрешённый поворот по кругу.
static uint8_t cycleRotation(uint8_t v, uint8_t allowed, int dir) {
  for (int k = 1; k <= 4; k++) {
    int next = ((v + dir * k) % 4 + 4) % 4;
    if ((allowed >> next) & 1) return static_cast<uint8_t>(next);
  }
  return v;
}

// Следующий тип свечения в порядке меню (kThemeMenuOrder).
static uint8_t cycleColor(uint8_t v, int dir) {
  int at = 0;
  for (int i = 0; i < kThemeCount; i++) {
    if (kThemeMenuOrder[i] == v) at = i;
  }
  return kThemeMenuOrder[((at + dir) % kThemeCount + kThemeCount) % kThemeCount];
}

void SettingsMenu::step(int dir) {
  switch (cursor_) {
    case MENU_LED: shown_.led = !shown_.led; break;
    case MENU_SOUND: shown_.sound = !shown_.sound; break;
    case MENU_BRIGHTNESS: shown_.brightness = cycle10(shown_.brightness, dir); break;
    case MENU_MODE: shown_.invert = !shown_.invert; break;
    case MENU_VOLUME: shown_.volume = cycle10(shown_.volume, dir); break;
    case MENU_ROTATION: shown_.rotation = cycleRotation(shown_.rotation, options_.rotations, dir); break;
    case MENU_COLOR: shown_.color = cycleColor(shown_.color, dir); break;
    case MENU_LANG: shown_.lang = shown_.lang ? 0 : 1; break;
    default: break;
  }
}

MenuResult SettingsMenu::press(PressEvent e, uint32_t now) {
  if (!open_ || e == PressEvent::None) return MenuResult::None;
  lastAt_ = now;
  int dir = e == PressEvent::Double ? -1 : 1;
  if (inEmotions()) {
    int rows = options_.emotionCount + 1;  // эмоции и «Готово»
    if (e == PressEvent::Short || e == PressEvent::Double) {
      emoCursor_ = static_cast<uint8_t>((emoCursor_ + rows + dir) % rows);
      return MenuResult::Moved;
    }
    if (e != PressEvent::Long) return MenuResult::None;
    if (emoCursor_ >= options_.emotionCount) {  // «Готово»
      pending_.emotions = shown_.emotions;
      editing_ = false;
      return MenuResult::Moved;
    }
    shown_.emotions ^= 1ull << options_.emotions[emoCursor_];
    return MenuResult::Changed;
  }
  if (editing_) {
    if (e == PressEvent::Long) {
      pending_ = shown_;  // повторное удержание — значение пункта запомнено
      editing_ = false;
      return MenuResult::Moved;
    }
    if (e == PressEvent::Short || e == PressEvent::Double) {
      step(dir);
      return MenuResult::Changed;
    }
    return MenuResult::None;
  }
  if (e == PressEvent::Short || e == PressEvent::Double) {
    do {
      cursor_ = static_cast<uint8_t>((cursor_ + kMenuItems + dir) % kMenuItems);
    } while (!visible(cursor_));
    return MenuResult::Moved;
  }
  if (e != PressEvent::Long) return MenuResult::None;
  if (cursor_ == MENU_WIFI) {
    open_ = false;
    editing_ = false;
    shown_ = pending_;
    return MenuResult::Wifi;
  }
  if (cursor_ == MENU_SAVE) {
    open_ = false;
    shown_ = pending_;
    return MenuResult::Save;
  }
  if (cursor_ == MENU_BACK) {
    open_ = false;
    shown_ = saved_;
    return MenuResult::Cancel;
  }
  editing_ = true;
  emoCursor_ = 0;
  return MenuResult::Moved;
}

MenuResult SettingsMenu::tick(uint32_t now) {
  if (!open_ || now - lastAt_ < kMenuTimeoutMs) return MenuResult::None;
  open_ = false;
  editing_ = false;
  shown_ = saved_;
  return MenuResult::Cancel;
}
