#pragma once
#include <ArduinoJson.h>
// The first touchscreen firmware treated every assignment as virtual. Migrate
// only its saved config at boot; never silently repurpose those display pins.
inline bool migrateTouchVirtualConfig(JsonDocument &doc){
  if(doc["ioProfile"]=="touch-s3")return false;
  for(const char *key:{"inputs","lights","outputs"})for(JsonObject item:doc[key].as<JsonArray>()){
    if(item["source"].isNull() || item["source"]=="gpio" || item["source"]=="mcp23017")item["source"]="virtual";
  }
  if(doc["mcp23017"].is<JsonObject>())doc["mcp23017"]["enabled"]=false;
  doc["ioProfile"]="touch-s3";return true;
}
