#pragma once

#include "look.h"
#include "protocol.h"
#include "splash.h"
#include "theme.h"

constexpr unsigned kWifiTunes = 13;
struct WifiDraft {
  LookConfig look;
  SoundConfig sound;
  SplashConfig splash;
  uint8_t color;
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
enum class WifiRequest { Page, Settings, Preview, Save, Close };
bool wifiSettingsStart();
bool wifiStorePassword(const char* hex);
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
