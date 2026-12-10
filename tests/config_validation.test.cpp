#include <cassert>
#include <iostream>
#include <Arduino.h>
// Message-key validation is independent of pin/board validation tested here.
bool validKeys(const String&) { return true; }
#include "../src/config_validation.h"
void fill(JsonDocument &d) {
  d.clear();d["version"]=1;
  auto m=d["mcp23017"].to<JsonObject>();m["enabled"]=true;m["sda"]=2;m["scl"]=4;
  auto boards=m["boards"].to<JsonArray>();auto inputs=d["inputs"].to<JsonArray>();
  for(int address=32;address<=39;address++) {
    auto b=boards.add<JsonObject>();b["address"]=address;b["enabled"]=true;
    for(int pin=0;pin<16;pin++)if(pin!=7 && pin!=15) {
      auto i=inputs.add<JsonObject>();i["id"]="b"+std::to_string(address)+"p"+std::to_string(pin);
      i["source"]="mcp23017";i["address"]=address;i["pin"]=pin;
      i["type"]="button";i["debounce"]=20;i["press"]="ON";i["release"]="OFF";
    }
  }
  for(int pin=1;pin<=13;pin++)if(pin!=2&&pin!=4) {
    auto i=inputs.add<JsonObject>();i["id"]="gpio"+std::to_string(pin);i["pin"]=pin;i["type"]="switch";i["debounce"]=20;
  }
  d["allowStrapping"]=true;
}
int main() {
  JsonDocument d;fill(d);
  assert(d["inputs"].size()==123 && validate(d).empty());
  assert(measureJson(d)<MAX_CONFIG);
  for(int reserved:{7,15}){fill(d);d["inputs"][0]["pin"]=reserved;assert(!validate(d).empty());}
  fill(d);d["inputs"][1]["pin"]=0;assert(!validate(d).empty());
  fill(d);d["inputs"][0]["address"]=40;assert(!validate(d).empty());
  fill(d);d["inputs"][0].remove("address");assert(!validate(d).empty());
  fill(d);d["mcp23017"]["boards"][0]["enabled"]=false;assert(!validate(d).empty());
  fill(d);d["mcp23017"]["boards"][0]["address"]=33;assert(!validate(d).empty());
  fill(d);d["mcp23017"]["boards"].add<JsonObject>();assert(!validate(d).empty());
  fill(d);d["mcp23017"]["scl"]=2;assert(!validate(d).empty());
  fill(d);d["inputs"][112]["pin"]=2;assert(!validate(d).empty());
  fill(d);d["inputs"][0]["type"]="encoder";assert(!validate(d).empty());
  deserializeJson(d,R"({"version":1,"inputs":[{"id":"old","type":"button","source":"mcp23017","pin":14,"debounce":20}],"mcp23017":{"enabled":true,"sda":2,"scl":4,"address":35}})");
  assert(validate(d).empty());assert(d["inputs"][0]["address"]==35);
  assert(d["mcp23017"]["boards"][0]["address"]==35 && d["mcp23017"]["address"].isNull());
  d["inputs"][0]["pin"]=15;assert(!validate(d).empty());
  deserializeJson(d,R"({"version":1,"inputs":[{"id":"old","type":"button","pin":1,"debounce":20}]})");
  assert(validate(d).empty());
  fill(d);
  auto lights=d["lights"].to<JsonArray>();
  for(int address=32;address<=39;address++)for(int pin:{7,15}) {
    auto light=lights.add<JsonObject>();light["id"]="lamp"+std::to_string(address)+"_"+std::to_string(pin);
    light["source"]="mcp23017";light["address"]=address;light["pin"]=pin;light["activeLow"]=true;
  }
  assert(validate(d).empty()); // All remaining pins on fully populated input boards.
  d["lights"][0]["pin"]=0;assert(!validate(d).empty());
  d["lights"][0]["pin"]=7;d["lights"][0]["activeLow"]="false";assert(!validate(d).empty());
  deserializeJson(d,R"({"version":1,"inputs":[],"lights":[{"id":"lamp","pin":5}]})");
  assert(validate(d).empty());
  d["lights"].add(d["lights"][0]);assert(!validate(d).empty());
  deserializeJson(d,R"({"version":1,"inputs":[],"lights":[{"id":"lamp","pin":5,"mode":"pwm"}]})");
  assert(validate(d).empty());
  d["lights"][0]["mode"]="bad";assert(!validate(d).empty());
  d["lights"][0]["mode"]=1;assert(!validate(d).empty());
  fill(d);d["lights"][0]["id"]="lamp";d["lights"][0]["pin"]=7;d["lights"][0]["source"]="mcp23017";d["lights"][0]["address"]=32;d["lights"][0]["mode"]="pwm";assert(!validate(d).empty());
  deserializeJson(d,R"({"version":1,"allowStrapping":true,"inputs":[],"lights":[]})");
  for(int pin=1;pin<=8;pin++){auto l=d["lights"].add<JsonObject>();l["id"]="pwm"+std::to_string(pin);l["pin"]=pin;l["mode"]="pwm";}
  assert(validate(d).empty());
  auto ninth=d["lights"].add<JsonObject>();ninth["id"]="ninth";ninth["pin"]=9;ninth["mode"]="pwm";assert(!validate(d).empty());
  deserializeJson(d,R"({"version":1,"inputs":[],"outputs":[{"id":"axis","pin":5,"mode":"servo"}]})");
  assert(validate(d).empty() && d["outputs"].isNull() && d["lights"][0]["mode"]=="servo");
  for(int bad:{0,499,2500}){d["lights"][0]["minUs"]=bad;assert(!validate(d).empty());}
  d["lights"][0]["minUs"]=500;d["lights"][0]["maxUs"]=2500;assert(validate(d).empty());
  d["lights"][0]["activeLow"]=true;assert(!validate(d).empty());d["lights"][0]["activeLow"]=false;
  d["lights"][0]["frequency"]=1000;assert(!validate(d).empty());d["lights"][0].remove("frequency");
  d["outputs"].to<JsonArray>();assert(!validate(d).empty());d.remove("outputs");
  d["lights"][0]["mode"]="pwm";
  for(int hz:{49,40001}){d["lights"][0]["frequency"]=hz;assert(!validate(d).empty());}
  for(int hz:{50,1000,25000,40000}){d["lights"][0]["frequency"]=hz;assert(validate(d).empty());}
  d["lights"][0]["frequency"]="25000";assert(!validate(d).empty());
  deserializeJson(d,R"({"version":1,"inputs":[],"lights":[]})");
  int pin=4;for(int hz:{50,1000,2000,25000,40000}){auto l=d["lights"].add<JsonObject>();l["id"]="p"+std::to_string(pin);l["pin"]=pin++;l["mode"]="pwm";l["frequency"]=hz;}
  assert(!validate(d).empty());
  d["lights"][4]["frequency"]=50;d["lights"][4]["mode"]="servo";assert(validate(d).empty());
  std::cout<<"PASS: firmware validation for 8 boards/123 inputs, output-only pins, conflicts and legacy migration\n";
}
