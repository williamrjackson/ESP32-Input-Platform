#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include "decoder.h"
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
Preferences prefs;
USBHIDKeyboard Keyboard;
#include "keyboard_actions.h"
JsonDocument config;
constexpr size_t MAX_CONFIG = 6000;
struct InputState { bool raw, stable; uint32_t changed; Decoder decoder; } states[12];
struct Event { uint32_t seq; String id, action, message, source; } events[32];
uint32_t sequence = 0;
bool paused = false;
String serialLine;
bool overflow = false;
uint32_t lastSerialByte = 0;

String encode(JsonDocument &doc) { String out; serializeJson(doc, out); return out; }
// Conservative S3 subset; refine against the exact board before wiring.
bool validPin(int p) { return p >= 1 && p <= 13; }
String validate(JsonDocument &doc) {
  String layout=doc["keyboardLayout"] | "us";
  if(layout!="us" && layout!="dvorak")return "Keyboard layout must be us or dvorak";
  if (doc["version"].as<int>() != 1 || !doc["inputs"].is<JsonArray>()) return "Expected version 1 and inputs array";
  JsonArray list = doc["inputs"];
  if (list.size() > 12) return "Maximum 12 inputs";
  bool used[49] = {};
  String ids[12]; int n=0;
  for (JsonObject item : list) {
    String id = item["id"] | "";
    if (!id.length() || id.length()>24) return "ID must have 1-24 characters";
    for (unsigned i=0;i<id.length();i++) if (!isalnum(id[i]) && id[i]!='_' && id[i]!='-') return "ID uses letters, digits, _ or -";
    for (int i=0;i<n;i++) if (ids[i]==id) return "Duplicate ID";
    ids[n++]=id;
    String type = item["type"] | "";
    if (type!="button" && type!="switch" && type!="encoder") return "Unknown input type";
    int count = type=="encoder" ? 2:1;
    for(int i=0;i<count;i++) {
      const char *key = i ? "pinB":"pin";
      if (!item[key].is<int>()) return "Pin must be an integer";
      int p=item[key];
      if (!validPin(p)) return "Pin outside configured S3 board profile";
      if (used[p]) return "Pin already assigned";
      if (p==3 && !(doc["allowStrapping"] | false)) return "Enable boot-pin acknowledgement for GPIO3";
      used[p]=true;
    }
    if (!item["debounce"].is<int>() || item["debounce"].as<int>()<0 || item["debounce"].as<int>()>1000) return "Debounce must be 0-1000 ms";
    int steps=item["steps"] | 4;
    if (steps!=1 && steps!=2 && steps!=4) return "Encoder steps must be 1, 2 or 4";
    for(const char *key : {"press","release","cw","ccw"}) {
      if (!item[key].isNull() && !item[key].is<const char*>()) return "Messages must be strings";
      String msg=item[key] | "";
      if(msg.length()>128 || msg.indexOf('\n')>=0 || msg.indexOf('\r')>=0) return "Messages: max 128 bytes, single line";
      if(!validKeys(msg)) return "Invalid ascii key sequence";
    }
  }
  return "";
}
void initializePins() {
  // Release previous assignments before applying the validated replacement.
  for(int p=1;p<=13;p++) if(validPin(p)) pinMode(p, INPUT);
  int i=0;
  for(JsonObject item : config["inputs"].as<JsonArray>()) {
    int mode=(item["pullup"] | true) ? INPUT_PULLUP:INPUT;
    int pin=item["pin"]; pinMode(pin,mode);
    states[i].raw=states[i].stable=digitalRead(pin);
    states[i].changed=millis();
    if(item["type"]=="encoder") {
      int b=item["pinB"]; pinMode(b,mode);
      states[i].decoder.reset((digitalRead(pin)<<1)|digitalRead(b));
    }
    i++;
  }
}
String replaceConfig(const String &body, bool save) {
  if(body.length()>MAX_CONFIG) return "Configuration too large";
  JsonDocument next;
  if(deserializeJson(next,body)) return "Invalid JSON";
  String error=validate(next); if(error.length()) return error;
  if(save && prefs.putString("config",encode(next))==0) return "Flash save failed";
  config.set(next); initializePins(); return "";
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
  int i=0;
  for(JsonObject item : config["inputs"].as<JsonArray>()) {
    auto &s=states[i++]; int pin=item["pin"];
    if(item["type"]=="encoder") {
      int d=s.decoder.update((digitalRead(pin)<<1)|digitalRead(item["pinB"].as<int>()),item["steps"] | 4);
      if(d) emit(item["id"].as<String>(),d>0?"cw":"ccw","physical");
    } else {
      bool raw=digitalRead(pin);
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
  else if(line=="pause" || line=="unpause") { paused=line=="pause"; Serial.println("# OK"); }
  else if(line=="save") Serial.println(prefs.putString("config",encode(config)) ? "# OK":"# ERROR flash save failed");
  else if(line.startsWith("config:") || line.startsWith("temp:")) {
    bool save=line.startsWith("config:");
    String error=replaceConfig(line.substring(save?7:5),save);
    Serial.println(error.length()?"# ERROR "+error:"# OK");
  } else if(line.startsWith("simulate:")) {
    int colon=line.indexOf(':',9);
    Serial.println(colon>9 && emit(line.substring(9,colon),line.substring(colon+1),"serial") ? "# OK":"# ERROR invalid event or paused");
  } else Serial.println("# Commands: status | config:{JSON} | temp:{JSON} | save | pause | unpause | simulate:ID:press/release/cw/ccw");
}
void setup() {
  Serial.begin(115200);
  Keyboard.begin(); USB.begin();
  keyQueue=xQueueCreate(8,sizeof(KeyMessage));
  if(!keyQueue) { while(true)delay(1000); }
  xTaskCreate(keyboardWorker,"keyboard",4096,nullptr,1,nullptr);
  prefs.begin("input-platform",false); defaults();
  String saved=prefs.getString("config","");
  if(saved.length()) replaceConfig(saved,false);
  initializePins();
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(portalIP,portalIP,IPAddress(255,255,255,0));
  WiFi.softAP(DEVICE_ID,AP_PASSWORD);
  dnsServer.start(53,"*",portalIP);
  MDNS.begin(deviceHostname(DEVICE_ID).c_str()); MDNS.addService("http","tcp",80);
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
    JsonArray a=d["events"].to<JsonArray>();
    uint32_t after=strtoul(server.arg("after").c_str(),nullptr,10);
    uint32_t start=sequence>32?sequence-31:1;
    for(uint32_t n=start;n<=sequence && n>0;n++) if(n>after){auto &e=events[(n-1)%32];JsonObject o=a.add<JsonObject>();o["seq"]=e.seq;o["id"]=e.id;o["action"]=e.action;o["message"]=e.message;o["source"]=e.source;}
    server.send(200,"application/json",encode(d));
  });
  server.onNotFound([](){
    if(server.method()==HTTP_GET && !server.uri().startsWith("/api/"))portalRedirect();
    else reply(404,"Not found");
  }); server.begin();
}
void loop() {
  pollInputs(); dnsServer.processNextRequest(); server.handleClient(); pollInputs();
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
    if(cmd=="status" || cmd=="help" || cmd=="pause" || cmd=="unpause" || cmd=="save") { serialLine="";serialCommand(cmd); }
  }
}
