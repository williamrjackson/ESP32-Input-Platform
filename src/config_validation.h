#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

constexpr size_t MAX_CONFIG = 48000;
constexpr int MAX_INPUTS = 123; // 112 expansion + 11 local pins.
inline void normalizeConfig(JsonDocument &doc) {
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
inline bool validPin(int p) { return p >= 1 && p <= 13; }
inline bool expanded(JsonObject item) { return item["source"]=="mcp23017"; }
inline String validate(JsonDocument &doc) {
  normalizeConfig(doc);
  String layout=doc["keyboardLayout"] | "us";
  if(layout!="us" && layout!="dvorak")return "Keyboard layout must be us or dvorak";
  if (doc["version"].as<int>() != 1 || !doc["inputs"].is<JsonArray>()) return "Expected version 1 and inputs array";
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
    for(const char *key : {"sda","scl"}) {
      if(!mcp[key].is<int>() || !validPin(mcp[key])) return "I2C pins must be ESP32 GPIO1-13";
      int p=mcp[key];
      if(used[p]) return "SDA and SCL must use different pins";
      if(p==3 && !(doc["allowStrapping"] | false)) return "Enable boot-pin acknowledgement for GPIO3";
      used[p]=true;
    }
  }
  String ids[MAX_INPUTS]; int n=0;
  for (JsonObject item : list) {
    String id = item["id"] | "";
    if (!id.length() || id.length()>24) return "ID must have 1-24 characters";
    for (unsigned i=0;i<id.length();i++) if (!isalnum(id[i]) && id[i]!='_' && id[i]!='-') return "ID uses letters, digits, _ or -";
    for (int i=0;i<n;i++) if (ids[i]==id) return "Duplicate ID";
    ids[n++]=id;
    String type = item["type"] | "";
    if (type!="button" && type!="switch" && type!="encoder") return "Unknown input type";
    if(!item["source"].isNull() && !item["source"].is<const char*>()) return "Input source must be a string";
    String source=item["source"] | "gpio";
    if(source!="gpio" && source!="mcp23017") return "Unknown input source";
    bool mcpPin=source=="mcp23017";
    if(mcpPin && (!mcpEnabled || type=="encoder")) return "MCP23017 must be enabled and supports only buttons/switches";
    int count = type=="encoder" ? 2:1;
    for(int i=0;i<count;i++) {
      const char *key = i ? "pinB":"pin";
      if (!item[key].is<int>()) return "Pin must be an integer";
      int p=item[key];
      if(mcpPin) {
        if(p<0 || p>15 || p==7 || p==15) return "MCP23017 inputs must be GPA0-GPA6 or GPB0-GPB6; GPA7/GPB7 are output-only";
        if(!item["address"].is<int>() || item["address"].as<int>()<0x20 || item["address"].as<int>()>0x27)return "Input must select an MCP23017 address";
        int slot=item["address"].as<int>()-0x20;
        if(!boardsEnabled[slot])return "Input references a disabled or missing MCP23017 board";
        if(usedMcp[slot][p]) return "MCP23017 pin already assigned on this board";
        usedMcp[slot][p]=true; continue;
      }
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
      if(msg.length()>128) return "Messages: max 128 bytes, single line";
      for(unsigned i=0;i<msg.length();i++)if(msg[i]=='\n' || msg[i]=='\r')return "Messages: max 128 bytes, single line";
      if(!validKeys(msg)) return "Invalid ascii key sequence";
    }
  }
  return "";
}
