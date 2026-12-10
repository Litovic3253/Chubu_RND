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
  enum {Color, Palette, Idle, Intro, Touch, Double, Sound, Volume, Splash, Word, Font,
        Boot, Show, Logo, Event, Id, Tune};
  static const char* const names[] = {"color","palette","idle","intro","touch","doubleTouch",
    "sound","volume","splash","word","font","bootEffect","show","logo","event","id"};
  static_assert(Tune + kWifiTunes <= 32, "field bit mask");
  uint32_t seen = 0;
  event = WifiEvent::None;
  id = -1;
  for (char* p = form; p;) {
    char* end = strchr(p, '&');
    if (end) *end++ = 0;
    char* value = strchr(p, '=');
    if (!value) return "form";
    *value++ = 0;
    if (!decode(value) || !decode(p)) return "encoding";
    int key = 0;
    while (key < Tune && strcmp(names[key],p)) ++key;
    if (key == Tune) {
      int slot;
      if (strncmp(p,"tune",4) || (p[4]=='0' && p[5]) || !decimal(p+4,0,kWifiTunes-1,slot) || p[4]=='-') return "field";
      key += slot;
    }
    if (seen & (1u << key)) return "duplicate field";
    seen |= 1u << key;
    int n = 0;
    switch (key) {
      case Color: if (!decimal(value,0,kThemeCount-1,n)) return "color"; d.color=n; break;
      case Palette: if (!paletteValue(value,d.palette)) return "palette"; break;
      case Idle: case Intro: case Touch: case Double: {
        int low = key == Idle ? int(IDLE_RANDOM_DASAI) : key == Intro ? int(ACTION_NONE) : int(ACTION_RANDOM_DASAI);
        if (!decimal(value,low,count-1,n) || (n >= 0 && !installed(n))) return names[key];
        (key==Idle ? d.look.idle : key==Intro ? d.look.intro : key==Touch ? d.look.touch : d.look.doubleTouch) = n;
        break;
      }
      case Sound: if (!parseFlag(value,d.sound.on)) return "sound"; break;
      case Volume: if (!decimal(value,1,10,n)) return "volume"; d.sound.volume=n; break;
      case Splash: if (!parseFlag(value,d.splash.on)) return "splash"; break;
      case Word: if (!splashTextOk(value)) return "word"; strcpy(d.splash.text,value); break;
      case Font: if (!decimal(value,0,kSplashFonts-1,n)) return "font"; d.splash.font=n; break;
      case Boot: if (!decimal(value,0,kSplashEffects-1,n)) return "bootEffect"; d.splash.effect=n; break;
      case Show: if (!decimal(value,0,kSplashShows-1,n)) return "show"; d.splash.show=n; break;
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
  strcpy(line,"#LOOK;"); formatLook(d.look,line+6,sizeof line-6);
  if (!parseLook(line,d.look,count)) return "look";
  strcpy(line,"#SOUND;"); formatSound(d.sound,line+7,sizeof line-7);
  if (!parseSound(line,board,d.sound)) return "sound";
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
bool wifiStorePassword(const char* hex) {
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
  return storage.putString("key",value)==n/2 && storage.getString("key")==value;
}

bool wifiSettingsStart() {
  if (server) return true;
  if (!answered) answered=xSemaphoreCreateBinary();
  if (!answered) return false;
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_AP)) { radioOff(); return false; }
  snprintf(apName,sizeof apName,"Chubu-%06lX",static_cast<unsigned long>((ESP.getEfuseMac()>>24)&0xffffff));
  static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  static_assert(sizeof alphabet==33,"32 password symbols");
  Preferences storage;
  if (!storage.begin("chubu-wifi",false)) { radioOff(); return false; }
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
  static WifiRequest kinds[]={WifiRequest::Page,WifiRequest::Settings,WifiRequest::Preview,WifiRequest::Save,WifiRequest::Close};
  static const char* const paths[]={"/","/api/settings","/api/preview","/api/save","/api/close"};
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
