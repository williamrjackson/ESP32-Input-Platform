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
struct InputState { bool raw, stable, ready; uint32_t changed; Decoder decoder; } states[MAX_INPUTS];
struct Event { uint32_t seq; String id, action, message, source; } events[32];
uint32_t sequence = 0;
bool paused = false;
String serialLine;
bool overflow = false;
uint32_t lastSerialByte = 0;

String encode(JsonDocument &doc) { String out; serializeJson(doc, out); return out; }
void initializePins() {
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
  JsonObject mcp=config["mcp23017"];
  if(mcp["enabled"] | false) {
    busStarted=Wire.begin(mcp["sda"].as<int>(),mcp["scl"].as<int>(),100000);Wire.setTimeOut(10);
    for(JsonObject board:mcp["boards"].as<JsonArray>())if(board["enabled"].as<bool>()) {
      int slot=board["address"].as<int>()-0x20;
      expanders[slot].begin(board["address"],pullups[slot],busStarted);
    }
  }
}
String replaceConfig(const String &body, bool save) {
  if(body.length()>MAX_CONFIG) return "Configuration too large";
  JsonDocument next;
  if(deserializeJson(next,body)) return "Invalid JSON";
  String error=validate(next); if(error.length()) return error;
  if(save && prefs.putString("config",encode(next))==0) return "Flash save failed";
  config.set(next); initializePins(); if(save)configLoadError=""; return "";
}
void defaults() {
  deserializeJson(config,R"JSON({"version":1,"allowStrapping":false,"inputs":[{"id":"button1","type":"button","pin":1,"pullup":true,"activeLow":true,"debounce":20,"press":"Message One","release":""},{"id":"rotaryA","type":"encoder","pin":6,"pinB":8,"pullup":true,"debounce":0,"steps":4,"cw":"+","ccw":"-"}]})JSON");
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
    if(expanders[slot].enabled){freshMcp[slot]=expanders[slot].poll();break;}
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
  if(line=="status") { Serial.print("# "); Serial.println(encode(config)); }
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
  } else Serial.println("# Commands: status | config:{JSON} | temp:{JSON} | save | pause | unpause | disable-gui | enable-gui | gui-status | simulate:ID:press/release/cw/ccw");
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
  server.on("/api/simulate",HTTP_POST,[](){
    JsonDocument d;
    if(deserializeJson(d,server.arg("plain"))) {reply(400,"Invalid JSON");return;}
    bool ok=emit(d["id"] | "",d["action"] | "","web"); reply(ok?200:400,"Invalid event or paused");
  });
  server.on("/api/events",HTTP_GET,[](){
    JsonDocument d; d["sequence"]=sequence; d["paused"]=paused;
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
  pollInputs();
  if(gui.enabled()) { dnsServer.processNextRequest(); server.handleClient(); }
  pollInputs();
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
    if(cmd=="status" || cmd=="help" || cmd=="pause" || cmd=="unpause" || cmd=="save" || cmd=="disable-gui" || cmd=="enable-gui" || cmd=="gui-status") { serialLine="";serialCommand(cmd); }
  }
}
