#pragma once

#include "look.h"
#include "protocol.h"
#include "splash.h"
#include "theme.h"

constexpr unsigned kWifiTunes = 13;
// GET /api/settings and form POST /api/{preview,save} share flat field names.
// In addition to the original fields: speed,pause,invert,lang,brightness,out,
// lrck,bck,din,clips,appearMs,holdMs,smooth,logoEffect,logoAppearMs,logoHoldMs,
// wordSize,display,rotation,sda,scl,sck,mosi,cs,dc,rst,bl,touchPin,
// touchActiveHigh,buzzer,led,ledOn,motionEnabled,motionSda,motionScl,
// motion0..motion3 (accelerate/brake/left/right), emotionMask (16 hex digits).
// pageMask is a decimal bitset for SimHub. installed, pageCount are read-only.
// Preview uses the active wiring. Saving changed wiring returns {"ok":true,"restart":true}.
// Same 7-byte NVS representation as imu.cpp ("imu1").
struct WifiMotion {
  uint8_t enabled = 0;
  int8_t sda = 20, scl = 21;
  int8_t emotions[4] = {-1,-1,-1,-1};
};
static_assert(sizeof(WifiMotion) == 7, "imu1 layout");

struct WifiDraft {
  LookConfig look;
  SoundConfig sound;
  SplashConfig splash;
  DeviceConfig board;
  WifiMotion motion;
  uint64_t emotionMask;
  uint32_t pageMask;
  bool ledOn;
  uint32_t palette[kPaletteColours];
  char tunes[kWifiTunes][kMaxLineLen + 1];
  bool haveLogo;
  uint8_t logo[kLogoBytes];
};

enum class WifiEvent { None, Emotion, Sound, Splash, Color };

// Decode into private scratch initialized from committed settings. Discard on error.
const char* wifiParse(char* form, bool preview, const DeviceConfig& board, int emotionCount,
                      bool (*installed)(int), WifiDraft& draft, WifiEvent& event, int& id);

#ifdef ARDUINO
#include <Arduino.h>
void wifiAppendScalarFields(String& json, const WifiDraft& draft);
enum class WifiRequest { Page, Settings, Preview, Save, Close, Calibrate };
bool wifiSettingsStart();
bool wifiStorePassword(const char* hex, const char* name = nullptr);
bool wifiSettingsActive();
void wifiSettingsPoll();
void wifiSettingsClose();
const char* wifiSettingsSsid();
const char* wifiSettingsIp();
const char* wifiSettingsPassword(); // Device screen and explicit local #WIFI! only.

// Called on the Arduino loop task, never from the HTTP server task.
int wifiDeviceRequest(WifiRequest req, char* form, String& json);
void wifiDeviceClosed();
#endif
