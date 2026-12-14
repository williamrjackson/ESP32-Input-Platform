#pragma once
#include <ArduinoJson.h>
inline const char *configurationName(JsonDocument &doc){
  const char *name=doc["name"] | "";return *name?name:"Input Studio";
}
inline bool validConfigurationName(JsonDocument &doc){
  if(doc["name"].isNull())return true;
  if(!doc["name"].is<const char*>())return false;
  JsonString name=doc["name"].as<JsonString>();if(name.size()>64)return false;
  for(size_t i=0;i<name.size();i++){unsigned char c=name.c_str()[i];if(c<32||c==127)return false;}
  return true;
}
