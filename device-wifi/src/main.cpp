#include <Arduino.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <string.h>

#include "audio.h"
#include "config.h"
#include "dasai.h"
#include "devconfig.h"
#include "display.h"
#include "emotions.h"
#include "face.h"
#include "format.h"
#include "framebuffer.h"
#include "host.h"
#include "input.h"
#include "imu.h"
#include "wifi_settings.h"
#include "look.h"
#include "melody.h"
#include "menu.h"
#include "splash.h"
#include "splash_view.h"
#include "pages.h"
#include "protocol.h"
#include "screens.h"
#include "settings.h"
#include "texts.h"
#include "theme.h"
#include "trackmap.h"

// Две прошивки из одного кода. SimHub OLED (по умолчанию): приборные панели по данным SimHub, без
// игры — глазки. Dasai (сборка с CHUBU_DASAI, env:dasai): только глазки и анимации Dasai, данные игры
// не принимаются, приборки нет. Чем они отличаются — помечено kDasai / #ifdef CHUBU_DASAI.
#ifdef CHUBU_DASAI
static const bool kDasai = true;
static const char kFirmwareKind[] = "dasai";
#else
static const bool kDasai = false;
static const char kFirmwareKind[] = "simhub";
#endif

// Сколько страниц было в прошивке, которая хранила маску страниц 16-битным числом.
static const int kLegacyPageCount = 11;

// Что показывать. AUTO: приборка при телеметрии, иначе глазки. Тройное касание переключает
// на противоположное и держит выбор, пока телеметрия не появится или не пропадёт.
enum class View : uint8_t { AUTO, DASH, FACE };
static View view = View::AUTO;
static bool viewSetInRace = false;

static Preferences prefs;
static DeviceConfig cfg;
static Screen screen{};  // холст кадра и размер экрана; создаётся в setup()
static LineReader reader;
static Telemetry tel{};
static Extras extras{};
static TrackMap trackMap;
static Face face;

static bool haveData = false;
static uint32_t lastValidAt = 0;
static uint32_t seenRejects = 0;
static bool haveReject = false;
static uint32_t lastRejectAt = 0;

static uint8_t page = 0;
static uint32_t pageMask = 0xFFFFFFFFu;  // включённые страницы; задаётся с ПК командой #PAGES
static bool wasShift = false;
static bool wasRace = false;
static const char* toast = nullptr;
static uint32_t toastUntil = 0;
static uint32_t lastFrameAt = 0;

// Анимации, звук и мелодии событий — раздел «Настройка» программы (look.h, melody.h).
static LookConfig look = defaultLook();
static SoundConfig sound = defaultSound();  // sound.on — звук включён (меню или программа)
// Меню настроек на устройстве (удержание кнопки) и касание, присланное с ПК командой #PRESS.
static SettingsMenu menu;
// Заставка при включении (splash.h): слово и/или логотип плавно появляются, потом — глазки или приборка.
static SplashConfig splash = defaultSplash();
static bool splashShowing = false;
static uint32_t splashAt = 0;
static int splashPart = -1;          // какой кусок заставки идёт (слово или логотип)
static bool splashIntroPlayed = false;
static uint8_t logo[kLogoBytes];     // логотип заставки 128x64
static bool haveLogo = false;
static LogoUpload logoUpload;
static PressEvent remotePress = PressEvent::None;
// События со звуком. Номера — те же, что в программе на ПК (TUNE_SLOTS); новые — только в конец.
enum Tune : uint8_t {
  TUNE_INTRO, TUNE_SHIFT, TUNE_TOUCH, TUNE_DOUBLE, TUNE_LONG,
  TUNE_LOGO,          // на заставке появляется логотип
  TUNE_MENU_OPEN,     // открылось меню настроек (нет мелодии — играет «Удержание»)
  TUNE_MENU_SAVE,     // «Сохранить»
  TUNE_MENU_CANCEL,   // «Назад» или меню закрылось само
  TUNE_MENU_STEP,     // в меню: другой пункт или другое значение
  TUNE_GAME_ON,       // пошли данные SimHub
  TUNE_GAME_OFF,      // данные SimHub пропали
  TUNE_PAGE,          // касанием сменили страницу приборки (нет мелодии — играет «Касание»)
  kTuneCount
};
static char tunes[kTuneCount][kMaxLineLen + 1];
// Как было до настроек: на шифт-пойнте короткий писк около 3 кГц, остальные события — тихо.
static const char* const kDefaultTunes[kTuneCount] = {"", "G7 80 0", "", "", "", "", "", "", "", "", "", "", ""};

static void playTune(uint8_t slot) {
  if (sound.on && slot < kTuneCount && tunes[slot][0]) audioPlay(tunes[slot]);
}

// Мелодия события, а если она не задана — прежняя мелодия этого действия.
static void playTuneOr(uint8_t slot, uint8_t fallback) { playTune(tunes[slot][0] ? slot : fallback); }

// Начать заставку: false — показывать нечего (нет ни слова, ни записанного логотипа).
static bool splashStart(uint32_t now) {
  SplashPart parts[2];
  if (splashParts(splash, haveLogo, parts) == 0) return false;
  splashShowing = true;
  splashAt = now;
  splashPart = -1;
  splashIntroPlayed = false;
  return true;
}

// Заставка идёт: начался новый кусок — его мелодия (слово — «При включении», логотип — своя; если
// своей нет и логотип первый — тоже «При включении»). Кончилась — обычная яркость и эмоция.
static void splashTick(uint32_t now) {
  if (!splashShowing) return;
  uint32_t local;
  int at = splashPartAt(splash, haveLogo, now - splashAt, local);
  if (at < 0) {
    splashShowing = false;
    displayBrightness(look.brightness);
    if (look.intro >= 0) face.play(look.intro, now);
    return;
  }
  if (at == splashPart) return;
  splashPart = at;
  SplashPart parts[2];
  splashParts(splash, haveLogo, parts);
  if (parts[at].logo && tunes[TUNE_LOGO][0]) {
    playTune(TUNE_LOGO);
  } else if ((!parts[at].logo || at == 0) && !splashIntroPlayed) {
    playTune(TUNE_INTRO);
    splashIntroPlayed = true;
  }
}

static void tuneKey(uint8_t slot, char* key) { snprintf(key, 8, "tune%u", slot); }

// Какие эмоции выпадают сами (бит i — эмоция i); выключенные в меню устройства — нет. NVS "emomask".
static uint64_t emotionMask = ~0ull;
// Тип свечения, который виден сейчас: в меню цвет меняется сразу, в cfg — только после «Сохранить».
static uint8_t liveColor = 0;
static uint32_t restartAt = 0;  // поворот экрана сохранён — перезапуск в это время

// Что умеет устройство для меню: цвет — у цветного экрана, повороты — какие экран позволяет,
// эмоции — записанные на плату, кроме «Обычных глазок» (это покой, не выпадает сама).
static uint8_t menuEmotionIds[64];  // kEmotionCount мест Dasai

static bool ledOn = false;
static bool ledAvailable() {
  if (cfg.led == kPinNone || cfg.touch == cfg.led || cfg.buzzer == cfg.led) return false;
  if (sound.out == SOUND_I2S && (sound.lrck == cfg.led || sound.bck == cfg.led || sound.din == cfg.led)) return false;
  if (isOled(cfg.display)) return cfg.sda != cfg.led && cfg.scl != cfg.led;
  const int pins[] = {cfg.sck, cfg.mosi, cfg.cs, cfg.dc, cfg.rst, cfg.bl};
  for (int pin : pins) if (pin == cfg.led) return false;
  return true;
}
static void applyLed() {
  if (!ledAvailable()) return;
  pinMode(cfg.led, OUTPUT);
  digitalWrite(cfg.led, ledOn ? HIGH : LOW);
}
static MenuOptions menuOptions() {
  MenuOptions o{};
  o.ledAvailable = ledAvailable();
  o.colour = !isOled(cfg.display);
  for (uint8_t r = 0; r < 4; r++) {
    if (rotationAllowed(cfg.display, r)) o.rotations |= static_cast<uint8_t>(1 << r);
  }
  uint8_t n = 0;
  for (int e = 0; e < kEmotionCount; e++) {
    if (e != kIdleEmotion && emotionAvailable(e)) menuEmotionIds[n++] = static_cast<uint8_t>(e);
  }
  o.emotions = menuEmotionIds;
  o.emotionCount = n;
  return o;
}

static DeviceSettings currentDeviceSettings() {
  return DeviceSettings{sound.on, look.brightness, look.invert, sound.volume, cfg.rotation, liveColor, look.lang, emotionMask, ledOn};
}

// Настройки из меню на устройстве: применить сразу; persist — ещё и записать в память платы
// (тогда программа на ПК прочитает их в «Настройке»). Поворот экрана действует после перезапуска.
static void applyDeviceSettings(const DeviceSettings& s, bool persist, uint32_t now) {
  ledOn = s.led;
  applyLed();
  bool volume = s.volume != sound.volume;
  sound.on = s.sound;
  sound.volume = s.volume;
  look.brightness = s.brightness;
  look.invert = s.invert;
  look.lang = s.lang;
  textLanguage(look.lang);
  emotionMask = s.emotions;
  face.setEnabled(emotionMask);
  liveColor = s.color;
  canvasTheme(liveColor);
  if (volume) audioBegin(cfg, sound);
  if (!sound.on) audioStop();
  displayBrightness(look.brightness);
  if (persist) {
    prefs.putBool("ledOn", ledOn);
    prefs.putBytes("look", &look, sizeof look);
    prefs.putBytes("sound", &sound, sizeof sound);
    prefs.putULong64("emomask", emotionMask);
    if (s.color != cfg.color || s.rotation != cfg.rotation) {
      bool turned = s.rotation != cfg.rotation;
      cfg.color = s.color;
      cfg.rotation = s.rotation;
      saveDeviceConfig(prefs, cfg);
      if (turned) restartAt = now + 1500;  // экран создаётся заново только при включении
    }
  }
}

static void loadSettings() {
  char line[96];
  LookConfig l = defaultLook();
  size_t lookSize = prefs.isKey("look") ? prefs.getBytesLength("look") : 0;  // без isKey — ошибка в журнале при загрузке
  if ((lookSize == sizeof l || lookSize == kLookConfigV1Size) && prefs.getBytes("look", &l, lookSize) == lookSize) {
    if (lookSize == kLookConfigV1Size) l.brightness = 10;  // записано до настройки яркости
    // Память могла быть испорчена или записана другой прошивкой: принимаем только то, что проходит проверку.
    snprintf(line, sizeof line, "#LOOK;");
    formatLook(l, line + 6, sizeof line - 6);
    parseLook(line, look, kEmotionCount);
    if (retiredEmotion(look.idle)) look.idle = IDLE_CALM;
    if (retiredEmotion(look.intro)) look.intro = ACTION_NONE;
    if (retiredEmotion(look.touch)) look.touch = ACTION_NONE;
    if (retiredEmotion(look.doubleTouch)) look.doubleTouch = ACTION_NONE;
  }
  SoundConfig s = defaultSound();
  size_t stored = prefs.isKey("sound") ? prefs.getBytesLength("sound") : 0;
  bool older = stored == kSoundConfigV1Size || stored == kSoundConfigV2Size;
  if ((stored == sizeof s || older) && prefs.getBytes("sound", &s, stored) == stored) {
    if (stored == kSoundConfigV1Size) s.clips = true;  // записано до звуков анимаций
    // «Звук включён» раньше хранился отдельно, под ключом "beep".
    if (older) s.on = prefs.getBool("beep", true);
    snprintf(line, sizeof line, "#SOUND;");
    formatSound(s, line + 7, sizeof line - 7);
    parseSound(line, cfg, sound);
  }
  SplashConfig sp = defaultSplash();
  size_t spSize = prefs.isKey("splash") ? prefs.getBytesLength("splash") : 0;
  if ((spSize == sizeof sp || spSize == offsetof(SplashConfig, wordSize) || spSize == kSplashConfigV1Size) && prefs.getBytes("splash", &sp, spSize) == spSize) {
    if (spSize == kSplashConfigV1Size) {  // записано до шрифтов и логотипа
      SplashConfig d = defaultSplash();
      sp.font = d.font;
      sp.show = d.show;
      sp.logoEffect = d.logoEffect;
      sp.logoAppearMs = d.logoAppearMs;
      sp.logoHoldMs = d.logoHoldMs;
    }
    sp.text[kSplashTextMax] = '\0';  // память могла быть испорчена — проверяем, как строку с ПК
    char spLine[128];
    snprintf(spLine, sizeof spLine, "#SPLASH;");
    formatSplash(sp, spLine + 8, sizeof spLine - 8);
    parseSplash(spLine, splash);
  }
  // Своя палитра цветного экрана (тип свечения «Цветная, своя»).
  uint32_t palette[kPaletteColours];
  defaultPalette(palette);
  if (prefs.isKey("palette") && prefs.getBytesLength("palette") == sizeof palette) prefs.getBytes("palette", palette, sizeof palette);
  themeSetPalette(palette);
  emotionMask = prefs.isKey("emomask") ? prefs.getULong64("emomask", ~0ull) : ~0ull;
  haveLogo = prefs.isKey("logo") && prefs.getBytesLength("logo") == kLogoBytes &&
             prefs.getBytes("logo", logo, kLogoBytes) == kLogoBytes && !logoEmpty(logo);
  Note probe[kMaxNotes];
  for (uint8_t i = 0; i < kTuneCount; i++) {
    char key[8];
    tuneKey(i, key);
    String saved = prefs.isKey(key) ? prefs.getString(key, "") : String(kDefaultTunes[i]);
    if (saved.length() > kMaxLineLen || parseMelody(saved.c_str(), probe, kMaxNotes) < 0) saved = kDefaultTunes[i];
    strncpy(tunes[i], saved.c_str(), kMaxLineLen);
    tunes[i][kMaxLineLen] = '\0';
  }
}

// Маска страниц: 32 бита под ключом kPagesKey. Прошивка с 11 страницами хранила 16 бит под "pages".
static const char* const kPagesKey = "pages32";

static uint32_t loadPageMask() {
  if (prefs.isKey(kPagesKey)) return pagesNormalize(prefs.getULong(kPagesKey, 0xFFFFFFFFu), kPageCount);
  uint16_t legacy = prefs.isKey("pages") ? prefs.getUShort("pages", 0xFFFF) : 0xFFFF;
  return pagesUpgrade(legacy, kLegacyPageCount, kPageCount);
}

static bool shotRequested = false;
static bool dashRequested = false;
static int emotionRequested = -1;

// Отдаёт кадр, который сейчас на экране (формат — в framebuffer.h).
static void sendScreenshot() {
  canvasShot(*screen.canvas, screen.geo.width, screen.geo.height, [](const char* text) { Serial.print(text); });
  Serial.println();
  Serial.flush();
}

// Команды с ПК. true — строка была командой (в том числе ошибочной) и на экран BAD DATA не идёт.
//   "#CFG2?"    — показать настройки платы
//   "#CFG2;..." — сохранить настройки и перезагрузиться
//   "#CFG?", "#CFG;..." — то же в прежнем формате, только для OLED (старые версии программы)
//   "#PAGES?"   — показать маску включённых страниц
//   "#PAGES;M"  — включить страницы по маске M (бит i — страница i) и запомнить
//   "#PAGE;N"   — включить приборку на странице N, даже выключенной (отладка)
//   "#EMO?"     — сколько эмоций знает прошивка (мест Dasai)
//   "#EMO;N"    — включить глазки и показать эмоцию N (emotions.h); "EMO NONE;N" — её нет на плате
//   "#DASAI?"   — какие анимации Dasai записаны в набор на плате (dasai.h)
//   "#SHOT"     — прислать снимок экрана (отладка)
//   "#LOOK?", "#LOOK;..."   — анимации и язык (look.h); применяются сразу и запоминаются
//   "#SOUND?", "#SOUND;..." — чем звучать и как громко (look.h)
//   "#TUNE?;N", "#TUNE;N;мелодия" — мелодия события N (enum Tune): 0 включение, 1 шифт-пойнт,
//                                   2 касание, 3 двойное касание, 4 удержание, 5 логотип, 6-9 меню
//                                   (открыто, сохранить, назад, листание), 10-11 игра пошла и пропала,
//                                   12 страница приборки; пустая — тишина
//   "#PLAY;мелодия" — сыграть сейчас, ничего не запоминая (прослушать из программы)
//   "#INFO?"    — MAC, дата сборки, сколько эмоций и страниц
//   "#SPLASH?", "#SPLASH;…", "#SPLASH!" — заставка (splash.h)
//   "#LOGO?", "#LOGO;смещение;hex", "#LOGO!;crc32", "#LOGO?;смещение", "#LOGO-" — логотип заставки
//   "#PALETTE?", "#PALETTE;RRGGBB;…" — своя палитра цветного экрана (theme.h), действует сразу
//   "#PRESS;S|D|L|T" — касание, двойное, удержание, тройное — как будто на кнопке устройства
//   "#MENU?"    — меню настроек на устройстве: "MENU;открыто;пункт;правится;звук;яркость;негатив;громкость;
//                 поворот;цвет;язык;строка в «Эмоциях» (-1 — не там);включено эмоций"
//   "#EMOMASK?", "#EMOMASK;16 hex" — какие эмоции выпадают сами (бит i — эмоция i)
//   "#FACTORY"  — стереть все настройки и перезагрузиться
#include "wifi_device.inc"
static uint32_t wifiInfoUntil;

static bool handleSettingsCommand(const char* line, uint32_t now) {
  if (!strcmp(line,"#NET?")) {
    if (wifiSettingsActive()) Serial.printf("NET;%s;%s;%s\n",wifiSettingsSsid(),wifiSettingsPassword(),wifiSettingsIp());
    else Serial.println("NET OFF");
    return true;
  }
  if (!strncmp(line,"#NET;",5)) {
    char name[21]={};
    const char* sep=strchr(line+5,';');
    if(sep && sep-(line+5)<=20) memcpy(name,line+5,sep-(line+5));
    if (sep && wifiSettingsActive() && wifiStorePassword(sep+1,name)) {
      Serial.println("NET OK");
      restartAt=now+350;
    } else Serial.println("NET ERR");
    return true;
  }
  if (!strncmp(line,"#WIFIKEY;",9)) {
    Serial.println(wifiStorePassword(line+9)?"WIFIKEY OK":"WIFIKEY ERR");
    return true;
  }
  if (!strcmp(line,"#WIFI!")) {
    if (startWifi()) { wifiInfoUntil=millis()+12000; Serial.printf("WIFI;%s;%s;%s\n",wifiSettingsSsid(),wifiSettingsPassword(),wifiSettingsIp()); }
    else Serial.println("WIFI ERR");
    return true;
  }
  if (!strcmp(line,"#AUDIO?")) { Serial.printf("AUDIO;%u\n",unsigned(audioFrequency())); return true; }
  if (!strcmp(line,"#WIFI?")) {
    Serial.printf("WIFI;%s\n",wifiSettingsActive()?"ON":"OFF");
    return true;
  }
  char buf[96];
  if (imuCommand(line, prefs, cfg, sound)) return true;
  if (strcmp(line, "#LOOK?") == 0) {
    formatLook(look, buf, sizeof buf);
    Serial.printf("LOOK;%s\n", buf);
  } else if (strncmp(line, "#LOOK;", 6) == 0) {
    LookConfig next = look;
    if (!parseLook(line, next, kEmotionCount) || retiredEmotion(next.idle) || retiredEmotion(next.intro) ||
        retiredEmotion(next.touch) || retiredEmotion(next.doubleTouch)) {
      Serial.println("LOOK ERR");
      return true;
    }
    look = next;
    prefs.putBytes("look", &look, sizeof look);
    textLanguage(look.lang);
    face.configure(look, now);
    displayBrightness(look.brightness);
    formatLook(look, buf, sizeof buf);
    Serial.printf("LOOK OK;%s\n", buf);
  } else if (strcmp(line, "#SPLASH?") == 0) {
    char sp[128];
    formatSplash(splash, sp, sizeof sp);
    Serial.printf("SPLASH;%s\n", sp);
  } else if (strncmp(line, "#SPLASH;", 8) == 0) {
    if (!parseSplash(line, splash)) {
      Serial.println("SPLASH ERR");
      return true;
    }
    prefs.putBytes("splash", &splash, sizeof splash);
    char sp[128];
    formatSplash(splash, sp, sizeof sp);
    Serial.printf("SPLASH OK;%s\n", sp);
  } else if (strcmp(line, "#SPLASH!") == 0) {
    // Показать заставку сейчас — посмотреть, как получилось (и выключенную, если есть что показать).
    if (!splashStart(now)) {
      Serial.println("SPLASH ERR");
      return true;
    }
    splashTick(now);
    Serial.println("SPLASH SHOW");
  } else if (strcmp(line, "#PALETTE?") == 0) {
    uint32_t palette[kPaletteColours];
    defaultPalette(palette);
    if (prefs.isKey("palette") && prefs.getBytesLength("palette") == sizeof palette) prefs.getBytes("palette", palette, sizeof palette);
    formatPalette(palette, buf, sizeof buf);
    Serial.printf("PALETTE;%s\n", buf);
  } else if (strncmp(line, "#PALETTE;", 9) == 0) {
    uint32_t palette[kPaletteColours];
    if (!parsePalette(line, palette)) {
      Serial.println("PALETTE ERR");
      return true;
    }
    prefs.putBytes("palette", palette, sizeof palette);
    themeSetPalette(palette);
    formatPalette(palette, buf, sizeof buf);
    Serial.printf("PALETTE OK;%s\n", buf);
  } else if (strcmp(line, "#LOGO?") == 0) {
    Serial.printf("LOGO;%d;%lu\n", haveLogo ? 1 : 0, haveLogo ? static_cast<unsigned long>(logoCrc(logo)) : 0ul);
  } else if (strncmp(line, "#LOGO;", 6) == 0) {
    Serial.println(logoUpload.chunk(line) ? "LOGO PART" : "LOGO ERR");
  } else if (strncmp(line, "#LOGO!;", 7) == 0) {
    uint8_t next[kLogoBytes];
    if (!logoUpload.commit(line, next)) {
      Serial.println("LOGO ERR");
      return true;
    }
    memcpy(logo, next, kLogoBytes);
    haveLogo = !logoEmpty(logo);
    if (haveLogo) {
      prefs.putBytes("logo", logo, kLogoBytes);
    } else if (prefs.isKey("logo")) {
      prefs.remove("logo");
    }
    Serial.printf("LOGO OK;%lu\n", static_cast<unsigned long>(logoCrc(logo)));
  } else if (strncmp(line, "#LOGO?;", 7) == 0) {
    char reply[300];
    if (!haveLogo || !logoChunkReply(logo, line, reply, sizeof reply)) {
      Serial.println("LOGO ERR");
      return true;
    }
    Serial.println(reply);
  } else if (strcmp(line, "#LOGO-") == 0) {
    haveLogo = false;
    memset(logo, 0, kLogoBytes);
    if (prefs.isKey("logo")) prefs.remove("logo");
    Serial.println("LOGO OK;0");
  } else if (strcmp(line, "#SOUND?") == 0) {
    formatSound(sound, buf, sizeof buf);
    Serial.printf("SOUND;%s\n", buf);
  } else if (strncmp(line, "#SOUND;", 7) == 0) {
    SoundConfig next = sound;
    if (!parseSound(line, cfg, next) || !imuPinsCompatible(cfg, next)) {
      Serial.println("SOUND ERR");
      return true;
    }
    sound = next;
    prefs.putBytes("sound", &sound, sizeof sound);
    audioBegin(cfg, sound);
    applyLed();
    if (!sound.on) audioStop();
    formatSound(sound, buf, sizeof buf);
    Serial.printf("SOUND OK;%s\n", buf);
  } else if (strncmp(line, "#TUNE?;", 7) == 0 || strncmp(line, "#TUNE;", 6) == 0) {
    bool ask = line[5] == '?';
    const char* p = line + (ask ? 7 : 6);
    char* end;
    long slot = strtol(p, &end, 10);
    bool okSlot = end != p && slot >= 0 && slot < kTuneCount && (ask ? *end == '\0' : *end == ';');
    Note probe[kMaxNotes];
    if (!okSlot || (!ask && parseMelody(end + 1, probe, kMaxNotes) < 0)) {
      Serial.println("TUNE ERR");
      return true;
    }
    if (!ask) {
      strncpy(tunes[slot], end + 1, kMaxLineLen);
      tunes[slot][kMaxLineLen] = '\0';
      char key[8];
      tuneKey(static_cast<uint8_t>(slot), key);
      prefs.putString(key, tunes[slot]);
    }
    Serial.printf(ask ? "TUNE;%ld;%s\n" : "TUNE OK;%ld;%s\n", slot, tunes[slot]);
  } else if (strncmp(line, "#PLAY;", 6) == 0) {
    Serial.println(audioPlay(line + 6) ? "PLAY OK" : "PLAY ERR");
  } else if (strcmp(line, "#INFO?") == 0) {
    uint64_t mac = ESP.getEfuseMac();
    // Последнее поле — какая это прошивка: программа по нему понимает, что стоит на плате.
    Serial.printf("INFO;%02X:%02X:%02X:%02X:%02X:%02X;%s %s;%u;%u;%s\n", static_cast<unsigned>(mac & 0xFF),
                  static_cast<unsigned>(mac >> 8 & 0xFF), static_cast<unsigned>(mac >> 16 & 0xFF),
                  static_cast<unsigned>(mac >> 24 & 0xFF), static_cast<unsigned>(mac >> 32 & 0xFF),
                  static_cast<unsigned>(mac >> 40 & 0xFF), __DATE__, __TIME__, kEmotionCount,
                  kDasai ? 0u : static_cast<unsigned>(kPageCount), kFirmwareKind);
  } else if (strncmp(line, "#PRESS;", 7) == 0 && line[7] && !line[8]) {
    // Касание кнопки с ПК: S — касание, D — двойное, L — удержание, T — тройное.
    const char* kinds = "SDLT";
    const PressEvent events[] = {PressEvent::Short, PressEvent::Double, PressEvent::Long, PressEvent::Triple};
    const char* at = strchr(kinds, line[7]);
    if (!at) {
      Serial.println("PRESS ERR");
      return true;
    }
    remotePress = events[at - kinds];
    Serial.printf("PRESS OK;%c\n", line[7]);
  } else if (strcmp(line, "#LED?") == 0) {
    Serial.printf("LED;%d;%d\n", ledAvailable(), ledOn);
  } else if (strcmp(line, "#MENU?") == 0) {
    // Меню настроек: открыто, пункт, правится ли он, и что видно: звук, яркость, негатив, громкость,
    // поворот, цвет, язык; в разделе «Эмоции» — строка курсора, и сколько эмоций включено.
    const DeviceSettings m = menu.isOpen() ? menu.shown() : currentDeviceSettings();
    int on = 0;
    for (int e = 0; e < kEmotionCount; e++) on += (m.emotions >> e & 1) && e != kIdleEmotion && emotionAvailable(e);
    Serial.printf("MENU;%d;%u;%d;%d;%u;%d;%u;%u;%u;%u;%d;%d\n", menu.isOpen() ? 1 : 0, menu.cursor(), menu.editing() ? 1 : 0,
                  m.sound ? 1 : 0, m.brightness, m.invert ? 1 : 0, m.volume, m.rotation, m.color, m.lang,
                  menu.inEmotions() ? menu.emotionCursor() : -1, on);
  } else if (strcmp(line, "#EMOMASK?") == 0) {
    Serial.printf("EMOMASK;%08lX%08lX\n", static_cast<unsigned long>(emotionMask >> 32), static_cast<unsigned long>(emotionMask));
  } else if (strncmp(line, "#EMOMASK;", 9) == 0) {
    // какие эмоции выпадают сами: 16 hex-цифр, бит i — эмоция i
    const char* hex = line + 9;
    uint64_t mask = 0;
    bool ok = strlen(hex) == 16;
    for (int i = 0; ok && i < 16; i++) {
      char c = hex[i];
      int v = c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1));
      if (v < 0) ok = false; else mask = mask << 4 | static_cast<uint64_t>(v);
    }
    if (!ok) {
      Serial.println("EMOMASK ERR");
      return true;
    }
    emotionMask = mask;
    face.setEnabled(emotionMask);
    prefs.putULong64("emomask", emotionMask);
    Serial.printf("EMOMASK OK;%08lX%08lX\n", static_cast<unsigned long>(emotionMask >> 32), static_cast<unsigned long>(emotionMask));
  } else if (strcmp(line, "#FACTORY") == 0) {
    prefs.clear();
    Serial.println("FACTORY OK");
    Serial.flush();
    delay(200);
    ESP.restart();
  } else {
    return false;
  }
  return true;
}

static bool handleCommand(const char* line, uint32_t now) {
  if (handleSettingsCommand(line, now)) return true;
  if (strcmp(line, "#SHOT") == 0) {
    shotRequested = true;
    return true;
  }
  if (strcmp(line, "#EMO?") == 0) {
    Serial.printf("EMO;%u\n", kEmotionCount);
    return true;
  }
  if (strncmp(line, "#EMO;", 5) == 0) {
    char* end;
    long n = strtol(line + 5, &end, 10);
    if (end == line + 5 || *end != '\0' || n < 0 || n >= kEmotionCount) {
      Serial.println("EMO ERR");
      return true;
    }
    if (!emotionAvailable(static_cast<int>(n))) {
      Serial.printf("EMO NONE;%ld\n", n);  // анимации Dasai с этим номером нет в наборе на плате
      return true;
    }
    emotionRequested = static_cast<int>(n);
    Serial.printf("EMO OK;%ld\n", n);
    return true;
  }
  // "#DASAI?" — какие анимации Dasai записаны на плату: "DASAI;мест;номер эмоции первой;номера через ,"
  if (strcmp(line, "#DASAI?") == 0) {
    const DasaiPack& p = dasaiPack();
    Serial.printf("DASAI;%u;0;", kDasaiSlots);  // 0 — номер эмоции первой анимации
    bool first = true;
    for (int i = 0; i < p.count(); i++) {
      if (retiredEmotion(p.idAt(i))) continue;
      Serial.printf(first ? "%d" : ",%d", p.idAt(i));
      first = false;
    }
    Serial.println();
    return true;
  }
#ifndef CHUBU_DASAI  // приборных панелей у Dasai нет
  if (strcmp(line, "#PAGES?") == 0) {
    Serial.printf("PAGES;%lu;%u\n", static_cast<unsigned long>(pageMask), kPageCount);
    return true;
  }
  if (strncmp(line, "#PAGES;", 7) == 0) {
    char* end;
    unsigned long mask = strtoul(line + 7, &end, 10);
    // Маска без единой существующей страницы — ошибка ввода, а не «включить всё».
    // strtoul не должен молча обрезать число, которое не помещается в 32 бита.
    if (end == line + 7 || *end != '\0' || end - (line + 7) > 10 || (mask & pagesNormalize(0xFFFFFFFFu, kPageCount)) == 0) {
      Serial.println("PAGES ERR");
      return true;
    }
    pageMask = pagesNormalize(mask, kPageCount);
    prefs.putULong(kPagesKey, pageMask);
    page = pagesNearest(page, pageMask, kPageCount);
    prefs.putUChar("page", page);
    Serial.printf("PAGES OK;%lu\n", static_cast<unsigned long>(pageMask));
    return true;
  }
  if (strncmp(line, "#PAGE;", 6) == 0) {
    page = static_cast<uint8_t>(atoi(line + 6)) % kPageCount;
    dashRequested = true;
    return true;
  }
#endif
  if (strncmp(line, "#CFG", 4) != 0) return false;
  bool legacy = strncmp(line, "#CFG2", 5) != 0;
  if (strcmp(line, "#CFG?") == 0 || strcmp(line, "#CFG2?") == 0) {
    printDeviceConfig(legacy ? "CFG" : "CFG2", cfg, legacy);
    return true;
  }
  DeviceConfig next = cfg;
  if (!parseConfig(line, next) || !imuPinsCompatible(next, sound)) {
    Serial.println(legacy ? "CFG ERR" : "CFG2 ERR");
    return true;
  }
  saveDeviceConfig(prefs, next);
  printDeviceConfig(legacy ? "CFG OK" : "CFG2 OK", next, legacy);
  Serial.flush();
  delay(200);
  ESP.restart();
  return true;
}

static void readSerial(uint32_t now) {
  while (Serial.available()) {
    // Dasai данные игры не показывает: строки телеметрии разбираются, но ни на что не влияют.
    if (reader.feed(static_cast<char>(Serial.read()), tel, &extras) && !kDasai) {
      haveData = true;
      lastValidAt = now;
      if (tel.hasExt) trackMap.add(tel.trackId, tel.trackPos, tel.carX, tel.carZ);
    }
    if (reader.rejectCount() != seenRejects) {
      seenRejects = reader.rejectCount();
      if (handleCommand(reader.lastRejected(), now)) {
        // USB платы (HWCDC) иногда держит короткий ответ в буфере, пока не придёт следующий вывод:
        // программа ждала его 4 с и считала, что плата не ответила. flush() отправляет сразу
        // (и ждёт не дольше 100 мс, если программу на ПК закрыли).
        Serial.flush();
      } else {
        haveReject = true;
        lastRejectAt = now;
      }
    }
  }
}

// Набор анимаций Dasai — в разделе флеша "spiffs" (dasaipack.h); отображается в память целиком
// и проверяется один раз. Нет раздела, не отобразился или набор негодный — Dasai просто нет.
static void dasaiLoad() {
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!part) return;
  const void* data = nullptr;
  spi_flash_mmap_handle_t handle;
  if (esp_partition_mmap(part, 0, part->size, SPI_FLASH_MMAP_DATA, &data, &handle) != ESP_OK) return;
  if (!dasaiBegin(static_cast<const uint8_t*>(data), part->size)) spi_flash_munmap(handle);
}

void setup() {
  Serial.setRxBufferSize(2048);  // кадр телеметрии со всеми "&"-строками — до ~700 байт
  Serial.begin(115200);

  prefs.begin("simhub", false);
  cfg = loadDeviceConfig(prefs);
  pageMask = loadPageMask();
  page = pagesNearest(prefs.getUChar("page", 0), pageMask, kPageCount);
  loadSettings();
  ledOn = prefs.getBool("ledOn", false);
  applyLed();
  dasaiLoad();

  if (cfg.buzzer != kPinNone) {
    pinMode(cfg.buzzer, OUTPUT);
    digitalWrite(cfg.buzzer, LOW);
  }
  inputBegin(cfg);
  screen = displayBegin(cfg);
  imuBegin(prefs, cfg, sound);
  displayBrightness(look.brightness);
  textLanguage(look.lang);
  startWifi();
  uint32_t now = millis();
  face.configure(look, now);
  face.setEnabled(emotionMask);
  liveColor = cfg.color;
  audioBegin(cfg, sound);
  // При включении: заставка (если задана, мелодии — по её кускам) и выбранная эмоция — после заставки.
  if (splash.on && splashStart(now)) {
    splashTick(now);
  } else {
    if (look.intro >= 0) face.play(look.intro, now);
    playTune(TUNE_INTRO);
  }
}

void loop() {
  uint32_t now = millis();
  readSerial(now);
  static uint32_t retry;
  if(!wifiSettingsActive() && now-retry>=5000) { retry=now; startWifi(); }
  wifiSettingsPoll();
  // HTTP handlers may start a frame or note using millis() after the loop timestamp.
  now=millis();
  if(wifiInfoUntil && (int32_t)(now-wifiInfoUntil)>=0) wifiInfoUntil=0;
  if(wifiPreviewUntil) wifiInfoUntil=0;
  if(wifiPreviewUntil && (int32_t)(now-wifiPreviewUntil)>=0) wifiDeviceClosed();
  audioUpdate(now);

  bool race = haveData && now - lastValidAt < TELEMETRY_TIMEOUT_MS;
  // Заезд закончился: дополнительные данные относились к нему и в следующем могут не прийти.
  if (wasRace && !race) extras = Extras{};
  if (race != wasRace) playTune(race ? TUNE_GAME_ON : TUNE_GAME_OFF);
  wasRace = race;
  bool bad = !race && haveReject && now - lastRejectAt < TELEMETRY_TIMEOUT_MS;

  if (dashRequested) {
    dashRequested = false;
    view = View::DASH;
    viewSetInRace = race;
  }
  if (emotionRequested >= 0) {
    view = View::FACE;
    viewSetInRace = race;
    face.play(emotionRequested, now);
    emotionRequested = -1;
  }
  if (view != View::AUTO && race != viewSetInRace) view = View::AUTO;
  bool dash = view == View::DASH || (view == View::AUTO && race);

  int motionEmotion = imuPoll(now);
  if (!wifiPreviewUntil && motionEmotion >= 0 && !dash && !menu.isOpen() && !splashShowing) face.play(motionEmotion, now);

  PressEvent ev = inputPoll(now);
  if (ev == PressEvent::None && remotePress != PressEvent::None) ev = remotePress;
  remotePress = PressEvent::None;
  // Меню настроек: открыто — все касания его; удержание при закрытом меню — открыть.
  if(ev!=PressEvent::None) wifiInfoUntil=0;
  if (menu.isOpen()) {
    MenuResult r = menu.press(ev, now);
    if (r == MenuResult::None) r = menu.tick(now);
    if (r == MenuResult::Wifi) {
      applyDeviceSettings(menu.saved(),false,now);
      if(startWifi()) wifiInfoUntil=now+12000;
    } else if (r == MenuResult::Moved) {
      playTune(TUNE_MENU_STEP);
    } else if (r == MenuResult::Changed) {
      applyDeviceSettings(menu.shown(), false, now);
      uint8_t item = menu.cursor();
      // Громкость и звук: слышно новую громкость — мелодией листания или коротким писком.
      if ((item == MENU_VOLUME || item == MENU_SOUND) && sound.on && !tunes[TUNE_MENU_STEP][0]) {
        audioPlay("C6 90 0");
      } else {
        playTune(TUNE_MENU_STEP);
      }
    } else if (r == MenuResult::Save || r == MenuResult::Cancel) {
      applyDeviceSettings(r == MenuResult::Save ? menu.shown() : menu.saved(), r == MenuResult::Save, now);
      playTune(r == MenuResult::Save ? TUNE_MENU_SAVE : TUNE_MENU_CANCEL);
      toast = text(restartAt ? TXT_RESTARTING : r == MenuResult::Save ? TXT_SAVED : TXT_CANCELED);
      toastUntil = now + TOAST_MS;
    }
    ev = PressEvent::None;
  } else if (ev == PressEvent::Long) {
    menu.open(currentDeviceSettings(), menuOptions(), now);
    playTuneOr(TUNE_MENU_OPEN, TUNE_LONG);
    ev = PressEvent::None;
  }
  if (ev == PressEvent::Triple && kDasai) {
    face.act(ACTION_NEXT, now);  // у Dasai приборки нет — тройное касание: следующая эмоция
  } else if (ev == PressEvent::Triple) {
    view = dash ? View::FACE : View::DASH;
    viewSetInRace = race;
    dash = !dash;
  } else if (ev == PressEvent::Short || ev == PressEvent::Double) {
    bool twice = ev == PressEvent::Double;
    if (dash) {
      page = pagesNext(page, pageMask, kPageCount);  // на приборке оба касания листают, как раньше
      prefs.putUChar("page", page);
      playTuneOr(TUNE_PAGE, twice ? TUNE_DOUBLE : TUNE_TOUCH);
    } else {
      face.act(twice ? look.doubleTouch : look.touch, now);
      playTune(twice ? TUNE_DOUBLE : TUNE_TOUCH);
    }
  }

  splashTick(now);

  bool shift = race && isShiftPoint(tel.rpm, tel.maxRpm);
  if (shift && !wasShift) playTune(TUNE_SHIFT);
  wasShift = shift;

  if (now - lastFrameAt < FRAME_MS) return;
  lastFrameAt = now;

  U8G2& canvas = *screen.canvas;
  canvasClear(canvas);
  if(wifiInfoUntil && !wifiPreviewUntil && !splashShowing && !menu.isOpen()) {
    canvasInk(INK_VALUE); canvas.setDrawColor(1); canvas.setFont(u8g2_font_6x10_tf);
    const char* lines[]={wifiSettingsSsid(),"Password",wifiSettingsPassword(),wifiSettingsIp()};
    for(int i=0;i<4;i++) canvas.drawStr((screen.geo.width-canvas.getStrWidth(lines[i]))/2,screen.geo.height/2-16+i*13,lines[i]);
  } else if (menu.isOpen() && !wifiPreviewUntil) {
    drawMenuFrame(canvas, screen.geo, menu, now);
  } else if (splashShowing) {
    displayGlow(look.brightness, drawSplashFrame(canvas, screen.geo, splash, haveLogo ? logo : nullptr, now - splashAt));
  } else if (!wifiPreviewUntil && toast && now < toastUntil) {
    drawToastFrame(canvas, screen.geo, toast);
#ifndef CHUBU_DASAI  // у Dasai нет ни приборки, ни «это не данные SimHub»
  } else if (dash && !wifiPreviewUntil) {
    bool flash = shift && (now / SHIFT_FLASH_HALF_PERIOD_MS) % 2 == 0;
    drawDashFrame(canvas, screen.geo, page, tel, extras, trackMap, flash, now);
  } else if (bad && !wifiPreviewUntil) {
    drawBadDataFrame(canvas, screen.geo, reader.lastRejected());
#endif
  } else {
    drawFaceFrame(canvas, screen.geo, face, now);  // негатив — у всего экрана, в displayFlush
  }
  // Началась эмоция — её звук (если он у неё есть, звук включён и выбран в «Настройке»).
  int started = face.takeStarted();
  if (started >= 0 && sound.on && sound.clips) audioPlayClip(dasaiPack().sound(started));
  // Чёрный тип свечения — белым, выведенным наоборот: чёрное на белом.
  displayFlush(look.invert != (!isOled(cfg.display) && themeInverted(liveColor)));
  if (restartAt && static_cast<int32_t>(now - restartAt) >= 0) {
    Serial.flush();
    ESP.restart();
  }

  if (shotRequested) {
    shotRequested = false;
    sendScreenshot();
  }
}
