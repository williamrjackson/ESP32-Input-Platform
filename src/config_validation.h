#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "pwm.h"
#include "board_profile.h"
#include "rgb_model.h"
#include "config_name.h"

constexpr size_t MAX_CONFIG = 48000;
constexpr int MAX_LIGHTS = 139;
constexpr int MAX_INPUTS = 123; // 112 expansion + 11 local pins.
inline void normalizeConfig(JsonDocument &doc) {
  if(doc["lights"].isNull() && !doc["outputs"].isNull()){doc["lights"].set(doc["outputs"]);doc.remove("outputs");}
  JsonObject mcp=doc["mcp23017"];
  // Upgrade the original single-board shape, preserving explicit pin numbers.
  if(!mcp.isNull() && mcp["boards"].isNull() && mcp["address"].is<int>()) {
    int address=mcp["address"];
    JsonObject board=mcp["boards"].to<JsonArray>().add<JsonObject>();
    board["address"]=address;board["enabled"]=true;mcp.remove("address");
    for(JsonObject item:doc["inputs"].as<JsonArray>())
      if(item["source"]=="mcp23017" && item["address"].isNull())item["address"]=address;
  }
}
// Conservative S3 subset; refine against the exact board before wiring.
inline bool virtualItem(JsonObject item){return item["source"]=="virtual";}
inline bool rgbItem(JsonObject item){return item["source"]=="ws2812" || item["source"]=="builtinRgb";}
inline bool expanded(JsonObject item) { return item["source"]=="mcp23017"; }
inline String claimInputPin(JsonObject item,int pin,bool *used,bool usedMcp[8][16],bool *enabled,bool allow){
  if(expanded(item)){
    if(pin<0 || pin>15 || pin==7 || pin==15)return "MCP23017 inputs use GPA0-GPA6 or GPB0-GPB6";
    if(!item["address"].is<int>() || item["address"].as<int>()<32 || item["address"].as<int>()>39)return "Select an MCP23017 address";
    int slot=item["address"].as<int>()-32;if(!enabled[slot])return "Input references disabled or missing MCP23017 board";
    if(usedMcp[slot][pin])return "MCP23017 pin already assigned";usedMcp[slot][pin]=true;
  }else{
    if(!validPin(pin) || used[pin])return "GPIO unavailable or already assigned";
    if(bootPin(pin)&&!allow)return "Enable boot-pin acknowledgement";used[pin]=true;
  }return "";
}
inline String validateMessage(JsonVariant value){
  if(!value.isNull() && !value.is<const char*>())return "Messages must be strings";
  String message=value | "";if(message.length()>128)return "Message exceeds 128 bytes";
  for(unsigned i=0;i<message.length();i++)if(message[i]=='\n'||message[i]=='\r')return "Messages must be single-line";
  return validKeys(message)?String(""):String("Invalid ascii key sequence");
}
inline String validate(JsonDocument &doc) {
  if(!doc["outputs"].isNull() && !doc["lights"].isNull())return "Use outputs or legacy lights, not both";
  normalizeConfig(doc);
  if(!validConfigurationName(doc))return "Configuration name must be a single-line string, at most 64 UTF-8 bytes";
  String layout=doc["keyboardLayout"] | "us";
  if(layout!="us" && layout!="dvorak")return "Keyboard layout must be us or dvorak";
  if (doc["version"].as<int>() != 1 || !doc["inputs"].is<JsonArray>()) return "Expected version 1 and inputs array";
  if(!doc["serialProtocol"].isNull() && (!doc["serialProtocol"].is<const char*>() || (doc["serialProtocol"]!="events" && doc["serialProtocol"]!="bitmask16")))return "Serial protocol must be events or bitmask16";
  if(doc["serialProtocol"]=="bitmask16"){
    if(doc["inputs"].size()!=16 || !doc["lights"].is<JsonArray>() || doc["lights"].size()!=16)return "bitmask16 requires exactly 16 inputs and 16 digital outputs";
    for(JsonObject input:doc["inputs"].as<JsonArray>())if(input["type"]!="button" && input["type"]!="switch")return "bitmask16 inputs must be buttons or switches";
    for(JsonObject output:doc["lights"].as<JsonArray>())if(rgbItem(output) || (!output["mode"].isNull() && output["mode"]!="onoff"))return "bitmask16 outputs must be digital";
  }
  for(JsonObject input:doc["inputs"].as<JsonArray>())if(!input["touchLatch"].isNull() && (!input["touchLatch"].is<bool>() || input["type"]!="button"))return "touchLatch requires a button and boolean value";
  JsonArray list = doc["inputs"];
  if (list.size() > MAX_INPUTS) return "Maximum 123 inputs";
  bool used[49] = {};
  bool usedMcp[8][16] = {};
  bool boardsEnabled[8] = {};
  if(!doc["mcp23017"].isNull() && !doc["mcp23017"].is<JsonObject>()) return "MCP23017 settings must be an object";
  JsonObject mcp=doc["mcp23017"];
  if(!mcp.isNull() && !mcp["enabled"].is<bool>()) return "MCP23017 enabled must be boolean";
  bool mcpEnabled=mcp["enabled"] | false;
  if(!mcp["boards"].isNull() && !mcp["boards"].is<JsonArray>())return "MCP23017 boards must be an array";
  if(!mcp["address"].isNull())return "Use boards instead of a single address";
  JsonArray boards=mcp["boards"];
  if(boards.size()>8)return "Maximum eight MCP23017 boards";
  bool seenBoards[8]={};
  for(JsonVariant entry:boards) {
    if(!entry.is<JsonObject>())return "Invalid MCP23017 board";
    JsonObject board=entry.as<JsonObject>();
    if(!board["address"].is<int>() || board["address"].as<int>()<0x20 || board["address"].as<int>()>0x27)return "MCP23017 address must be 0x20-0x27";
    if(!board["enabled"].is<bool>())return "Board enabled must be boolean";
    int slot=board["address"].as<int>()-0x20;
    if(seenBoards[slot])return "Duplicate MCP23017 board address";
    seenBoards[slot]=true;boardsEnabled[slot]=mcpEnabled && board["enabled"].as<bool>();
  }
  if(mcpEnabled) {
    if(!mcp["sda"].is<int>() || !mcp["scl"].is<int>() || !validI2cPins(mcp["sda"],mcp["scl"]))return touchProfile?"Touchscreen expansion must share SDA38/SCL39":"I2C pins must be distinct GPIO1-13";
    for(const char *key:{"sda","scl"}){int p=mcp[key];if(bootPin(p) && !(doc["allowStrapping"] | false))return "Enable boot-pin acknowledgement";used[p]=true;}
  }
  String ids[MAX_INPUTS]; int n=0;
  for (JsonObject item : list) {
    String id = item["id"] | "";
    if (!id.length() || id.length()>24) return "ID must have 1-24 characters";
    for (unsigned i=0;i<id.length();i++) if (!isalnum(id[i]) && id[i]!='_' && id[i]!='-') return "ID uses letters, digits, _ or -";
    for (int i=0;i<n;i++) if (ids[i]==id) return "Duplicate ID";
    ids[n++]=id;
    String type = item["type"] | "";
    if (type!="button" && type!="switch" && type!="encoder" && type!="selector") return "Unknown input type";
    if(!item["source"].isNull() && !item["source"].is<const char*>()) return "Input source must be a string";
    String source=item["source"] | "gpio";
    if(source!="gpio" && source!="mcp23017" && source!="virtual") return "Unknown input source";
    bool mcpPin=source=="mcp23017";
    if(mcpPin && (!mcpEnabled || type=="encoder")) return "MCP23017 must be enabled and supports only buttons/switches";
    if(type=="selector"){
      if(!item["positions"].is<JsonArray>() || item["positions"].size()<2 || item["positions"].size()>16)return "Selector requires 2-16 positions";
      int fallback=0,contacts=0;
      for(JsonVariant entry:item["positions"].as<JsonArray>()){
        if(!entry.is<JsonObject>())return "Invalid selector position";JsonObject position=entry.as<JsonObject>();
        String label=position["label"] | "";if(!label.length() || label.length()>24)return "Position labels need 1-24 characters";
        for(unsigned i=0;i<label.length();i++)if(label[i]=='\n'||label[i]=='\r')return "Position labels must be single-line";
        String error=validateMessage(position["message"]);if(error.length())return error;
        if(source=="virtual")continue;
        if(position["pin"].isNull()){fallback++;continue;}
        if(!position["pin"].is<int>())return "Position pin must be integer or null (center-off)";
        error=claimInputPin(item,position["pin"],used,usedMcp,boardsEnabled,doc["allowStrapping"] | false);if(error.length())return error;contacts++;
      }
      if(source!="virtual" && (fallback>1 || !contacts))return "Selector needs wired contacts and at most one unwired position";
    }else if(source!="virtual"){
      for(const char *key:{"pin","pinB"}){
        if(key[3]=='B' && type!="encoder")continue;
        if(!item[key].is<int>())return "Pin must be an integer";
        String error=claimInputPin(item,item[key],used,usedMcp,boardsEnabled,doc["allowStrapping"] | false);if(error.length())return error;
      }
    }
    if (!item["debounce"].is<int>() || item["debounce"].as<int>()<0 || item["debounce"].as<int>()>1000) return "Debounce must be 0-1000 ms";
    int steps=item["steps"] | 4;
    if (steps!=1 && steps!=2 && steps!=4) return "Encoder steps must be 1, 2 or 4";
    for(const char *key : {"press","release","cw","ccw"}) {
      if (!item[key].isNull() && !item[key].is<const char*>()) return "Messages must be strings";
      String msg=item[key] | "";
      if(msg.length()>128) return "Messages: max 128 bytes, single line";
      for(unsigned i=0;i<msg.length();i++)if(msg[i]=='\n' || msg[i]=='\r')return "Messages: max 128 bytes, single line";
      if(!validKeys(msg)) return "Invalid ascii key sequence";
    }
  }
  if(!doc["lights"].isNull() && !doc["lights"].is<JsonArray>())return "Lights must be an array";
  JsonArray lights=doc["lights"];
  if(lights.size()>MAX_LIGHTS)return "Maximum 139 lights";
  int lightIndex=0,stripCount=0,totalPixels=0;OutputChannels channels;
  for(JsonVariant entry:lights) {
    if(!entry.is<JsonObject>())return "Invalid output";
    JsonObject item=entry.as<JsonObject>();
    String id=item["id"] | "";
    if(!id.length() || id.length()>24)return "Output ID must have 1-24 characters";
    for(unsigned j=0;j<id.length();j++)if(!isalnum(id[j]) && id[j]!='_' && id[j]!='-')return "Invalid output ID";
    for(int j=0;j<lightIndex;j++)if(id==lights[j]["id"].as<String>())return "Duplicate output ID";
    lightIndex++;
    if(!item["buttonId"].isNull()){
      if(!item["buttonId"].is<const char*>())return "Backlight buttonId must be a button ID";
      String button=item["buttonId"];
      if(button.length()){
        if(rgbItem(item) || (!item["mode"].isNull() && item["mode"]!="onoff"))return "Button backlights require digital outputs";
        bool found=false;for(JsonObject input:list)if(input["id"].as<String>()==button && input["type"]=="button")found=true;
        if(!found)return "Backlight references a missing button";
        for(int j=0;j<lightIndex-1;j++)if(lights[j]["buttonId"].as<String>()==button)return "A button can have only one backlight";
      }
    }
    if(rgbItem(item)){
      bool builtin=item["source"]=="builtinRgb";int pin=builtin?builtinRgbPin:(item["pin"] | -1);
      int count=builtin?1:(item["count"] | 1);uint32_t color;
      if(++stripCount>MAX_STRIPS || count<1 || count>MAX_STRIP_PIXELS || (totalPixels+=count)>MAX_TOTAL_PIXELS)return "WS2812 limits: eight strips, 512 pixels each, 1024 total";
      if((!builtin && (!item["pin"].is<int>() || !validPin(pin))) || used[pin])return "WS2812 data pin unavailable or assigned";
      if((!item["count"].isNull() && !item["count"].is<int>()) || (builtin && (!item["pin"].isNull() && (!item["pin"].is<int>() || item["pin"].as<int>()!=builtinRgbPin))) || (builtin && !item["count"].isNull() && item["count"].as<int>()!=1))return "Invalid WS2812 pin/count";
      if(!item["color"].isNull() && (!item["color"].is<const char*>() || !parseColor(item["color"],color)))return "RGB color must be #RRGGBB";
      if(!item["brightness"].isNull() && (!item["brightness"].is<int>() || item["brightness"].as<int>()<0 || item["brightness"].as<int>()>100))return "RGB brightness must be 0-100";
      if((!item["mode"].isNull() && item["mode"]!="rgb") || (!item["activeLow"].isNull() && (!item["activeLow"].is<bool>() || item["activeLow"].as<bool>())))return "WS2812 requires rgb mode and active-high data";
      if(bootPin(pin) && !(doc["allowStrapping"] | false))return "Enable boot-pin acknowledgement";
      used[pin]=true;continue;
    }
    if(!item["activeLow"].isNull() && !item["activeLow"].is<bool>())return "Output activeLow must be boolean";
    String mode=item["mode"] | "onoff";
    if(!item["mode"].isNull() && !item["mode"].is<const char*>())return "Invalid output mode";
    if(mode!="onoff" && mode!="pwm" && mode!="servo")return "Output mode must be onoff, pwm or servo";
    if(mode!="onoff") {
      if(expanded(item))return "PWM and servo require native GPIO";
      int hz=mode=="servo"?50:(item["frequency"] | 1000);
      if(mode=="pwm" && ((!item["frequency"].isNull() && !item["frequency"].is<int>()) || hz<50 || hz>40000))return "PWM frequency must be an integer 50-40000 Hz";
      if(channels.allocate(hz)<0)return "PWM/servo combination exceeds eight channels or four paired timers";
      if(mode=="servo") {
        if(!item["frequency"].isNull() && (!item["frequency"].is<int>() || item["frequency"].as<int>()!=50))return "Servo frequency is fixed at 50 Hz";
        if(item["activeLow"] | false)return "Servo signals must be active high";
        for(const char *key:{"minUs","maxUs"})if(!item[key].isNull() && !item[key].is<int>())return "Servo pulse limits must be integers";
        if(!validServoLimits(item["minUs"] | 1000,item["maxUs"] | 2000))return "Servo pulse limits require 500 <= minUs < maxUs <= 2500";
      }
    }
    if(virtualItem(item))continue;
    if(!item["pin"].is<int>())return "Output pin must be an integer";
    int pin=item["pin"];
    String source=item["source"] | "gpio";
    if(!item["source"].isNull() && !item["source"].is<const char*>())return "Invalid output source";
    if(source=="mcp23017") {
      if(pin<0 || pin>15)return "Output pin must be GPA0-GPB7";
      if(!item["address"].is<int>() || item["address"].as<int>()<32 || item["address"].as<int>()>39)return "Invalid output board address";
      int slot=item["address"].as<int>()-32;
      if(!boardsEnabled[slot])return "Output references disabled or missing board";
      if(usedMcp[slot][pin])return "Output pin already assigned";
      usedMcp[slot][pin]=true;
    } else if(source=="gpio") {
      if(!validPin(pin) || used[pin])return "Output GPIO unavailable or already assigned";
      if(bootPin(pin) && !(doc["allowStrapping"] | false))return "Enable boot-pin acknowledgement for strapping pins";
      used[pin]=true;
    } else return "Unknown output source";
  }
  return "";
}
