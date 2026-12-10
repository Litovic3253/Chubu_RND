static WifiDraft wifiSaved, wifiEdit;
static uint32_t wifiPreviewUntil;

static void captureWifi() {
  wifiSaved.look=look; wifiSaved.sound=sound; wifiSaved.splash=splash;
  wifiSaved.color=liveColor; wifiSaved.haveLogo=haveLogo;
  memcpy(wifiSaved.logo,logo,sizeof logo);
  memcpy(wifiSaved.tunes,tunes,sizeof tunes);
  defaultPalette(wifiSaved.palette);
  if(prefs.isKey("palette")) prefs.getBytes("palette",wifiSaved.palette,sizeof wifiSaved.palette);
}

static void applyWifi(const WifiDraft& d) {
  look=d.look; splash=d.splash; sound=d.sound; liveColor=d.color; haveLogo=d.haveLogo;
  memcpy(logo,d.logo,sizeof logo);
  memcpy(tunes,d.tunes,sizeof tunes);
  themeSetPalette(d.palette); canvasTheme(liveColor);
  audioBegin(cfg,sound); face.configure(look,millis());
  splashShowing=false; displayBrightness(look.brightness);
}

void wifiDeviceClosed() {
  if(wifiPreviewUntil) applyWifi(wifiSaved);
  wifiPreviewUntil=0;
}

static bool persistWifi(const WifiDraft& d,const WifiDraft& old) {
  bool ok=true;
  auto put=[&](const char* key,const void* a,const void* b,size_t n) {
    if(memcmp(a,b,n)) ok &= prefs.putBytes(key,a,n)==n;
  };
  put("look",&d.look,&old.look,sizeof look);
  put("sound",&d.sound,&old.sound,sizeof sound);
  put("splash",&d.splash,&old.splash,sizeof splash);
  put("palette",d.palette,old.palette,sizeof d.palette);
  if(d.haveLogo && (!old.haveLogo || memcmp(d.logo,old.logo,sizeof logo)))
    ok &= prefs.putBytes("logo",d.logo,sizeof logo)==sizeof logo;
  if(!d.haveLogo && prefs.isKey("logo")) ok &= prefs.remove("logo");
  for(int i=0;i<kTuneCount;i++) if(strcmp(d.tunes[i],old.tunes[i])) {
    char key[8]; tuneKey(i,key);
    prefs.putString(key,d.tunes[i]);
    ok &= prefs.isKey(key) && prefs.getString(key)==d.tunes[i];
  }
  if(d.color!=old.color) {
    DeviceConfig c=cfg; c.color=d.color; saveDeviceConfig(prefs,c);
    ok &= loadDeviceConfig(prefs).color==c.color;
  }
  return ok;
}

static String quoted(const char* s) {
  String v="\"";
  for(;*s;s++) {
    if(*s=='"' || *s=='\\') v+='\\';
    if(*s=='\n') v+="\\n"; else if(*s=='\r') v+="\\r"; else if(*s=='\t') v+="\\t"; else v+=*s;
  }
  return v+"\"";
}

int wifiDeviceRequest(WifiRequest req,char* form,String& json) {
  if(req==WifiRequest::Close) { wifiDeviceClosed(); return 200; }
  if(req==WifiRequest::Page) return 200;
  if(!wifiPreviewUntil) captureWifi();
  if(req==WifiRequest::Settings) {
    const auto& d=wifiSaved;
    char fields[320];
    snprintf(fields,sizeof fields,"{\"display\":%d,\"color\":%d,\"idle\":%d,\"intro\":%d,\"touch\":%d,\"doubleTouch\":%d,\"sound\":%s,\"volume\":%d,\"splash\":%s,\"font\":%d,\"bootEffect\":%d,\"show\":%d,\"hasLogo\":%s,\"word\":",
      cfg.display,d.color,d.look.idle,d.look.intro,d.look.touch,d.look.doubleTouch,d.sound.on?"true":"false",d.sound.volume,d.splash.on?"true":"false",d.splash.font,d.splash.effect,d.splash.show,d.haveLogo?"true":"false");
    json=fields; json+=quoted(d.splash.text); json+=",\"installed\":[";
    bool first=true;
    for(int i=0;i<kEmotionCount;i++) if(emotionAvailable(i)) { if(!first) json+=','; json+=i; first=false; }
    json+="],\"palette\":[";
    for(unsigned i=0;i<kPaletteColours;i++) { if(i) json+=','; json+=d.palette[i]; }
    json+="],\"tunes\":[";
    for(int i=0;i<kTuneCount;i++) { if(i) json+=','; json+=quoted(d.tunes[i]); }
    json+="],\"logo\":\"";
    if(d.haveLogo) {
      const char hex[]="0123456789abcdef";
      json.reserve(json.length()+2*sizeof logo+3);
      for(uint8_t b:d.logo) { json+=hex[b>>4]; json+=hex[b&15]; }
    }
    json+="\"}"; return 200;
  }
  wifiEdit=wifiSaved;
  WifiEvent event; int id;
  const char* error=wifiParse(form,req==WifiRequest::Preview,cfg,kEmotionCount,emotionAvailable,wifiEdit,event,id);
  if(error) { json=String("{\"error\":")+quoted(error)+"}"; return 400; }
  if(req==WifiRequest::Save) {
    if(!persistWifi(wifiEdit,wifiSaved)) {
      persistWifi(wifiSaved,wifiEdit); applyWifi(wifiSaved); wifiPreviewUntil=0;
      json="{\"error\":\"storage\"}"; return 500;
    }
    wifiSaved=wifiEdit; cfg.color=wifiSaved.color; wifiPreviewUntil=0;
    applyWifi(wifiSaved);
  } else {
    applyWifi(wifiEdit); wifiPreviewUntil=millis()+12000;
    if(event==WifiEvent::Sound) playTune(id);
    if(event==WifiEvent::Emotion || event==WifiEvent::Color) face.play(event==WifiEvent::Color?kIdleEmotion:id,millis());
    if(event==WifiEvent::Splash) { splashStart(millis()); wifiPreviewUntil=millis()+splashLength(splash,haveLogo)+500; }
  }
  return 200;
}

static bool startWifi() {
  if(!wifiSettingsActive()) captureWifi();
  return wifiSettingsStart();
}
