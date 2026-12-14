#include <cassert>
#include <iostream>
#include <Arduino.h>
bool validKeys(const String&){return true;}
#include "../src/config_validation.h"
#include "../src/touch_migration.h"
int main(){
 JsonDocument d;
 deserializeJson(d,R"({"version":1,"inputs":[{"id":"boot","type":"button","pin":0,"debounce":20}],"allowStrapping":true,"lights":[{"id":"led","source":"builtinRgb","mode":"rgb"},{"id":"strip","source":"ws2812","pin":43,"count":300,"mode":"rgb"}]})");
 assert(validate(d).empty());
 for(int reserved:{1,9,10,12,19,20,38,39,40,41,48}){d["lights"][1]["pin"]=reserved;assert(!validate(d).empty());}
 d["lights"][1]["pin"]=43;d["allowStrapping"]=false;assert(!validate(d).empty());d["allowStrapping"]=true;
 d["mcp23017"]["enabled"]=true;d["mcp23017"]["sda"]=38;d["mcp23017"]["scl"]=39;assert(validate(d).empty());
 d["mcp23017"]["sda"]=43;assert(!validate(d).empty());
 deserializeJson(d,R"({"version":1,"inputs":[{"id":"old","type":"button","pin":1,"debounce":20}],"lights":[{"id":"oldOutput","pin":10,"mode":"pwm"}],"mcp23017":{"enabled":true,"sda":2,"scl":4}})");
 assert(migrateTouchVirtualConfig(d));assert(d["inputs"][0]["source"]=="virtual" && d["lights"][0]["source"]=="virtual");
 assert(!d["mcp23017"]["enabled"].as<bool>() && validate(d).empty());assert(!migrateTouchVirtualConfig(d));
 d["inputs"][0]["source"]="gpio";assert(!validate(d).empty());
 std::cout<<"PASS: touchscreen pin reservations, shared bus, BOOT acknowledgement and safe legacy migration\n";
}
