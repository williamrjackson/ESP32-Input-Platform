#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <nvs_flash.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include "decoder.h"
#include "mcp23017.h"
#include "gui_access.h"
#include "web.h"

#ifndef AP_PASSWORD
#define AP_PASSWORD "configure-me"
#endif
#ifndef DEVICE_ID
#define DEVICE_ID "Input Studio"
#endif

String deviceHostname(const char *id) {
  String hostname;
  // A DNS hostname label allows ASCII letters, digits and internal hyphens.
  for (const char *p=id; *p && hostname.length()<63; ++p) {
    char c=*p;
    if ((c>='A' && c<='Z') || (c>='a' && c<='z') ||
        (c>='0' && c<='9') || (c=='-' && hostname.length())) hostname+=c;
  }
  while (hostname.endsWith("-")) hostname.remove(hostname.length()-1);
  return hostname.length() ? hostname : String("inputstudio");
}
WebServer server(80);
DNSServer dnsServer;
IPAddress portalIP(192,168,4,1);
GuiAccess<WiFiClass,WebServer,DNSServer,MDNSResponder> gui(WiFi,server,dnsServer,MDNS,portalIP);
Preferences prefs;
USBHIDKeyboard Keyboard;
#include "keyboard_actions.h"
#include "config_validation.h"
JsonDocument config;
Mcp23017Inputs expanders[8] = {Mcp23017Inputs(Wire),Mcp23017Inputs(Wire),Mcp23017Inputs(Wire),Mcp23017Inputs(Wire),Mcp23017Inputs(Wire),Mcp23017Inputs(Wire),Mcp23017Inputs(Wire),Mcp23017Inputs(Wire)};
bool busStarted=false;
String configLoadError;
bool lightOn[MAX_LIGHTS]={};
struct PwmChannel { PwmFade fade;int pin=-1;bool activeLow=false,ready=false;int lastDuty=-1;bool servo=false,enabled=false;double angle=0;int pulseUs=0,maximum=4095,frequency=1000; } pwmChannels[MAX_PWM];
int8_t pwmForLight[MAX_LIGHTS];
void pollPwm() {
  uint32_t now=millis();
  for(int c=0;c<MAX_PWM;c++) {
    auto &p=pwmChannels[c];if(!p.ready || p.servo)continue;
    int duty=p.fade.duty(now,p.activeLow,p.maximum);
    if(duty!=p.lastDuty){ledcWrite(c,duty);p.lastDuty=duty;}
  }
}
void stopPwm() {
  for(int c=0;c<MAX_PWM;c++) {
    auto &p=pwmChannels[c];if(p.pin<0)continue;
    if(p.ready){ledcWrite(c,p.activeLow?p.maximum:0);ledcDetachPin(p.pin);}
    digitalWrite(p.pin,p.activeLow?HIGH:LOW);p=PwmChannel{};
  }
}
struct InputState { bool raw, stable, ready; uint32_t changed; Decoder decoder; } states[MAX_INPUTS];
struct Event { uint32_t seq; String id, action, message, source; } events[32];
uint32_t sequence = 0;
bool paused = false;
String serialLine;
bool overflow = false;
uint32_t lastSerialByte = 0;

String encode(JsonDocument &doc) { String out; serializeJson(doc, out); return out; }
void initializePins() {
  stopPwm();
  for(auto &channel:pwmForLight)channel=-1;
  for(auto &board:expanders)board.end();
  if(busStarted)Wire.end();
  busStarted=false;
  // Release previous assignments before applying the validated replacement.
  for(int p=1;p<=13;p++) if(validPin(p)) pinMode(p, INPUT);
  int i=0;
  uint16_t pullups[8]={};
  for(JsonObject item : config["inputs"].as<JsonArray>()) {
    states[i].ready=false;
    if(expanded(item)) {
      if(item["pullup"] | true)pullups[item["address"].as<int>()-0x20] |= uint16_t(1u << item["pin"].as<int>());
      i++;continue;
    }
    int mode=(item["pullup"] | true) ? INPUT_PULLUP:INPUT;
    int pin=item["pin"]; pinMode(pin,mode);
    states[i].raw=states[i].stable=digitalRead(pin);
    states[i].changed=millis();
    states[i].ready=true;
    if(item["type"]=="encoder") {
      int b=item["pinB"]; pinMode(b,mode);
      states[i].decoder.reset((digitalRead(pin)<<1)|digitalRead(b));
    }
    i++;
  }
  uint16_t outputMasks[8]={},offLevels[8]={};
  int lightIndex=0;OutputChannels channels;
  for(JsonObject light:config["lights"].as<JsonArray>()) {
    int index=lightIndex++;lightOn[index]=false;
    int pin=light["pin"];bool off=light["activeLow"] | false;
    if(expanded(light)) {
      int slot=light["address"].as<int>()-32;
      outputMasks[slot]|=1u<<pin;if(off)offLevels[slot]|=1u<<pin;
    } else {
      digitalWrite(pin,off?HIGH:LOW);pinMode(pin,OUTPUT);
      if(light["mode"]=="pwm" || light["mode"]=="servo") {
        bool servo=light["mode"]=="servo";int hz=servo?50:(light["frequency"] | 1000);
        int channel=channels.allocate(hz);if(channel<0)continue;
        auto &p=pwmChannels[channel];p.pin=pin;p.activeLow=off;p.servo=servo;p.frequency=hz;
        int resolution=outputResolution(hz);p.maximum=(1u<<resolution)-1;
        pwmForLight[index]=channel;p.ready=ledcSetup(channel,hz,resolution)>0;
        int inactive=off?p.maximum:0;
        if(p.ready){ledcWrite(channel,inactive);ledcAttachPin(pin,channel);p.lastDuty=inactive;}
      }
    }
  }
  JsonObject mcp=config["mcp23017"];
  if(mcp["enabled"] | false) {
    busStarted=Wire.begin(mcp["sda"].as<int>(),mcp["scl"].as<int>(),100000);Wire.setTimeOut(10);
    for(JsonObject board:mcp["boards"].as<JsonArray>())if(board["enabled"].as<bool>()) {
      int slot=board["address"].as<int>()-0x20;
      expanders[slot].begin(board["address"],pullups[slot],busStarted,outputMasks[slot],offLevels[slot]);
    }
  }
}
String replaceConfig(const String &body, bool save) {
  if(body.length()>MAX_CONFIG) return "Configuration too large";
  JsonDocument next;
  if(deserializeJson(next,body)) return "Invalid JSON";
  String error=validate(next); if(error.length()) return error;
  if(save && prefs.putString("config",encode(next))==0) return "Flash save failed";
  for(JsonObject light:config["lights"].as<JsonArray>())if(!expanded(light))digitalWrite(light["pin"].as<int>(),(light["activeLow"] | false)?HIGH:LOW);
  config.set(next); initializePins(); if(save)configLoadError=""; return "";
}
void defaults() {
  deserializeJson(config,R"JSON({"version":1,"allowStrapping":false,"inputs":[{"id":"button1","type":"button","pin":1,"pullup":true,"activeLow":true,"debounce":20,"press":"Message One","release":""},{"id":"rotaryA","type":"encoder","pin":6,"pinB":8,"pullup":true,"debounce":0,"steps":4,"cw":"+","ccw":"-"}]})JSON");
}
void pwmStatus(JsonDocument &doc) {
  pollPwm();JsonArray list=doc["pwm"].to<JsonArray>();int index=0;uint32_t now=millis();
  for(JsonObject light:config["lights"].as<JsonArray>()) {
    int channel=pwmForLight[index++];if(channel<0 || pwmChannels[channel].servo)continue;
    auto &p=pwmChannels[channel];JsonObject item=list.add<JsonObject>();
    item["id"]=light["id"];item["available"]=p.ready;
    if(p.ready)item["percent"]=round(p.fade.value(now)*100)/100;else item["percent"]=nullptr;
    item["frequency"]=p.frequency;item["target"]=p.fade.target;item["fading"]=p.ready && p.fade.fading(now);
  }
}
String setPwm(const String &id,double percent,double seconds,const String &source) {
  if(!validPwmRequest(percent,seconds))return "PWM percent must be 0-100; seconds 0-86400";
  int index=0;
  for(JsonObject light:config["lights"].as<JsonArray>()) {
    int channel=pwmForLight[index++];
    if(id!=light["id"].as<String>())continue;
    if(channel<0 || pwmChannels[channel].servo)return "Output is not configured for native PWM";
    auto &p=pwmChannels[channel];if(!p.ready)return "PWM unavailable";
    p.fade.set(percent,seconds,millis());pollPwm();
    sequence++;events[(sequence-1)%32]={sequence,id,"pwm",String(percent,2),source};return "";
  }
  return "Unknown output ID";
}
void servoStatus(JsonDocument &doc) {
  JsonArray list=doc["servo"].to<JsonArray>();int index=0;
  for(JsonObject output:config["lights"].as<JsonArray>()) {
    int c=pwmForLight[index++];if(c<0 || !pwmChannels[c].servo)continue;
    auto &p=pwmChannels[c];JsonObject item=list.add<JsonObject>();
    item["id"]=output["id"];item["available"]=p.ready;item["enabled"]=p.enabled;
    if(p.enabled){item["angle"]=p.angle;item["pulseUs"]=p.pulseUs;}else {item["angle"]=nullptr;item["pulseUs"]=nullptr;}
  }
}
String setServo(const String &id,bool enabled,double angle,const String &source) {
  if(enabled && (!isfinite(angle) || angle<0 || angle>180))return "Servo angle must be 0-180";
  int index=0;
  for(JsonObject output:config["lights"].as<JsonArray>()) {
    int c=pwmForLight[index++];if(id!=output["id"].as<String>())continue;
    if(c<0 || !pwmChannels[c].servo)return "Output is not configured as servo";
    auto &p=pwmChannels[c];if(!p.ready)return "Servo unavailable";
    p.enabled=enabled;p.angle=angle;p.pulseUs=enabled?servoPulse(angle,output["minUs"] | 1000,output["maxUs"] | 2000):0;
    ledcWrite(c,enabled?servoDuty(p.pulseUs):0);
    sequence++;events[(sequence-1)%32]={sequence,id,enabled?"servo":"servo-off",enabled?String(angle,2):String(""),source};return "";
  }
  return "Unknown output ID";
}
void lightStatus(JsonDocument &doc) {
  pollPwm();
  JsonArray list=doc["lights"].to<JsonArray>();int i=0;
  for(JsonObject light:config["lights"].as<JsonArray>()) {
    int channel=pwmForLight[i];
    bool available=channel>=0?pwmChannels[channel].ready:!expanded(light) || expanders[light["address"].as<int>()-32].connected;
    JsonObject item=list.add<JsonObject>();item["id"]=light["id"];item["available"]=available;
    if(available)item["on"]=channel>=0?(pwmChannels[channel].servo?pwmChannels[channel].enabled:pwmChannels[channel].fade.value(millis())>0):lightOn[i];else item["on"]=nullptr;i++;
  }
  doc["outputs"].set(doc["lights"]);
}
String setLight(const String &id,bool on,const String &source) {
  int i=0;
  for(JsonObject light:config["lights"].as<JsonArray>()) {
    if(id!=light["id"].as<String>()){i++;continue;}
    if(pwmForLight[i]>=0 && pwmChannels[pwmForLight[i]].servo)return "Use servo:ID:angle or servo:ID:off";
    if(pwmForLight[i]>=0)return setPwm(id,on?100:0,0,source);
    bool high=on != (light["activeLow"] | false);
    if(expanded(light)) {
      if(!expanders[light["address"].as<int>()-32].setOutput(light["pin"],high))return "Output board unavailable";
    } else digitalWrite(light["pin"].as<int>(),high?HIGH:LOW);
    lightOn[i]=on;
    sequence++;events[(sequence-1)%32]={sequence,id,on?"on":"off","",source};
    return "";
  }
  return "Unknown output ID";
}
bool emit(const String &id,const String &action,const String &source) {
  if(paused) return false;
  for(JsonObject item : config["inputs"].as<JsonArray>()) {
    if(id!=item["id"].as<String>()) continue;
    bool encoder=item["type"]=="encoder";
    if(encoder ? (action!="cw" && action!="ccw") : (action!="press" && action!="release")) return false;
    String msg=item[action] | "";
    if(!sendMessage(msg,config["keyboardLayout"]=="dvorak")) return false;
    sequence++; events[(sequence-1)%32]={sequence,id,action,msg,source};
    return true;
  }
  return false;
}
void pollInputs() {
  bool freshMcp[8]={};
  static uint8_t next=0;
  // At most one board transaction per pass; missing boards cannot monopolize
  // the bus with repeated retries or delay all eight boards in one batch.
  for(int n=0;n<8;n++) {
    uint8_t slot=next;next=(next+1)%8;
    if(expanders[slot].enabled){
      bool wasConnected=expanders[slot].connected;
      freshMcp[slot]=expanders[slot].poll();
      if(!wasConnected && expanders[slot].connected) {
        int index=0;for(JsonObject light:config["lights"].as<JsonArray>()) {
          if(expanded(light) && light["address"].as<int>()==slot+32)lightOn[index]=false;
          index++;
        }
      }
      break;
    }
  }
  int i=0;
  for(JsonObject item : config["inputs"].as<JsonArray>()) {
    auto &s=states[i++]; int pin=item["pin"];
    int slot=expanded(item)?item["address"].as<int>()-0x20:0;
    if(expanded(item)) {
      if(!expanders[slot].connected) { s.ready=false;continue; }
      if(!freshMcp[slot])continue;
    }
    if(item["type"]=="encoder") {
      int d=s.decoder.update((digitalRead(pin)<<1)|digitalRead(item["pinB"].as<int>()),item["steps"] | 4);
      if(d) emit(item["id"].as<String>(),d>0?"cw":"ccw","physical");
    } else {
      bool raw=expanded(item) ? bool(expanders[slot].levels & (1u << pin)) : digitalRead(pin);
      if(!s.ready) { s.raw=s.stable=raw;s.changed=millis();s.ready=true;continue; }
      if(raw!=s.raw) { s.raw=raw; s.changed=millis(); }
      if(raw!=s.stable && uint32_t(millis()-s.changed)>=item["debounce"].as<unsigned>()) {
        s.stable=raw;
        bool pressed=(item["activeLow"] | true) ? !raw:raw;
        emit(item["id"].as<String>(),pressed?"press":"release","physical");
      }
    }
  }
}
void reply(int code,const String &error="") {
  JsonDocument doc; doc["ok"]=code==200; if(error.length())doc["error"]=error;
  server.send(code,"application/json",encode(doc));
}
void portalRedirect() {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("Location","http://192.168.4.1/",true);
  server.send(302,"text/plain","Open http://192.168.4.1/ to configure Input Studio.");
}
void serialCommand(String line) {
  line.trim();
  if(line=="output-status")line="light-status";
  if(line.startsWith("output:"))line="light:"+line.substring(7);
  if(line=="servo-status") {JsonDocument d;servoStatus(d);Serial.print("# ");Serial.println(encode(d));}
  else if(line.startsWith("servo:")) {
    int colon=line.indexOf(':',6);String action=colon>6?line.substring(colon+1):String("");double angle=0;
    String error=colon>6 && (action=="off" || pwmNumber(action.c_str(),angle))?setServo(line.substring(6,colon),action!="off",angle,"serial"):String("Use servo:ID:0-180 or servo:ID:off");
    Serial.println(error.length()?"# ERROR "+error:"# OK");
  }
  else if(line=="status") { Serial.print("# "); Serial.println(encode(config)); }
  else if(line=="pwm-status") {JsonDocument d;pwmStatus(d);Serial.print("# ");Serial.println(encode(d));}
  else if(line.startsWith("pwm:")) {
    int colon=line.indexOf(':',4);double percent=0,seconds=0;
    String error=colon>4 && parsePwmValues(line.substring(colon+1).c_str(),percent,seconds)?setPwm(line.substring(4,colon),percent,seconds,"serial"):String("Use pwm:ID:0-100[:seconds 0-86400]");
    Serial.println(error.length()?"# ERROR "+error:"# OK");
  }
  else if(line=="light-status") {JsonDocument d;lightStatus(d);Serial.print("# ");Serial.println(encode(d));}
  else if(line.startsWith("light:")) {
    int colon=line.indexOf(':',6);String action=colon>6?line.substring(colon+1):String("");
    String error=(action=="on" || action=="off")?setLight(line.substring(6,colon),action=="on","serial"):String("Use light:ID:on or light:ID:off");
    Serial.println(error.length()?"# ERROR "+error:"# OK");
  }
  else if(line=="disable-gui") { Serial.println(gui.disable() ? "# OK gui disabled":"# ERROR unable to turn Wi-Fi off"); }
  else if(line=="enable-gui") {
    bool ok=gui.enable(DEVICE_ID,AP_PASSWORD,deviceHostname(DEVICE_ID).c_str());
    Serial.println(ok ? "# OK gui enabled":"# ERROR unable to enable gui");
  }
  else if(line=="gui-status") {
    Serial.println(gui.enabled() ? "# {\"guiEnabled\":true}":"# {\"guiEnabled\":false}");
  }
  else if(line=="pause" || line=="unpause") { paused=line=="pause"; Serial.println("# OK"); }
  else if(line=="save") Serial.println(prefs.putString("config",encode(config)) ? "# OK":"# ERROR flash save failed");
  else if(line.startsWith("config:") || line.startsWith("temp:")) {
    bool save=line.startsWith("config:");
    String error=replaceConfig(line.substring(save?7:5),save);
    Serial.println(error.length()?"# ERROR "+error:"# OK");
  } else if(line.startsWith("simulate:")) {
    int colon=line.indexOf(':',9);
    Serial.println(colon>9 && emit(line.substring(9,colon),line.substring(colon+1),"serial") ? "# OK":"# ERROR invalid event or paused");
  } else Serial.println("# Commands: servo:ID:angle/off | servo-status | output:ID:on/off | output-status | pwm:ID:percent[:seconds] | pwm-status | light:ID:on/off | light-status | status | config:{JSON} | temp:{JSON} | save | pause | unpause | disable-gui | enable-gui | gui-status | simulate:ID:press/release/cw/ccw");
}
void setup() {
  Serial.begin(115200);
  Keyboard.begin(); USB.begin();
  keyQueue=xQueueCreate(8,sizeof(KeyMessage));
  if(!keyQueue) { while(true)delay(1000); }
  xTaskCreate(keyboardWorker,"keyboard",4096,nullptr,1,nullptr);
  defaults();
  esp_err_t storage=nvs_flash_init_partition("inputcfg");
  if(storage==ESP_ERR_NVS_NO_FREE_PAGES || storage==ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase_partition("inputcfg");storage=nvs_flash_init_partition("inputcfg");
  }
  bool ready=storage==ESP_OK && prefs.begin("input-platform",false,"inputcfg");
  if(!ready)configLoadError="Configuration storage unavailable; changes cannot be saved";
  String saved=ready?prefs.getString("config",""):String("");
  bool migrate=!saved.length();
  if(migrate) {
    Preferences legacy;
    if(legacy.begin("input-platform",true)){saved=legacy.getString("config","");legacy.end();}
  }
  if(saved.length()) {
    String error=replaceConfig(saved,migrate && ready);
    if(error.length())configLoadError="Saved configuration rejected: "+error;
  }
  initializePins();
  server.on("/",HTTP_GET,[](){server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html",PAGE);});
  for(const char *path : {"/generate_204","/gen_204","/hotspot-detect.html","/library/test/success.html","/connecttest.txt","/ncsi.txt","/redirect","/canonical.html"})server.on(path,HTTP_GET,portalRedirect);
  server.on("/api/config",HTTP_GET,[](){server.send(200,"application/json",encode(config));});
  server.on("/api/config",HTTP_POST,[](){String e=replaceConfig(server.arg("plain"),true);reply(e.length()?400:200,e);});
  server.on("/api/servo",HTTP_GET,[](){JsonDocument d;servoStatus(d);server.send(200,"application/json",encode(d));});
  server.on("/api/servo",HTTP_POST,[](){
    JsonDocument d;
    if(deserializeJson(d,server.arg("plain")) || !d["id"].is<const char*>() || !d["enabled"].is<bool>() || (d["enabled"].as<bool>() && !d["angle"].is<double>())){reply(400,"Expected id, enabled boolean and angle when enabled");return;}
    String error=setServo(d["id"].as<String>(),d["enabled"].as<bool>(),d["angle"] | 0.0,"web");reply(error.length()?400:200,error);
  });
  server.on("/api/outputs",HTTP_GET,[](){JsonDocument d;lightStatus(d);server.send(200,"application/json",encode(d));});
  server.on("/api/outputs",HTTP_POST,[](){
    JsonDocument d;if(deserializeJson(d,server.arg("plain")) || !d["id"].is<const char*>() || !d["on"].is<bool>()){reply(400,"Expected id and boolean on");return;}
    String error=setLight(d["id"].as<String>(),d["on"].as<bool>(),"web");reply(error.length()?400:200,error);
  });
  server.on("/api/pwm",HTTP_GET,[](){JsonDocument d;pwmStatus(d);server.send(200,"application/json",encode(d));});
  server.on("/api/pwm",HTTP_POST,[](){
    JsonDocument d;
    if(deserializeJson(d,server.arg("plain")) || !d["id"].is<const char*>() || !d["percent"].is<double>() || (!d["seconds"].isNull() && !d["seconds"].is<double>())){reply(400,"Expected id, numeric percent and optional numeric seconds");return;}
    String error=setPwm(d["id"].as<String>(),d["percent"].as<double>(),d["seconds"] | 0.0,"web");reply(error.length()?400:200,error);
  });
  server.on("/api/lights",HTTP_GET,[](){JsonDocument d;lightStatus(d);server.send(200,"application/json",encode(d));});
  server.on("/api/lights",HTTP_POST,[](){
    JsonDocument d;
    if(deserializeJson(d,server.arg("plain")) || !d["id"].is<const char*>() || !d["on"].is<bool>()){reply(400,"Expected id and boolean on");return;}
    String error=setLight(d["id"].as<String>(),d["on"].as<bool>(),"web");reply(error.length()?400:200,error);
  });
  server.on("/api/simulate",HTTP_POST,[](){
    JsonDocument d;
    if(deserializeJson(d,server.arg("plain"))) {reply(400,"Invalid JSON");return;}
    bool ok=emit(d["id"] | "",d["action"] | "","web"); reply(ok?200:400,"Invalid event or paused");
  });
  server.on("/api/events",HTTP_GET,[](){
    JsonDocument d; lightStatus(d); pwmStatus(d); servoStatus(d); d["sequence"]=sequence; d["paused"]=paused;
    d["mcp23017"]["enabled"]=config["mcp23017"]["enabled"] | false;
    JsonArray boards=d["mcp23017"]["boards"].to<JsonArray>();
    for(JsonObject configured:config["mcp23017"]["boards"].as<JsonArray>()) {
      int slot=configured["address"].as<int>()-0x20;
      JsonObject board=boards.add<JsonObject>();board["address"]=slot+0x20;
      board["enabled"]=expanders[slot].enabled;board["connected"]=expanders[slot].connected;
    }
    if(configLoadError.length())d["configError"]=configLoadError;
    JsonArray a=d["events"].to<JsonArray>();
    uint32_t after=strtoul(server.arg("after").c_str(),nullptr,10);
    uint32_t start=sequence>32?sequence-31:1;
    for(uint32_t n=start;n<=sequence && n>0;n++) if(n>after){auto &e=events[(n-1)%32];JsonObject o=a.add<JsonObject>();o["seq"]=e.seq;o["id"]=e.id;o["action"]=e.action;o["message"]=e.message;o["source"]=e.source;}
    server.send(200,"application/json",encode(d));
  });
  server.onNotFound([](){
    if(server.method()==HTTP_GET && !server.uri().startsWith("/api/"))portalRedirect();
    else reply(404,"Not found");
  });
  gui.enable(DEVICE_ID,AP_PASSWORD,deviceHostname(DEVICE_ID).c_str());
}
void loop() {
  pollPwm();
  pollInputs();
  if(gui.enabled()) { dnsServer.processNextRequest(); server.handleClient(); }
  pollInputs();pollPwm();
  for(int count=0;count<128 && Serial.available();count++) {
    char c=Serial.read();
    lastSerialByte=millis();
    if(c=='\n' || c=='\r') { if(!overflow && serialLine.length())serialCommand(serialLine); else if(overflow)Serial.println("# ERROR line too long"); serialLine="";overflow=false; }
    else if(c==8 || c==127) { if(serialLine.length())serialLine.remove(serialLine.length()-1); }
    else if(c==27) { serialLine="";overflow=false; }
    else if(!overflow) { if(serialLine.length()<MAX_CONFIG+8)serialLine+=c;else {overflow=true;serialLine="";} }
  }
  // Terminal monitors often send no line ending. Only complete fixed commands
  // may use an idle boundary; JSON and parameterized commands still require CR/LF.
  if(!overflow && serialLine.length() && uint32_t(millis()-lastSerialByte)>=300) {
    String cmd=serialLine;cmd.trim();
    if(cmd=="servo-status" || cmd=="output-status" || cmd=="pwm-status" || cmd=="light-status" || cmd=="status" || cmd=="help" || cmd=="pause" || cmd=="unpause" || cmd=="save" || cmd=="disable-gui" || cmd=="enable-gui" || cmd=="gui-status") { serialLine="";serialCommand(cmd); }
  }
}
