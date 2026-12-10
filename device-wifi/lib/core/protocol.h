#pragma once
#include <stddef.h>
#include <stdint.h>

struct Telemetry {
  char gear;  // 'R', 'N', '1'..'9'
  int32_t speed;
  int32_t rpm;
  int32_t maxRpm;
  int32_t curLapMs;
  int32_t lastLapMs;
  int32_t bestLapMs;
  int32_t deltaMs;
  int32_t lap;
  int32_t totalLaps;
  int32_t position;

  // Расширенные поля. Есть, только если SimHub шлёт полную строку (27 полей вместо 11).
  bool hasExt;
  int32_t trackId;       // число, разное для разных трасс
  int32_t trackPos;      // позиция на круге, 0..1000
  int32_t carX;          // мировые координаты машины, метры
  int32_t carZ;
  int32_t tyreTemp[4];   // FL, FR, RL, RR
  int32_t tyrePress[4];  // десятые доли единицы давления
  int32_t tyreWear[4];   // проценты
};

// Дополнительные данные приходят отдельными строками "&<буква>;..." — у каждой своя частота
// и свой набор полей, а основная строка "$..." остаётся короткой. Числа — целые.

// "&C;..." — машина: 24 числа в порядке полей структуры.
struct CarData {
  int32_t waterTemp, oilTemp;                    // °C
  int32_t fuel10;                                // топливо, десятые доли литра
  int32_t fuelPct;                               // 0..100
  int32_t fuelLaps10;                            // на сколько кругов хватит, десятые
  int32_t fuelPerLap100;                         // расход на круг, сотые доли литра
  int32_t fuelTimeS;                             // на сколько секунд хватит
  int32_t throttle, brake, clutch;               // педали, 0..100
  int32_t gLong100, gLat100;                     // перегрузки, сотые доли g: + разгон, + вправо
  int32_t tc, abs;                               // уровни помощников
  int32_t airTemp, roadTemp;                     // °C
  int32_t turbo;                                 // наддув, 0..100
  int32_t drs;                                   // 0/1
  int32_t flag;                                  // см. FlagCode
  int32_t maxSpeed;
  int32_t estLapMs;                              // ожидаемое время круга
  int32_t sessionLeftS;                          // до конца сессии
  int32_t brakeBias10;                           // баланс тормозов, десятые доли процента
  int32_t pit;                                   // 0/1 — на пит-лейне
};

enum FlagCode { FLAG_NONE = 0, FLAG_GREEN, FLAG_YELLOW, FLAG_BLUE, FLAG_WHITE, FLAG_BLACK, FLAG_CHECKERED, FLAG_ORANGE };

// "&S;index;lastSectorMs;selfDeltaMs;bestDeltaMs;cur×3;last×3;best×3"
struct SectorData {
  int32_t index;         // текущий сектор, 1..3
  int32_t lastSectorMs;  // время только что пройденного сектора
  int32_t selfDeltaMs;   // к своему лучшему сектору
  int32_t bestDeltaMs;   // к лучшему сектору сессии
  int32_t cur[3];        // секторы текущего круга (ещё не пройденные — 0)
  int32_t last[3];       // секторы прошлого круга
  int32_t best[3];       // лучшие секторы
};

// "&R;slot;pos;gapMs;bestMs;name" — соперник рядом на трассе. Слоты 0..2 — впереди
// (0 — ближайший), 3..5 — позади (3 — ближайший). pos == 0 — слот пуст. Имя — до конца строки.
const int kRivalSlots = 6;
const size_t kNameLen = 10;
struct Rival {
  int32_t pos;
  int32_t gapMs;   // со знаком: впереди — отрицательный
  int32_t bestMs;
  char name[kNameLen + 1];
};

// "&T;limit;blinkL;blinkR;etaMin;restMin;wearTruck;wearTrailer;cruise;city" — грузовик (ETS2/ATS).
const size_t kCityLen = 14;
struct TruckData {
  int32_t speedLimit;
  int32_t blinkLeft, blinkRight;  // 0/1
  int32_t etaMin;                 // до места назначения
  int32_t restMin;                // до обязательного отдыха
  int32_t wearTruck, wearTrailer; // износ, проценты
  int32_t cruise;                 // скорость круиз-контроля, 0 — выключен
  char city[kCityLen + 1];
};

// "&P;cpuTemp;cpuLoad;mem;gpuTemp;gpuLoad;gpuFan;fps;hour;minute" — компьютер.
struct PcData {
  int32_t cpuTemp, cpuLoad, memLoad, gpuTemp, gpuLoad, gpuFan, fps, hour, minute;
};

struct Extras {
  bool hasCar, hasSectors, hasRivals, hasTruck, hasPc;
  CarData car;
  SectorData sectors;
  Rival rivals[kRivalSlots];
  TruckData truck;
  PcData pc;
};

// Самые длинные строки — команды с мелодиями (#TUNE); телеметрия короче 200 символов.
const size_t kMaxLineLen = 400;

// line — строка без завершающего '\n'. При ошибке out не меняется.
bool parseLine(const char* line, Telemetry& out);

// Строка "&...". true — строка принята: разобрана или относится к блоку, которого эта прошивка
// не знает (формула новее прошивки — это не ошибка). Лишние числовые поля в конце игнорируются.
// false — не "&"-строка или блок повреждён; out при этом не меняется.
bool parseExtra(const char* line, Extras& out);

class LineReader {
 public:
  // Принимает один байт. true — получена и разобрана целая строка телеметрии "$...".
  // Строки "&..." уходят в extras; без extras они считаются непонятыми.
  bool feed(char c, Telemetry& out, Extras* extras = nullptr);
  const char* lastRejected() const { return rejected_; }
  uint32_t rejectCount() const { return rejectCount_; }

 private:
  char buf_[kMaxLineLen + 1] = "";
  char rejected_[kMaxLineLen + 1] = "";
  size_t len_ = 0;
  bool overflow_ = false;
  uint32_t rejectCount_ = 0;
};
