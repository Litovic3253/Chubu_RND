static WifiDraft wifiSaved, wifiEdit;
static Face wifiSavedFace;
static bool wifiRestartPending;
static uint32_t wifiPreviewUntil;

// Zero is the loop's inactive sentinel. Keep a wrapped deadline representable.
static uint32_t wifiDeadline(uint32_t now, uint32_t duration) {
  uint32_t deadline = now + duration;
  return deadline ? deadline : 1;
}

static void captureWifi() {
  wifiSaved.look=look; wifiSaved.sound=sound; wifiSaved.splash=splash;
  wifiSaved.board=cfg; wifiSaved.board.color=liveColor; wifiSaved.haveLogo=haveLogo;
  wifiSaved.ledOn=ledOn; wifiSaved.emotionMask=emotionMask; wifiSaved.pageMask=pageMask;
  wifiSaved.motion=WifiMotion{};
  if (prefs.isKey("imu1") && prefs.getBytesLength("imu1")==sizeof(WifiMotion))
    prefs.getBytes("imu1",&wifiSaved.motion,sizeof(WifiMotion));
  memcpy(wifiSaved.logo,logo,sizeof logo);
  memcpy(wifiSaved.tunes,tunes,sizeof tunes);
  defaultPalette(wifiSaved.palette);
  if(prefs.isKey("palette") && prefs.getBytesLength("palette")==sizeof wifiSaved.palette)
    prefs.getBytes("palette",wifiSaved.palette,sizeof wifiSaved.palette);
}

static void applyWifi(const WifiDraft& d) {
  // Board and audio routing change together at reboot. Preview on the connected outputs.
  audioStop();
  bool volumeChanged=sound.volume!=d.sound.volume;
  sound.volume=d.sound.volume; sound.on=d.sound.on; sound.clips=d.sound.clips;
  if(volumeChanged) audioBegin(cfg,sound);
  look=d.look; splash=d.splash; liveColor=d.board.color; haveLogo=d.haveLogo;
  ledOn=d.ledOn; applyLed(); textLanguage(look.lang);
  emotionMask=d.emotionMask; face.setEnabled(emotionMask);
  memcpy(logo,d.logo,sizeof logo);
  memcpy(tunes,d.tunes,sizeof tunes);
  themeSetPalette(d.palette); canvasTheme(liveColor);
  face.configure(look,millis());
  splashShowing=false; displayBrightness(look.brightness);
}

void wifiDeviceClosed() {
  if(wifiPreviewUntil) {
    face=wifiSavedFace;
    applyWifi(wifiSaved);
  }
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
  put("imu1",&d.motion,&old.motion,sizeof d.motion);
  if (d.emotionMask!=old.emotionMask)
    ok &= prefs.putULong64("emomask",d.emotionMask)==sizeof d.emotionMask;
  if (d.ledOn!=old.ledOn) ok &= prefs.putBool("ledOn",d.ledOn)==1;
  if (d.pageMask!=old.pageMask)
    ok &= prefs.putULong(kPagesKey,d.pageMask)==sizeof d.pageMask;
  if(d.haveLogo && (!old.haveLogo || memcmp(d.logo,old.logo,sizeof logo)))
    ok &= prefs.putBytes("logo",d.logo,sizeof logo)==sizeof logo;
  if(!d.haveLogo && prefs.isKey("logo")) ok &= prefs.remove("logo");
  for(int i=0;i<kTuneCount;i++) if(strcmp(d.tunes[i],old.tunes[i])) {
    char key[8]; tuneKey(i,key);
    prefs.putString(key,d.tunes[i]);
    ok &= prefs.isKey(key) && prefs.getString(key)==d.tunes[i];
  }
  if(memcmp(&d.board,&old.board,sizeof d.board)) {
    saveDeviceConfig(prefs,d.board);
    DeviceConfig stored=loadDeviceConfig(prefs);
    ok &= !memcmp(&d.board,&stored,sizeof stored);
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
  if(req==WifiRequest::Calibrate) {
    if(imuCalibrate()) return 200;
    json="{\"error\":\"MPU6050\"}"; return 400;
  }
  if(req==WifiRequest::Close) { wifiDeviceClosed(); return 200; }
  if(req==WifiRequest::Page) return 200;
  if(!wifiPreviewUntil && !wifiRestartPending) captureWifi();
  if(req==WifiRequest::Settings) {
    const auto& d=wifiSaved;
    char fields[320];
    snprintf(fields,sizeof fields,"{\"idle\":%d,\"intro\":%d,\"touch\":%d,\"doubleTouch\":%d,"
      "\"motion0\":%d,\"motion1\":%d,\"motion2\":%d,\"motion3\":%d,"
      "\"emotionMask\":\"%08lX%08lX\",\"pageMask\":%lu,\"pageCount\":%d,\"hasLogo\":%s,\"word\":",
      d.look.idle,d.look.intro,d.look.touch,d.look.doubleTouch,
      d.motion.emotions[0],d.motion.emotions[1],d.motion.emotions[2],d.motion.emotions[3],
      (unsigned long)(d.emotionMask>>32),(unsigned long)(uint32_t)d.emotionMask,
      (unsigned long)d.pageMask,kDasai ? 0 : kPageCount,d.haveLogo?"true":"false");
    json=fields; json+=quoted(d.splash.text);
    wifiAppendScalarFields(json,d);
    json+=",\"ssid\":"; json+=quoted(wifiSettingsSsid());
    json+=",\"motionStatus\":"; json+=quoted(imuStatus());
    json+=",\"installed\":[";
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
  if(wifiRestartPending) return 503;
  wifiEdit=wifiSaved;
  WifiEvent event; int id;
  const char* error=wifiParse(form,req==WifiRequest::Preview,wifiSaved.board,kEmotionCount,emotionAvailable,wifiEdit,event,id);
  if(error) { json=String("{\"error\":")+quoted(error)+"}"; return 400; }
  if(req==WifiRequest::Save) {
    wifiEdit.pageMask=kDasai ? wifiSaved.pageMask : pagesNormalize(wifiEdit.pageMask,kPageCount);
    if(!persistWifi(wifiEdit,wifiSaved)) {
      persistWifi(wifiSaved,wifiEdit); wifiDeviceClosed();
      json="{\"error\":\"storage\"}"; return 500;
    }
    DeviceConfig active=cfg; active.color=wifiEdit.board.color;
    wifiRestartPending=memcmp(&active,&wifiEdit.board,sizeof active) ||
      sound.out!=wifiEdit.sound.out || sound.lrck!=wifiEdit.sound.lrck ||
      sound.bck!=wifiEdit.sound.bck || sound.din!=wifiEdit.sound.din;
    bool motionChanged=memcmp(&wifiSaved.motion,&wifiEdit.motion,sizeof wifiEdit.motion);
    if(wifiPreviewUntil) face=wifiSavedFace;
    wifiSaved=wifiEdit; cfg.color=wifiSaved.board.color; wifiPreviewUntil=0;
    applyWifi(wifiSaved);
    pageMask=wifiSaved.pageMask;
    page=pagesNearest(page,pageMask,kPageCount);
    if(wifiRestartPending) {
      restartAt=wifiDeadline(millis(),1500);
      json="{\"ok\":true,\"restart\":true}";
    } else if(motionChanged) imuBegin(prefs,cfg,sound);
  } else {
    if(!wifiPreviewUntil) wifiSavedFace=face;
    face=Face{};
    applyWifi(wifiEdit);
    uint32_t now=millis(), duration=12000;
    LookConfig previewLook=look;
    previewLook.idle=IDLE_CALM;
    face.configure(previewLook,now);
    if(event==WifiEvent::Sound) {
      // Suppress animation clips while the requested tune plays.
      sound.clips=false;
      Note notes[kMaxNotes];
      int n=parseMelody(tunes[id],notes,kMaxNotes);
      uint32_t length=0;
      for(int i=0;i<n;++i) length+=notes[i].durMs+notes[i].restMs;
      if(length>duration) duration=length;
      playTune(id);
    }
    if(event==WifiEvent::Emotion || event==WifiEvent::Color) {
      int chosen=event==WifiEvent::Color ? kIdleEmotion : id;
      face.play(chosen,now);
      uint32_t length=(100u*emotionLength(chosen)+look.speed-1)/look.speed;
      if(length>duration) duration=length;
    }
    if(event==WifiEvent::Splash) {
      splashStart(now);
      duration=splashLength(splash,haveLogo)+500;
    }
    wifiPreviewUntil=wifiDeadline(now,duration);
  }
  return 200;
}

static bool startWifi() {
  if(!wifiSettingsActive()) captureWifi();
  return wifiSettingsStart();
}
