#include "imu.h"
#include <Wire.h>
#include "emotions.h"
#include "motion.h"

namespace {
struct ImuConfig {
  uint8_t enabled = 0;
  int8_t sda = 20, scl = 21;
  int8_t emotions[4] = {-1,-1,-1,-1};
};
ImuConfig config;
MotionDetector detector;
bool wheel, ownsBus, busReady;
uint8_t address;
uint32_t due, lastSample;
MotionEvent lastEvent = MotionNone;

bool usable(long p) { return (p >= 0 && p <= 8) || p == 10 || p == 20 || p == 21; }

bool compatible(const ImuConfig& c, const DeviceConfig& board, const SoundConfig& sound) {
  if (!c.enabled) return true;
  int sda = isOled(board.display) ? board.sda : c.sda;
  int scl = isOled(board.display) ? board.scl : c.scl;
  if (!usable(sda) || !usable(scl) || sda == scl) return false;
  auto collides = [&](int pin) { return pin == sda || pin == scl; };
  if (collides(board.touch) || collides(board.led) || collides(board.buzzer)) return false;
  if (!isOled(board.display)) {
    for (int pin : {board.sck, board.mosi, board.dc, board.cs, board.rst, board.bl})
      if (collides(pin)) return false;
  }
  return sound.out != SOUND_I2S || !(collides(sound.lrck) || collides(sound.bck) || collides(sound.din));
}

void restart(const DeviceConfig& board, const SoundConfig& sound) {
  if (ownsBus) Wire.end();
  ownsBus = busReady = false;
  address = 0;
  lastEvent = MotionNone;
  detector = MotionDetector{};
  due = millis();
  wheel = board.display == DISPLAY_GC9A01;
  if (!config.enabled || !compatible(config, board, sound)) return;
  if (isOled(board.display)) busReady = true; // U8g2 owns Wire.
  else busReady = ownsBus = Wire.begin(config.sda, config.scl, 400000);
}

bool readRegs(uint8_t addr, uint8_t reg, uint8_t* data, uint8_t count) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(addr, count) != count) return false;
  for (int i = 0; i < count; ++i) data[i] = Wire.read();
  return true;
}

bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool configure(uint8_t addr) {
  uint8_t id;
  return readRegs(addr, 0x75, &id, 1) && id == 0x68 &&
         writeReg(addr, 0x6B, 1) && writeReg(addr, 0x6C, 0) &&
         writeReg(addr, 0x1A, 3) && writeReg(addr, 0x19, 19) &&
         writeReg(addr, 0x1B, 0) && writeReg(addr, 0x1C, 0);
}

bool parse(const char* p, ImuConfig& next) {
  long v[7];
  for (int i = 0; i < 7; ++i) {
    char* end;
    v[i] = strtol(p, &end, 10);
    if (end == p || *end != (i == 6 ? '\0' : ';')) return false;
    p = end + 1;
  }
  if ((v[0] != 0 && v[0] != 1) || !usable(v[1]) || !usable(v[2]) || v[1] == v[2]) return false;
  next.enabled = v[0]; next.sda = v[1]; next.scl = v[2];
  for (int i = 0; i < 4; ++i) {
    if (v[i+3] < -1 || v[i+3] >= kEmotionCount || retiredEmotion(v[i+3])) return false;
    next.emotions[i] = v[i+3];
  }
  return true;
}
}

void imuBegin(Preferences& prefs, const DeviceConfig& board, const SoundConfig& sound) {
  ImuConfig saved;
  if (prefs.getBytesLength("imu1") == sizeof saved &&
      prefs.getBytes("imu1", &saved, sizeof saved) == sizeof saved) config = saved;
  for (auto& id : config.emotions) if (retiredEmotion(id)) id = -1;
  restart(board, sound);
}

bool imuPinsCompatible(const DeviceConfig& board, const SoundConfig& sound) {
  return compatible(config, board, sound);
}

const char* imuStatus() {
  return !config.enabled ? "off" : !address ? "missing" : detector.ready() ? "ready" : "calibrating";
}
bool imuCalibrate() {
  if (!address) return false;
  detector = MotionDetector{};
  lastEvent = MotionNone;
  return true;
}
bool imuCommand(const char* line, Preferences& prefs, const DeviceConfig& board, const SoundConfig& sound) {
  if (!strcmp(line, "#IMU?")) {
    Serial.printf("IMU;%d;%d;%d;%d;%d;%d;%d\n", config.enabled, config.sda, config.scl,
                  config.emotions[0], config.emotions[1], config.emotions[2], config.emotions[3]);
  } else if (!strncmp(line, "#IMU;", 5)) {
    ImuConfig next;
    if (!parse(line+5, next) || !compatible(next, board, sound)) Serial.println("IMU ERR");
    else if (!memcmp(&next, &config, sizeof next)) Serial.println("IMU OK");
    else if (prefs.putBytes("imu1", &next, sizeof next) != sizeof next) Serial.println("IMU ERR");
    else {
      bool reinit = next.enabled != config.enabled || next.sda != config.sda || next.scl != config.scl;
      config = next;
      if (reinit) restart(board, sound);
      Serial.println("IMU OK");
    }
  } else if (!strcmp(line, "#IMUSTATE?")) {
    const char* state = imuStatus();
    Serial.printf("IMUSTATE;%s;%d;%d\n", state, address, (int)lastEvent);
  } else if (!strcmp(line, "#IMUCAL")) {
    Serial.println(imuCalibrate() ? "IMU OK" : "IMU ERR");
  } else return false;
  return true;
}

int imuPoll(uint32_t now) {
  if (!busReady || (int32_t)(now - due) < 0) return -1;
  if (!address) {
    for (uint8_t addr : {0x68, 0x69}) if (configure(addr)) { address = addr; break; }
    due = now + (address ? 100 : 1500);
    lastSample = now;
    return -1;
  }
  uint8_t data[14];
  if (!readRegs(address, 0x3B, data, sizeof data)) {
    address = 0;
    detector = MotionDetector{};
    lastEvent = MotionNone;
    due = now + 1500;
    return -1;
  }
  auto axis = [&](int i) { return (int16_t)((uint16_t(data[i]) << 8) | data[i+1]); };
  MotionSample s = {axis(0)/16384.f,axis(2)/16384.f,axis(4)/16384.f,
                    axis(8)/131.f,axis(10)/131.f,axis(12)/131.f};
  float dt = fminf((now - lastSample)*0.001f, 0.1f);
  lastSample = now;
  due = now + 20;
  MotionEvent event = detector.update(s, wheel, dt);
  if (event == MotionNone) return -1;
  lastEvent = event;
  return config.emotions[event];
}

