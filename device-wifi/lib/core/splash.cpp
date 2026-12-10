#include "splash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dasaipack.h"

// Новые поля — после прежних: запись прежней прошивки (kSplashConfigV1Size байт) читается как есть.
static_assert(offsetof(SplashConfig, font) == 57 && kSplashConfigV1Size == 58, "прежняя запись заставки — 58 байт");

SplashConfig defaultSplash() {
  SplashConfig c{};
  c.on = false;
  c.effect = SPLASH_FADE;
  c.appearMs = 1500;
  c.smooth = 8;
  c.holdMs = 1500;
  c.text[0] = '\0';
  c.font = 0;
  c.show = SHOW_WORD;
  c.logoEffect = SPLASH_FADE;
  c.logoAppearMs = 1500;
  c.logoHoldMs = 1500;
  return c;
}

// Следующий знак UTF-8: код и длина в байтах; 0 — неправильная последовательность.
static int utf8Next(const unsigned char* p, uint32_t& code) {
  if (p[0] < 0x80) {
    code = p[0];
    return 1;
  }
  if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
    code = ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu);
    return code >= 0x80 ? 2 : 0;
  }
  if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
    code = ((p[0] & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu);
    return code >= 0x800 ? 3 : 0;
  }
  return 0;
}

bool splashTextOk(const char* text) {
  size_t len = strlen(text);
  if (len > kSplashTextMax) return false;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
  while (*p) {
    uint32_t code;
    int n = utf8Next(p, code);
    if (n == 0) return false;
    bool ascii = code >= 0x20 && code <= 0x7E && code != ';';
    bool cyrillic = code >= 0x400 && code <= 0x45F;
    if (!ascii && !cyrillic) return false;
    p += n;
  }
  return true;
}

bool splashTextAscii(const char* text) {
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text); *p; p++) {
    if (*p >= 0x80) return false;
  }
  return true;
}

int utf8Count(const char* s) {
  int count = 0;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p; p++) count += (*p & 0xC0) != 0x80;
  return count;
}

int utf8ByteOf(const char* s, int index) {
  int count = -1;
  for (int i = 0; s[i]; i++) {
    if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 && ++count == index) return i;
  }
  return static_cast<int>(strlen(s));
}

uint32_t utf8CodeAt(const char* s, int index) {
  uint32_t code = 0;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(s + utf8ByteOf(s, index));
  if (*p && utf8Next(p, code)) return code;
  return 0;
}

// Целые поля через ';' до слова: "#SPLASH;1;0;1500;8;1500;0;0;0;1500;1500;Honda" или прежнее
// "#SPLASH;1;0;1500;8;1500;Honda". В слове «;» не бывает, поэтому вид узнаётся по числу полей.
bool parseSplash(const char* line, SplashConfig& out) {
  static const char kPrefix[] = "#SPLASH;";
  if (strncmp(line, kPrefix, sizeof kPrefix - 1) != 0) return false;
  const char* p = line + sizeof kPrefix - 1;
  int fields = 1;
  for (const char* q = p; *q; q++) fields += *q == ';';
  int numbers = fields - 1;
  if (numbers != 5 && numbers != 10 && numbers != 11) return false;
  long v[11] = {0, 0, 0, 0, 0, 0, SHOW_WORD, SPLASH_FADE, 1500, 1500};
  for (int i = 0; i < numbers; i++) {
    char* end;
    v[i] = strtol(p, &end, 10);
    if (end == p || *end != ';') return false;
    p = end + 1;
  }
  if ((v[0] != 0 && v[0] != 1) || v[1] < 0 || v[1] >= kSplashEffects || v[2] < 100 || v[2] > 10000 || v[3] < 1 || v[3] > 10 ||
      v[4] < 0 || v[4] > 10000)
    return false;
  if (v[5] < 0 || v[5] >= kSplashFonts || v[6] < 0 || v[6] >= kSplashShows || v[7] < 0 || v[7] >= kSplashEffects ||
      v[8] < 100 || v[8] > 10000 || v[9] < 0 || v[9] > 10000 || (numbers == 11 && (v[10] < 25 || v[10] > 100)))
    return false;
  bool word = v[6] != SHOW_LOGO;
  if (!splashTextOk(p) || (v[0] == 1 && word && !*p)) return false;  // включена со словом — слово нужно
  SplashConfig c{};
  c.on = v[0] == 1;
  c.effect = static_cast<uint8_t>(v[1]);
  c.appearMs = static_cast<uint16_t>(v[2]);
  c.smooth = static_cast<uint8_t>(v[3]);
  c.holdMs = static_cast<uint16_t>(v[4]);
  strncpy(c.text, p, kSplashTextMax);
  c.text[kSplashTextMax] = '\0';
  c.font = static_cast<uint8_t>(v[5]);
  c.show = static_cast<uint8_t>(v[6]);
  c.logoEffect = static_cast<uint8_t>(v[7]);
  c.logoAppearMs = static_cast<uint16_t>(v[8]);
  c.logoHoldMs = static_cast<uint16_t>(v[9]);
  c.wordSize = static_cast<uint8_t>(v[10]);
  out = c;
  return true;
}

void formatSplash(const SplashConfig& c, char* buf, size_t n) {
  char sizeField[8] = {};
  if (c.wordSize) snprintf(sizeField, sizeof sizeField, "%u;", c.wordSize);
  snprintf(buf, n, "%d;%u;%u;%u;%u;%u;%u;%u;%u;%u;%s%s", c.on ? 1 : 0, c.effect, c.appearMs, c.smooth, c.holdMs, c.font, c.show,
           c.logoEffect, c.logoAppearMs, c.logoHoldMs, sizeField, c.text);
}

int splashEase(uint16_t appearMs, uint8_t smooth, uint32_t t) {
  if (t >= appearMs) return 1000;
  // мягкий разгон и торможение: 3x^2 - 2x^3
  int64_t x = static_cast<int64_t>(t) * 1000 / (appearMs ? appearMs : 1);
  int64_t eased = (3 * x * x * 1000 - 2 * x * x * x) / 1000000;
  int steps = 2 + (smooth > 10 ? 9 : (smooth ? smooth - 1 : 0)) * 62 / 9;  // 2..64 ступени
  int level = static_cast<int>(eased * steps / 1000);
  return level * 1000 / steps;
}

int splashProgress(const SplashConfig& c, uint32_t t) { return splashEase(c.appearMs, c.smooth, t); }

int splashParts(const SplashConfig& c, bool haveLogo, SplashPart out[2]) {
  const SplashPart word{false, c.effect, c.appearMs, c.holdMs};
  const SplashPart logo{true, c.logoEffect, c.logoAppearMs, c.logoHoldMs};
  bool hasWord = c.text[0] != '\0';
  int n = 0;
  switch (c.show) {
    case SHOW_LOGO:
      if (haveLogo) out[n++] = logo;
      break;
    case SHOW_WORD_LOGO:
      if (hasWord) out[n++] = word;
      if (haveLogo) out[n++] = logo;
      break;
    case SHOW_LOGO_WORD:
      if (haveLogo) out[n++] = logo;
      if (hasWord) out[n++] = word;
      break;
    default:
      if (hasWord) out[n++] = word;
      break;
  }
  return n;
}

uint32_t splashLength(const SplashConfig& c, bool haveLogo) {
  SplashPart parts[2];
  uint32_t total = 0;
  for (int i = splashParts(c, haveLogo, parts) - 1; i >= 0; i--) total += static_cast<uint32_t>(parts[i].appearMs) + parts[i].holdMs;
  return total;
}

int splashPartAt(const SplashConfig& c, bool haveLogo, uint32_t t, uint32_t& local) {
  SplashPart parts[2];
  int n = splashParts(c, haveLogo, parts);
  for (int i = 0; i < n; i++) {
    uint32_t len = static_cast<uint32_t>(parts[i].appearMs) + parts[i].holdMs;
    if (t < len) {
      local = t;
      return i;
    }
    t -= len;
  }
  return -1;
}

bool logoEmpty(const uint8_t* logo) {
  for (size_t i = 0; i < kLogoBytes; i++) {
    if (logo[i]) return false;
  }
  return true;
}

uint32_t logoCrc(const uint8_t* logo) { return dasaiCrc32(logo, kLogoBytes); }

static int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool LogoUpload::chunk(const char* line) {
  static const char kPrefix[] = "#LOGO;";
  if (strncmp(line, kPrefix, sizeof kPrefix - 1) != 0) return false;
  char* end;
  const char* p = line + sizeof kPrefix - 1;
  long off = strtol(p, &end, 10);
  if (end == p || *end != ';' || off < 0 || off % kLogoChunk != 0 || off >= static_cast<long>(kLogoBytes)) return false;
  const char* hex = end + 1;
  if (strlen(hex) != kLogoChunk * 2) return false;
  uint8_t bytes[kLogoChunk];
  for (size_t i = 0; i < kLogoChunk; i++) {
    int hi = hexDigit(hex[2 * i]), lo = hexDigit(hex[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    bytes[i] = static_cast<uint8_t>(hi << 4 | lo);
  }
  memcpy(draft_ + off, bytes, kLogoChunk);
  got_[off / kLogoChunk] = true;
  return true;
}

bool LogoUpload::commit(const char* line, uint8_t* out) {
  static const char kPrefix[] = "#LOGO!;";
  if (strncmp(line, kPrefix, sizeof kPrefix - 1) != 0) return false;
  char* end;
  const char* p = line + sizeof kPrefix - 1;
  unsigned long crc = strtoul(p, &end, 10);
  if (end == p || *end != '\0') return false;
  for (bool got : got_) {
    if (!got) return false;
  }
  if (crc != logoCrc(draft_)) return false;
  memcpy(out, draft_, kLogoBytes);
  for (bool& got : got_) got = false;
  return true;
}

bool logoChunkReply(const uint8_t* logo, const char* line, char* buf, size_t n) {
  static const char kPrefix[] = "#LOGO?;";
  if (strncmp(line, kPrefix, sizeof kPrefix - 1) != 0) return false;
  char* end;
  const char* p = line + sizeof kPrefix - 1;
  long off = strtol(p, &end, 10);
  if (end == p || *end != '\0' || off < 0 || off % kLogoChunk != 0 || off >= static_cast<long>(kLogoBytes)) return false;
  int at = snprintf(buf, n, "LOGO;%ld;", off);
  if (at < 0 || static_cast<size_t>(at) + kLogoChunk * 2 + 1 > n) return false;
  static const char kHex[] = "0123456789ABCDEF";
  for (size_t i = 0; i < kLogoChunk; i++) {
    buf[at++] = kHex[logo[off + i] >> 4];
    buf[at++] = kHex[logo[off + i] & 0x0F];
  }
  buf[at] = '\0';
  return true;
}
