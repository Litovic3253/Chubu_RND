#include "wifi_settings.h"
#include "melody.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

bool decode(char* s) {
  char* out = s;
  while (*s) {
    if (*s == '%') {
      int a = hexDigit(s[1]);
      if (a < 0 || !s[1]) return false;
      int b = hexDigit(s[2]);
      if (b < 0 || (a == 0 && b == 0)) return false;
      *out++ = char(a * 16 + b);
      s += 3;
    } else {
      *out++ = *s == '+' ? ' ' : *s;
      ++s;
    }
  }
  *out = 0;
  return true;
}

bool decimal(const char* s, int low, int high, int& result) {
  bool neg = *s == '-';
  if (neg) ++s;
  if (!*s) return false;
  unsigned v = 0, limit = neg ? unsigned(low < 0 ? -low : 0) : unsigned(high);
  do {
    if (*s < '0' || *s > '9') return false;
    v = v * 10 + unsigned(*s - '0');
    if (v > limit) return false;
  } while (*++s);
  result = neg ? -int(v) : int(v);
  return result >= low && result <= high;
}

bool parseFlag(const char* s, bool& out) {
  if (!strcmp(s,"1") || !strcmp(s,"true")) out = true;
  else if (!strcmp(s,"0") || !strcmp(s,"false")) out = false;
  else return false;
  return true;
}

// The form reader and settings response use the same scalar field contract.
template<class Draft, class Visitor>
void scalarFields(Draft& d, Visitor& v) {
  v.number("speed", d.look.speed, 50, 200);
  v.number("pause", d.look.pauseS, 0, 60);
  v.flag("invert", d.look.invert);
  v.number("lang", d.look.lang, 0, 1);
  v.number("brightness", d.look.brightness, 1, 10);
  v.number("color", d.board.color, 0, kThemeCount-1);
  v.flag("sound", d.sound.on);
  v.number("volume", d.sound.volume, 1, 10);
  v.number("out", d.sound.out, 0, SOUND_I2S);
  v.number("lrck", d.sound.lrck, -1, 21);
  v.number("bck", d.sound.bck, -1, 21);
  v.number("din", d.sound.din, -1, 21);
  v.flag("clips", d.sound.clips);
  v.flag("splash", d.splash.on);
  v.number("font", d.splash.font, 0, kSplashFonts-1);
  v.number("bootEffect", d.splash.effect, 0, kSplashEffects-1);
  v.number("show", d.splash.show, 0, kSplashShows-1);
  v.number("appearMs", d.splash.appearMs, 100, 10000);
  v.number("holdMs", d.splash.holdMs, 0, 10000);
  v.number("smooth", d.splash.smooth, 1, 10);
  v.number("logoEffect", d.splash.logoEffect, 0, kSplashEffects-1);
  v.number("logoAppearMs", d.splash.logoAppearMs, 100, 10000);
  v.number("logoHoldMs", d.splash.logoHoldMs, 0, 10000);
  v.number("wordSize", d.splash.wordSize, 0, 100);
  v.number("display", d.board.display, 0, kDisplayKindCount-1);
  v.number("rotation", d.board.rotation, 0, 3);
  v.number("sda", d.board.sda, -1, 21);
  v.number("scl", d.board.scl, -1, 21);
  v.number("sck", d.board.sck, -1, 21);
  v.number("mosi", d.board.mosi, -1, 21);
  v.number("cs", d.board.cs, -1, 21);
  v.number("dc", d.board.dc, -1, 21);
  v.number("rst", d.board.rst, -1, 21);
  v.number("bl", d.board.bl, -1, 21);
  v.number("touchPin", d.board.touch, -1, 21);
  v.number("buzzer", d.board.buzzer, -1, 21);
  v.number("led", d.board.led, -1, 21);
  v.flag("touchActiveHigh", d.board.touchActiveHigh);
  v.flag("ledOn", d.ledOn);
  v.flag("motionEnabled", d.motion.enabled);
  v.number("motionSda", d.motion.sda, 0, 21);
  v.number("motionScl", d.motion.scl, 0, 21);
}

struct ScalarReader {
  const char* key;
  const char* value;
  bool matched;
  bool valid;

  template<class T>
  void number(const char* name, T& dest, int low, int high) {
    if (strcmp(name, key)) return;
    matched = true;
    int parsed;
    valid = decimal(value, low, high, parsed);
    if (valid) dest = parsed;
  }

  template<class T>
  void flag(const char* name, T& dest) {
    if (strcmp(name, key)) return;
    matched = true;
    bool parsed;
    valid = parseFlag(value, parsed);
    if (valid) dest = parsed;
  }
};

bool motionCompatible(const WifiDraft& d) {
  const auto& m = d.motion;
  auto usable = [](int p) { return (p >= 0 && p <= 8) || p == 10 || p == 20 || p == 21; };
  if (!usable(m.sda) || !usable(m.scl) || m.sda == m.scl) return false;
  if (!m.enabled) return true;
  const auto& b = d.board;
  bool shared = isOled(b.display);
  int sda = shared ? b.sda : m.sda, scl = shared ? b.scl : m.scl;
  const int pins[] = {b.touch,b.buzzer,b.led,b.sck,b.mosi,b.cs,b.dc,b.rst,b.bl};
  for (unsigned i = 0; i < (shared ? 3u : sizeof pins / sizeof *pins); ++i)
    if (pins[i] == sda || pins[i] == scl) return false;
  const int audio[] = {d.sound.lrck,d.sound.bck,d.sound.din};
  if (d.sound.out == SOUND_I2S)
    for (int p : audio) if (p == sda || p == scl) return false;
  return true;
}

bool decimalMask(const char* value, uint32_t& result) {
  if (!*value) return false;
  uint32_t mask = 0;
  for (; *value; ++value) {
    unsigned digit = unsigned(*value - '0');
    if (digit > 9 || mask > (UINT32_MAX - digit) / 10) return false;
    mask = mask * 10 + digit;
  }
  result = mask;
  return true;
}

bool paletteValue(char* p, uint32_t* rgb) {
  for (int i = 0; i < kPaletteColours; ++i) {
    char* comma = strchr(p, ',');
    if (bool(comma) != (i + 1 < kPaletteColours)) return false;
    if (comma) *comma = 0;
    int n;
    if (!decimal(p, 0, 0xffffff, n)) return false;
    rgb[i] = n;
    if (comma) p = comma + 1;
  }
  return true;
}
}

const char* wifiParse(char* form, bool preview, const DeviceConfig& board, int count,
                      bool (*installed)(int), WifiDraft& d, WifiEvent& event, int& id) {
  enum {Palette, Idle, Intro, Touch, Double, Motion0, Motion1, Motion2, Motion3,
        EmotionMask, PageMask, Word, Logo, Event, Id, Tune};
  static const char* const names[] = {"palette","idle","intro","touch","doubleTouch",
    "motion0","motion1","motion2","motion3","emotionMask","pageMask","word","logo","event","id"};
  const char* seen[80];
  unsigned seenCount = 0;
  d.board = board;
  event = WifiEvent::None;
  id = -1;
  for (char* p = form; p;) {
    char* end = strchr(p, '&');
    if (end) *end++ = 0;
    char* value = strchr(p, '=');
    if (!value) return "form";
    *value++ = 0;
    if (!decode(value) || !decode(p)) return "encoding";
    for (unsigned i = 0; i < seenCount; ++i)
      if (!strcmp(seen[i],p)) return "duplicate field";
    if (seenCount == sizeof seen / sizeof *seen) return "field";
    seen[seenCount++] = p;
    ScalarReader scalar{p, value, false, false};
    scalarFields(d, scalar);
    if (scalar.matched) {
      if (!scalar.valid) return p;
      p = end;
      continue;
    }
    int key = 0;
    while (key < Tune && strcmp(names[key],p)) ++key;
    if (key == Tune) {
      int slot;
      if (strncmp(p,"tune",4) || (p[4]=='0' && p[5]) || !decimal(p+4,0,kWifiTunes-1,slot) || p[4]=='-') return "field";
      key += slot;
    }
    int n = 0;
    switch (key) {
      case Palette: if (!paletteValue(value,d.palette)) return "palette"; break;
      case Idle: case Intro: case Touch: case Double: {
        int low = key == Idle ? int(IDLE_RANDOM_DASAI) : key == Intro ? int(ACTION_NONE) : int(ACTION_RANDOM_DASAI);
        if (!decimal(value,low,count-1,n) || (n >= 0 && !installed(n))) return names[key];
        (key==Idle ? d.look.idle : key==Intro ? d.look.intro : key==Touch ? d.look.touch : d.look.doubleTouch) = n;
        break;
      }
      case Motion0: case Motion1: case Motion2: case Motion3:
        if (!decimal(value,-1,count-1,n) || (n >= 0 && !installed(n))) return names[key];
        d.motion.emotions[key-Motion0] = n;
        break;
      case EmotionMask:
        if (strlen(value) != 16) return "emotionMask";
        d.emotionMask = 0;
        for (const char* q = value; *q; ++q) {
          int nibble = hexDigit(*q);
          if (nibble < 0) return "emotionMask";
          d.emotionMask = (d.emotionMask << 4) | unsigned(nibble);
        }
        break;
      case PageMask: if (!decimalMask(value,d.pageMask)) return "pageMask"; break;
      case Word: if (!splashTextOk(value)) return "word"; strcpy(d.splash.text,value); break;
      case Logo:
        if (!*value) { d.haveLogo=false; memset(d.logo,0,sizeof d.logo); break; }
        if (strlen(value)!=2*kLogoBytes) return "logo";
        for (size_t i=0; i<kLogoBytes; ++i) {
          int a=hexDigit(value[i*2]), b=hexDigit(value[i*2+1]);
          if (a<0 || b<0) return "logo";
          d.logo[i]=uint8_t(a*16+b);
        }
        d.haveLogo=!logoEmpty(d.logo);
        break;
      case Event:
        if (!preview) return "event";
        if (!strcmp(value,"emotion")) event=WifiEvent::Emotion;
        else if (!strcmp(value,"sound")) event=WifiEvent::Sound;
        else if (!strcmp(value,"color")) event=WifiEvent::Color;
        else if (!strcmp(value,"splash")) event=WifiEvent::Splash;
        else return "event";
        break;
      case Id: if (!preview || !decimal(value,-1,255,id)) return "id"; break;
      default: {
        Note probe[kMaxNotes];
        if (strlen(value)>kMaxLineLen || parseMelody(value,probe,kMaxNotes)<0) return "tune";
        strcpy(d.tunes[key-Tune],value);
      }
    }
    p = end;
  }
  char line[160];
  strcpy(line,"#CFG2;"); formatConfig(d.board,line+6,sizeof line-6);
  if (!parseConfig(line,d.board)) return "hardware";
  strcpy(line,"#LOOK;"); formatLook(d.look,line+6,sizeof line-6);
  if (!parseLook(line,d.look,count)) return "look";
  strcpy(line,"#SOUND;"); formatSound(d.sound,line+7,sizeof line-7);
  if (!parseSound(line,d.board,d.sound)) return "sound";
  if (d.sound.out == SOUND_I2S && (d.board.led == d.sound.lrck ||
      d.board.led == d.sound.bck || d.board.led == d.sound.din)) return "led";
  if (!motionCompatible(d)) return "motion";
  strcpy(line,"#SPLASH;"); formatSplash(d.splash,line+8,sizeof line-8);
  if (!parseSplash(line,d.splash)) return "splash";
  if (preview && event == WifiEvent::None) return "event";
  if (event == WifiEvent::Emotion && (id<0 || id>=count || !installed(id))) return "id";
  if (event == WifiEvent::Sound && (id<0 || id>=int(kWifiTunes))) return "id";
  if (event == WifiEvent::Splash && !splashLength(d.splash,d.haveLogo)) return "empty splash";
  return nullptr;
}

#ifdef ARDUINO
#include <WiFi.h>
#include <Preferences.h>
#include <esp_http_server.h>
#include <esp_system.h>
#include <memory>
#include <strings.h>
#include "wifi_page.generated.h"

void wifiAppendScalarFields(String& json, const WifiDraft& d) {
  struct Writer {
    String& json;
    void key(const char* name) {
      json += ",\""; json += name; json += "\":";
    }
    void number(const char* name, int value, int, int) {
      key(name); json += value;
    }
    void flag(const char* name, bool value) {
      key(name); json += value ? "true" : "false";
    }
  } writer{json};
  scalarFields(d, writer);
}

namespace {
constexpr size_t maxBody = 24 * 1024; // All 13 tunes and the logo, even with percent encoding.
httpd_handle_t server;
char apName[24], apKey[21], apIp[16];
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
SemaphoreHandle_t answered;
bool accepting;
struct Request {
  WifiRequest kind;
  char* body;
  String json;
  int status;
};
Request* pending; // One synchronous httpd worker. Only loop() accesses hardware and NVS.

esp_err_t reply(httpd_req_t* r, const char* status, const char* body) {
  httpd_resp_set_status(r,status);
  httpd_resp_set_type(r,"application/json");
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  httpd_resp_set_hdr(r,"Connection","close");
  httpd_resp_sendstr(r,body);
  return ESP_FAIL; // close after sending, including requests with unread bodies
}

esp_err_t handleHttp(httpd_req_t* r) {
  char hdr[96], host[24], origin[40];
  snprintf(host,sizeof host,"%s:80",apIp);
  if (httpd_req_get_hdr_value_str(r,"Host",hdr,sizeof hdr)!=ESP_OK ||
      (strcmp(hdr,apIp) && strcmp(hdr,host))) return reply(r,"403 Forbidden","{\"error\":\"host\"}");
  if (httpd_req_get_hdr_value_len(r,"Origin")) {
    if (httpd_req_get_hdr_value_str(r,"Origin",hdr,sizeof hdr)!=ESP_OK)
      return reply(r,"403 Forbidden","{\"error\":\"origin\"}");
    snprintf(origin,sizeof origin,"http://%s",apIp);
    if (strcmp(hdr,origin) && strcmp(hdr,(String(origin)+":80").c_str()))
      return reply(r,"403 Forbidden","{\"error\":\"origin\"}");
  }
  WifiRequest kind = *static_cast<const WifiRequest*>(r->user_ctx);
  std::unique_ptr<char[]> body;
  if (kind==WifiRequest::Preview || kind==WifiRequest::Save) {
    if (httpd_req_get_hdr_value_str(r,"Content-Type",hdr,sizeof hdr)!=ESP_OK)
      return reply(r,"415 Unsupported Media Type","{\"error\":\"content type\"}");
    if (char* params=strchr(hdr,';')) *params=0;
    if (strcasecmp(hdr,"application/x-www-form-urlencoded"))
      return reply(r,"415 Unsupported Media Type","{\"error\":\"content type\"}");
    if (r->content_len > maxBody) return reply(r,"413 Payload Too Large","{\"error\":\"size\"}");
    body.reset(new(std::nothrow) char[r->content_len+1]);
    if (!body) return reply(r,"503 Service Unavailable","{\"error\":\"memory\"}");
    size_t read=0;
    uint32_t start=millis();
    while (read<r->content_len) {
      if (millis()-start>=5000) return reply(r,"408 Request Timeout","{\"error\":\"timeout\"}");
      int n=httpd_req_recv(r,body.get()+read,r->content_len-read);
      if (n<=0) return ESP_FAIL;
      read+=n;
    }
    if (memchr(body.get(),0,read)) return reply(r,"400 Bad Request","{\"error\":\"encoding\"}");
    body[read]=0;
  } else if (r->content_len) return reply(r,"400 Bad Request","{\"error\":\"body\"}");

  Request work{kind,body.get(),String(),503};
  portENTER_CRITICAL(&lock);
  bool ok=accepting;
  if (ok) pending=&work;
  portEXIT_CRITICAL(&lock);
  if (ok) xSemaphoreTake(answered,portMAX_DELAY);
  if (!ok || work.status==503) return reply(r,"503 Service Unavailable","{\"error\":\"unavailable\"}");
  if (kind==WifiRequest::Page) {
    httpd_resp_set_type(r,"text/html; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    return httpd_resp_send(r,reinterpret_cast<const char*>(kWifiPage),sizeof(kWifiPage));
  }
  return reply(r,work.status==200 ? "200 OK" : work.status==400 ? "400 Bad Request" : "500 Internal Server Error",
               work.json.length() ? work.json.c_str() : "{\"ok\":true}");
}

void radioOff() {
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  memset(apKey,0,sizeof apKey);
}
}

bool wifiSettingsActive() { return server!=nullptr; }
const char* wifiSettingsSsid() { return apName; }
const char* wifiSettingsIp() { return apIp; }
const char* wifiSettingsPassword() { return apKey; }

// USB provisioning. Hex keeps protocol delimiters out of the serial line.
bool wifiStorePassword(const char* hex, const char* name) {
  if (name && (!*name || strlen(name)>20 || strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(name))) return false;
  size_t n=strlen(hex);
  if(n<16 || n>40 || n%2) return false;
  char value[21]={};
  for(size_t i=0;i<n;i+=2) {
    int a=hexDigit(hex[i]), b=hexDigit(hex[i+1]);
    if(a<0 || b<0) return false;
    int c=a*16+b;
    if(c<33 || c>126) return false;
    value[i/2]=char(c);
  }
  Preferences storage;
  if(!storage.begin("chubu-wifi",false)) return false;
  if (storage.putString("key",value)!=n/2 || storage.getString("key")!=value) return false;
  if (name && storage.putString("ssid",name)!=strlen(name)) {
    storage.putString("key",apKey);
    return false;
  }
  return true;
}

bool wifiSettingsStart() {
  if (server) return true;
  if (!answered) answered=xSemaphoreCreateBinary();
  if (!answered) return false;
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_AP)) { radioOff(); return false; }
  snprintf(apName,sizeof apName,"Kawaichi-%06lX",static_cast<unsigned long>((ESP.getEfuseMac()>>24)&0xffffff));
  static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  static_assert(sizeof alphabet==33,"32 password symbols");
  Preferences storage;
  if (!storage.begin("chubu-wifi",false)) { radioOff(); return false; }
  if(storage.isKey("ssid")) storage.getString("ssid",apName,sizeof apName);
  String stored=storage.getString("key","");
  if (stored.length()>=8 && stored.length()<sizeof apKey) stored.toCharArray(apKey,sizeof apKey);
  else {
    uint8_t noise[12];
    esp_fill_random(noise,sizeof noise);
    for(size_t i=0;i<sizeof noise;++i) apKey[i]=alphabet[noise[i]&31];
    apKey[sizeof noise]=0;
    if(storage.putString("key",apKey)!=sizeof noise) { radioOff(); return false; }
  }
  storage.end();
  if (!WiFi.softAP(apName,apKey,1,false,2)) { radioOff(); return false; }
  WiFi.softAPIP().toString().toCharArray(apIp,sizeof apIp);
  httpd_config_t config=HTTPD_DEFAULT_CONFIG();
  config.lru_purge_enable=true;
  config.recv_wait_timeout=2;
  config.send_wait_timeout=2;
  config.max_open_sockets=3;
  if (httpd_start(&server,&config)!=ESP_OK) { server=nullptr; radioOff(); return false; }
  static WifiRequest kinds[]={WifiRequest::Page,WifiRequest::Settings,WifiRequest::Preview,WifiRequest::Save,WifiRequest::Close,WifiRequest::Calibrate};
  static const char* const paths[]={"/","/api/settings","/api/preview","/api/save","/api/close","/api/calibrate"};
  for (unsigned i=0;i<sizeof kinds/sizeof kinds[0];++i) {
    httpd_uri_t uri{};
    uri.uri=paths[i]; uri.method=i<2 ? HTTP_GET : HTTP_POST;
    uri.handler=handleHttp; uri.user_ctx=&kinds[i];
    if (httpd_register_uri_handler(server,&uri)!=ESP_OK) {
      httpd_stop(server); server=nullptr; radioOff(); return false;
    }
  }
  portENTER_CRITICAL(&lock);
  accepting=true;
  portEXIT_CRITICAL(&lock);
  return true;
}

void wifiSettingsClose() {
  if (!server) return;
  portENTER_CRITICAL(&lock);
  accepting=false;
  Request* work=pending;
  pending=nullptr;
  portEXIT_CRITICAL(&lock);
  if (work) xSemaphoreGive(answered); // Initial status is 503. Unblock before stopping.
  httpd_stop(server);
  server=nullptr;
  radioOff();
  wifiDeviceClosed();
}

void wifiSettingsPoll() {
  if (!server) return;
  portENTER_CRITICAL(&lock);
  Request* work=pending;
  pending=nullptr;
  portEXIT_CRITICAL(&lock);
  if (!work) return;
  work->status=wifiDeviceRequest(work->kind,work->body,work->json);
  xSemaphoreGive(answered);
}
#endif
