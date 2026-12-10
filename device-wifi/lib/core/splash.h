#pragma once
#include <stddef.h>
#include <stdint.h>

// Заставка при включении: слово (например, марка машины) и/или логотип плавно появляются на экране
// под мелодию, держатся и уступают место глазкам или приборке. Задаётся с ПК:
//   "#SPLASH?"  — "SPLASH;вкл;способ;появление мс;плавность;держать мс;шрифт;что показывать;
//                  способ логотипа;появление логотипа мс;держать логотип мс;слово"
//   "#SPLASH;…" — записать в том же виде (слово — до конца строки). Прежний вид, с пятью числами
//                 перед словом (до шрифтов и логотипа), тоже принимается.
//   "#SPLASH!"  — показать заставку сейчас (посмотреть, как получилось)
// Логотип — картинка 128x64, 1 бит на точку (kLogoBytes байт: строки сверху вниз, в строке 16 байт,
// старший бит — левая точка). Команды:
//   "#LOGO?"             — "LOGO;есть 0|1;crc32"
//   "#LOGO;смещение;hex" — кусок картинки в черновик (kLogoChunk байт за раз)
//   "#LOGO!;crc32"       — черновик целиком пришёл: проверить crc32 и запомнить; "LOGO OK;crc32"
//   "#LOGO?;смещение"    — "LOGO;смещение;hex" — кусок записанной картинки
//   "#LOGO-"             — стереть логотип

enum SplashEffect : uint8_t {
  SPLASH_FADE,     // проявляется целиком: точки появляются постепенно, на OLED ещё и растёт яркость
  SPLASH_LETTERS,  // по буквам (логотип — полосами слева направо), каждая проявляется
  SPLASH_SLIDE,    // выезжает снизу
  SPLASH_REVEAL,   // раскрывается от центра к краям
  SPLASH_TYPE,     // печатная машинка: буквы по одной и мигающий курсор (логотип — строками сверху)
  SPLASH_NEON,     // неоновая вывеска: загорается с перебоями
  SPLASH_DOTS,     // точки слетаются со всего экрана
  SPLASH_ZOOM,     // растёт из центра
  SPLASH_LASER,    // лазерный луч проходит слева направо и оставляет рисунок
  SPLASH_BOUNCE,   // буквы падают сверху и подпрыгивают (логотип — целиком)
  SPLASH_SHINE,    // проявляется, и по нему пробегает блик
  SPLASH_GLITCH,   // помехи: строки дёргаются и съезжают, потом всё чётко
  kSplashEffects
};

// Что показывать: слово, логотип или оба по очереди.
enum SplashShow : uint8_t { SHOW_WORD, SHOW_LOGO, SHOW_WORD_LOGO, SHOW_LOGO_WORD, kSplashShows };

static const uint8_t kSplashFonts = 9;    // шрифтов слова (src/splash_view.cpp): 0 — с кириллицей
static const size_t kSplashTextMax = 48;  // байт UTF-8 (до 24 русских букв)
static const int kLogoWidth = 128;
static const int kLogoHeight = 64;
static const size_t kLogoBytes = kLogoWidth * kLogoHeight / 8;
static const size_t kLogoChunk = 128;  // байт за одну команду #LOGO

struct SplashConfig {
  bool on;
  uint8_t effect;     // SplashEffect
  uint16_t appearMs;  // за сколько появляется, 100..10000
  uint8_t smooth;     // плавность 1..10: сколько промежуточных ступеней
  uint16_t holdMs;    // сколько держится после появления, 0..10000
  char text[kSplashTextMax + 1];
  // Добавлено вместе с логотипом (прежние записи в памяти платы короче — kSplashConfigV1Size).
  uint8_t font;           // 0..kSplashFonts-1
  uint8_t show;           // SplashShow
  uint8_t logoEffect;     // SplashEffect
  uint16_t logoAppearMs;  // 100..10000
  uint16_t logoHoldMs;    // 0..10000
  uint8_t wordSize;       // процент доступного размера, 25..100; 0 — автоматически
};
static const size_t kSplashConfigV1Size = 58;  // до шрифтов и логотипа

SplashConfig defaultSplash();
bool parseSplash(const char* line, SplashConfig& out);
void formatSplash(const SplashConfig& c, char* buf, size_t n);

// Слово можно показать: правильный UTF-8, только знаки, которые есть в шрифте заставки
// (латиница, цифры, знаки препинания ASCII, кириллица), без «;» и не длиннее kSplashTextMax байт.
bool splashTextOk(const char* text);
bool splashTextAscii(const char* text);  // только латиница, цифры и знаки — они есть во всех шрифтах
// Сколько знаков (не байт) в строке UTF-8; byteOf — где начинается знак номер i; codeAt — его код.
int utf8Count(const char* s);
int utf8ByteOf(const char* s, int index);
uint32_t utf8CodeAt(const char* s, int index);

// Доля появления 0..1000 через t мс при появлении за appearMs: с учётом плавности — ступенями
// (плавность 10 — 64 ступени, 1 — 2), с мягким разгоном и торможением.
int splashEase(uint16_t appearMs, uint8_t smooth, uint32_t t);
int splashProgress(const SplashConfig& c, uint32_t t);  // слова

// Заставка — один или два куска (слово и логотип) друг за другом.
struct SplashPart {
  bool logo;
  uint8_t effect;
  uint16_t appearMs;
  uint16_t holdMs;
};
// Куски заставки: слово — если оно задано, логотип — если он записан (haveLogo). Возвращает их число.
int splashParts(const SplashConfig& c, bool haveLogo, SplashPart out[2]);
uint32_t splashLength(const SplashConfig& c, bool haveLogo);
// Какой кусок идёт через t мс от начала (-1 — заставка кончилась) и сколько мс от его начала.
int splashPartAt(const SplashConfig& c, bool haveLogo, uint32_t t, uint32_t& local);

// Логотип: точка (x, y) картинки 128x64; пустой — ни одной точки.
inline bool logoPixel(const uint8_t* logo, int x, int y) { return (logo[y * (kLogoWidth / 8) + x / 8] >> (7 - x % 8)) & 1; }
bool logoEmpty(const uint8_t* logo);
uint32_t logoCrc(const uint8_t* logo);

// Логотип с ПК: черновик собирается кусками, потом проверяется crc32 и становится картинкой.
class LogoUpload {
 public:
  // "#LOGO;смещение;hex": true — кусок принят.
  bool chunk(const char* line);
  // "#LOGO!;crc32": true — пришли все куски и crc32 совпала; картинка копируется в out.
  bool commit(const char* line, uint8_t* out);

 private:
  uint8_t draft_[kLogoBytes] = {};
  bool got_[kLogoBytes / kLogoChunk] = {};
};
// Ответ на "#LOGO?;смещение": "LOGO;смещение;hex" в buf; false — смещение не то.
bool logoChunkReply(const uint8_t* logo, const char* line, char* buf, size_t n);
