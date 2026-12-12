#include "texts.h"

#include "look.h"

static uint8_t lang = LANG_EN;

// Строки в UTF-8; на экране каждая не шире 21 знака мелкого шрифта.
static const char* const kText[kTextCount][2] = {
    {"NO EXTRA DATA", "НЕТ ДАННЫХ"},
    {"update formula in", "обновите формулу"},
    {"SimHub: message.js", "в SimHub: message.js"},
    {"NO RIVAL DATA", "НЕТ СОПЕРНИКОВ"},
    {"update formula or", "обновите формулу"},
    {"no cars around", "или рядом никого"},
    {"NO SECTOR DATA", "НЕТ СЕКТОРОВ"},
    {"game has no sectors", "в игре их нет"},
    {"NO TRUCK DATA", "НЕТ ДАННЫХ ГРУЗОВИКА"},
    {"for Euro Truck and", "только для Euro Truck"},
    {"American Truck Sim", "и American Truck Sim"},
    {"NO PC DATA", "НЕТ ДАННЫХ ПК"},
    {"enable System Info", "включите плагин"},
    {"plugin in SimHub", "System Info в SimHub"},
    {"DRIVE A LAP", "ПРОЕДЬТЕ КРУГ"},
    {"TO DRAW MAP", "ДЛЯ КАРТЫ"},
    {"BEEP ON", "ЗВУК ВКЛ"},
    {"BEEP OFF", "ЗВУК ВЫКЛ"},
    {"BAD DATA", "НЕ ТЕ ДАННЫЕ"},
    {"SETTINGS", "НАСТРОЙКИ"},
    {"Sound", "Звук"},
    {"Brightness", "Яркость"},
    {"Mode", "Режим"},
    {"Volume", "Громкость"},
    {"Save", "Сохранить"},
    {"Back", "Назад"},
    {"LED", "Светодиод"},
    {"Wi-Fi", "Wi-Fi"},
    {"ON", "ВКЛ"},
    {"OFF", "ВЫКЛ"},
    {"NORMAL", "ОБЫЧНЫЙ"},
    {"NEGATIVE", "НЕГАТИВ"},
    {"tap: next  hold: pick", "касание-далее держ-выбор"},
    {"tap: change  hold: OK", "касание-менять держ-ОК"},
    {"SAVED", "СОХРАНЕНО"},
    {"CANCELED", "ОТМЕНЕНО"},
    {"Rotation", "Поворот"},
    {"Colour", "Цвет"},
    {"Language", "Язык"},
    {"Emotions", "Эмоции"},
    {"ENGLISH", "РУССКИЙ"},
    {"EMOTIONS", "ЭМОЦИИ"},
    {"hold: on/off", "держ-вкл/выкл"},
    {"Done", "Готово"},
    {"RESTARTING", "ПЕРЕЗАПУСК"},
};

// Типы свечения по номеру (theme.h).
static const char* const kColor[16][2] = {
    {"WHITE", "БЕЛЫЙ"},          {"YELLOW-ORANGE", "ЖЁЛТО-ОРАНЖЕВЫЙ"}, {"GREEN", "ЗЕЛЁНЫЙ"},
    {"CYAN", "ГОЛУБОЙ"},         {"RED", "КРАСНЫЙ"},                   {"YELLOW", "ЖЁЛТЫЙ"},
    {"AS IN SIMHUB", "КАК В SIMHUB"}, {"MY PALETTE", "СВОЯ ПАЛИТРА"},  {"BLACK", "ЧЁРНЫЙ"},
    {"RED-ORANGE", "КРАСНО-ОРАНЖЕВЫЙ"}, {"ORANGE", "ОРАНЖЕВЫЙ"},       {"YELLOW-GREEN", "ЖЁЛТО-ЗЕЛЁНЫЙ"},
    {"BLUE", "СИНИЙ"},           {"BLUE-VIOLET", "СИНЕ-ФИОЛЕТОВЫЙ"},   {"VIOLET", "ФИОЛЕТОВЫЙ"},
    {"RED-VIOLET", "КРАСНО-ФИОЛЕТОВЫЙ"},
};

// Эмоции — номера анимаций Dasai, в том же порядке, что в программе на ПК (app/src/core/dasai.ts).
static const char* const kEmotion[64][2] = {
    {"Angry", "Злюка"},
    {"Glare", "Сердитый взгляд"},
    {"Bee", "Пчела"},
    {"Cry", "Плач"},
    {"Flood of tears", "Слёзы ручьём"},
    {"Smirk", "Презрительная усмешка"},
    {"Dizzy", "Головокружение"},
    {"Kawaichi", "Kawaichi"},
    {"Kana", "Кана"},
    {"Normal eyes", "Обычные глазки"},
    {"Traffic light", "Светофор"},
    {"High beam", "Дальний свет"},
    {"Little devil", "Чертёнок"},
    {"Demon", "Демон"},
    {"Devil eyes", "Дьявольские глаза"},
    {"Distracted", "Отвлёкся"},
    {"Egg", "Яйцо"},
    {"Rage", "Гнев"},
    {"Yakura", "Якура"},
    {"Handsome", "Красавчик"},
    {"Happiness", "Счастье"},
    {"Sneeze", "Чих"},
    {"Big sneeze", "Сильный чих"},
    {"Hehe", "Хе-хе"},
    {"Konnichiwa", "Конничива"},
    {"Keep it up!", "Так держать!"},
    {"Teasing", "Дразнилка"},
    {"Love", "Любовь"},
    {"Hearts", "Сердечки"},
    {"Mochi", "Mochi"},
    {"MochiDoo", "MochiDoo"},
    {"Music", "Музыка"},
    {"Neon", "Неон"},
    {"Flash", "Вспышка"},
    {"Squint", "Прищур"},
    {"Look right", "Взгляд вправо"},
    {"Look left", "Взгляд влево"},
    {"Look down", "Взгляд вниз"},
    {"Police", "Полиция"},
    {"Ping-pong", "Пинг-понг"},
    {"Rain", "Дождь"},
    {"Sakura", "Сакура"},
    {"Samurai", "Самурай"},
    {"Scared", "Испуг"},
    {"Sleepy", "Сонливость"},
    {"Smile", "Улыбка"},
    {"Speed", "Скорость"},
    {"Stars", "Звёзды"},
    {"Water gun", "Водяной пистолет"},
    {"Water gun 2", "Водяной пистолет 2"},
    {"Sushi", "Суши"},
    {"Turbo", "Турбо"},
    {"Lasso", "Лассо"},
    {"Shrink", "Уменьшение"},
    {"Up and down", "Вверх-вниз"},
    {"UwU", "UwU"},
    {"Wheels", "Колёса"},
    {"Exhaust", "Выхлоп"},
    {"Backfire", "Огонь из выхлопа"},
    {"Speed 2", "Скорость 2"},
    {"Yelling", "Крик"},
    {"Car", "Машина"},
    {"Tokyo-Osaka", "Токио-Осака"},  // длинного тире в шрифте нет
    {"Speed 3", "Скорость 3"},
};

void textLanguage(uint8_t l) { lang = l == LANG_RU ? LANG_RU : LANG_EN; }

const char* text(Text id) { return id < kTextCount ? kText[id][lang] : ""; }

uint8_t textLang() { return lang; }

const char* colorName(uint8_t theme) { return theme < 16 ? kColor[theme][lang] : "?"; }

const char* emotionName(int id) { return id >= 0 && id < 64 ? kEmotion[id][lang] : "?"; }

const uint8_t* textFont() { return lang == LANG_RU ? u8g2_font_6x12_t_cyrillic : u8g2_font_6x10_tr; }
const uint8_t* smallTextFont() { return lang == LANG_RU ? u8g2_font_5x7_t_cyrillic : u8g2_font_5x7_tr; }
const uint8_t* toastFont() { return lang == LANG_RU ? u8g2_font_10x20_t_cyrillic : u8g2_font_logisoso16_tr; }
const uint8_t* titleFont() { return lang == LANG_RU ? u8g2_font_9x15_t_cyrillic : u8g2_font_7x14B_tr; }

