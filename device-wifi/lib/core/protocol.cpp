#include "protocol.h"

#include <string.h>

static const int kBaseFields = 11;  // передача + 10 чисел
static const int kExtFields = 27;   // + трасса, позиция, X, Z и 3×4 параметра шин

static bool isDigit(char c) { return c >= '0' && c <= '9'; }

// Целое со знаком, не более 9 цифр. Дробная часть после '.' или ',' отбрасывается.
static bool parseInt(const char* s, size_t n, int32_t& out) {
  size_t i = 0;
  bool neg = false;
  if (n > 0 && s[0] == '-') {
    neg = true;
    i = 1;
  }
  int32_t v = 0;
  int digits = 0;
  for (; i < n; i++) {
    if (s[i] == '.' || s[i] == ',') {
      i++;
      break;
    }
    if (!isDigit(s[i]) || ++digits > 9) return false;
    v = v * 10 + (s[i] - '0');
  }
  if (digits == 0) return false;
  for (; i < n; i++) {
    if (!isDigit(s[i])) return false;
  }
  out = neg ? -v : v;
  return true;
}

bool parseLine(const char* line, Telemetry& out) {
  if (line[0] != '$') return false;

  const char* fields[kExtFields];
  size_t lens[kExtFields];
  int n = 0;
  const char* start = line + 1;
  for (const char* p = start;; p++) {
    if (*p != ';' && *p != '\0') continue;
    if (n == kExtFields) return false;
    fields[n] = start;
    lens[n] = static_cast<size_t>(p - start);
    n++;
    if (*p == '\0') break;
    start = p + 1;
  }
  if (n != kBaseFields && n != kExtFields) return false;

  if (lens[0] != 1) return false;
  char g = fields[0][0];
  if (g != 'R' && g != 'N' && !(g >= '1' && g <= '9')) return false;

  Telemetry t{};
  t.gear = g;
  t.hasExt = n == kExtFields;
  int32_t* dst[kExtFields - 1] = {
      &t.speed,        &t.rpm,          &t.maxRpm,       &t.curLapMs,     &t.lastLapMs,
      &t.bestLapMs,    &t.deltaMs,      &t.lap,          &t.totalLaps,    &t.position,
      &t.trackId,      &t.trackPos,     &t.carX,         &t.carZ,
      &t.tyreTemp[0],  &t.tyreTemp[1],  &t.tyreTemp[2],  &t.tyreTemp[3],
      &t.tyrePress[0], &t.tyrePress[1], &t.tyrePress[2], &t.tyrePress[3],
      &t.tyreWear[0],  &t.tyreWear[1],  &t.tyreWear[2],  &t.tyreWear[3]};
  for (int i = 1; i < n; i++) {
    if (!parseInt(fields[i], lens[i], *dst[i - 1])) return false;
  }
  out = t;
  return true;
}

// Числовые поля "&X;a;b;c" по порядку в dst. Полей может быть больше count — лишние не читаются.
static bool parseInts(const char* p, int32_t* const* dst, int count) {
  for (int i = 0; i < count; i++) {
    if (*p != ';') return false;
    const char* start = ++p;
    while (*p != ';' && *p != '\0') p++;
    if (!parseInt(start, static_cast<size_t>(p - start), *dst[i])) return false;
  }
  return true;
}

// Пропускает count числовых полей и возвращает начало следующего (текстового) поля или nullptr.
static const char* afterInts(const char* p, int count) {
  for (int i = 0; i < count; i++) {
    if (*p != ';') return nullptr;
    p++;
    while (*p != ';' && *p != '\0') p++;
  }
  return *p == ';' ? p + 1 : nullptr;
}

// Текст до конца строки: обрезается до cap символов, непечатное заменяется на '?'.
static void copyText(const char* src, char* dst, size_t cap) {
  size_t n = 0;
  for (; src[n] != '\0' && n < cap; n++) {
    unsigned char c = static_cast<unsigned char>(src[n]);
    dst[n] = (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : '?';
  }
  dst[n] = '\0';
}

bool parseExtra(const char* line, Extras& out) {
  if (line[0] != '&' || line[1] == '\0') return false;
  const char* p = line + 2;  // сразу за буквой блока
  switch (line[1]) {
    case 'C': {
      CarData c{};
      int32_t* const dst[] = {
          &c.waterTemp, &c.oilTemp,  &c.fuel10,   &c.fuelPct,  &c.fuelLaps10, &c.fuelPerLap100,
          &c.fuelTimeS, &c.throttle, &c.brake,    &c.clutch,   &c.gLong100,   &c.gLat100,
          &c.tc,        &c.abs,      &c.airTemp,  &c.roadTemp, &c.turbo,      &c.drs,
          &c.flag,      &c.maxSpeed, &c.estLapMs, &c.sessionLeftS, &c.brakeBias10, &c.pit};
      if (!parseInts(p, dst, 24)) return false;
      out.car = c;
      out.hasCar = true;
      return true;
    }
    case 'S': {
      SectorData s{};
      int32_t* const dst[] = {&s.index,   &s.lastSectorMs, &s.selfDeltaMs, &s.bestDeltaMs, &s.cur[0],
                              &s.cur[1],  &s.cur[2],       &s.last[0],     &s.last[1],     &s.last[2],
                              &s.best[0], &s.best[1],      &s.best[2]};
      if (!parseInts(p, dst, 13)) return false;
      out.sectors = s;
      out.hasSectors = true;
      return true;
    }
    case 'R': {
      Rival r{};
      int32_t slot = 0;
      int32_t* const dst[] = {&slot, &r.pos, &r.gapMs, &r.bestMs};
      const char* name = afterInts(p, 4);
      if (!parseInts(p, dst, 4) || name == nullptr || slot < 0 || slot >= kRivalSlots) return false;
      copyText(name, r.name, kNameLen);
      out.rivals[slot] = r;
      out.hasRivals = true;
      return true;
    }
    case 'T': {
      TruckData t{};
      int32_t* const dst[] = {&t.speedLimit, &t.blinkLeft, &t.blinkRight,  &t.etaMin,
                              &t.restMin,    &t.wearTruck, &t.wearTrailer, &t.cruise};
      const char* city = afterInts(p, 8);
      if (!parseInts(p, dst, 8) || city == nullptr) return false;
      copyText(city, t.city, kCityLen);
      out.truck = t;
      out.hasTruck = true;
      return true;
    }
    case 'P': {
      PcData pc{};
      int32_t* const dst[] = {&pc.cpuTemp, &pc.cpuLoad, &pc.memLoad, &pc.gpuTemp, &pc.gpuLoad,
                              &pc.gpuFan,  &pc.fps,     &pc.hour,    &pc.minute};
      if (!parseInts(p, dst, 9)) return false;
      out.pc = pc;
      out.hasPc = true;
      return true;
    }
    default:
      // Блок, которого эта прошивка не знает: формула новее. Буква должна быть буквой.
      return line[1] >= 'A' && line[1] <= 'Z' && (*p == ';' || *p == '\0');
  }
}

bool LineReader::feed(char c, Telemetry& out, Extras* extras) {
  if (c == '\r') return false;
  if (c == '\n') {
    bool ok = false;
    if (len_ > 0 || overflow_) {
      buf_[len_] = '\0';
      bool extra = !overflow_ && extras != nullptr && buf_[0] == '&' && parseExtra(buf_, *extras);
      ok = !overflow_ && !extra && parseLine(buf_, out);
      if (!ok && !extra) {
        memcpy(rejected_, buf_, len_ + 1);
        rejectCount_++;
      }
    }
    len_ = 0;
    overflow_ = false;
    return ok;
  }
  if (c == '$') {
    len_ = 0;
    overflow_ = false;
  }
  if (overflow_) return false;
  if (len_ >= kMaxLineLen) {
    overflow_ = true;
    return false;
  }
  buf_[len_++] = c;
  return false;
}
