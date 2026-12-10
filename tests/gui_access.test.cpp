#include <cassert>
#include <iostream>
#include <string>
#include <vector>
#include "../src/gui_access.h"
std::vector<std::string> calls;
struct Radio {
  int current=WIFI_OFF,fail=0;
  bool mode(int m){calls.push_back(m==WIFI_AP?"radio-ap":"radio-off");if(fail==(m==WIFI_AP?1:5))return false;current=m;return true;}
  bool softAPConfig(IPAddress ip,IPAddress gw,IPAddress mask){calls.push_back("ip");assert(ip.a==192 && ip.d==1 && gw.d==1 && mask.d==0);return fail!=2;}
  bool softAP(const char *ssid,const char *pass){calls.push_back("ap");assert(std::string(ssid)=="Studio" && std::string(pass)=="password");return fail!=3;}
  bool softAPdisconnect(bool poweroff){calls.push_back("disconnect");assert(poweroff);return true;}
};
struct Http {
  bool active=false;
  void begin(){calls.push_back("http-start");active=true;}
  void stop(){calls.push_back("http-stop");active=false;}
};
struct Dns {
  bool active=false,ok=true;
  bool start(int port,const char *name,IPAddress){calls.push_back("dns-start");assert(port==53 && std::string(name)=="*");active=ok;return ok;}
  void stop(){calls.push_back("dns-stop");active=false;}
};
struct Mdns {
  bool active=false,ok=true;
  bool begin(const char *host){calls.push_back("mdns-start");assert(std::string(host)=="studio");active=ok;return ok;}
  void addService(const char*,const char*,int){calls.push_back("mdns-http");}
  void end(){calls.push_back("mdns-stop");active=false;}
};
int main(){
  Radio radio;Http http;Dns dns;Mdns mdns;
  GuiAccess<Radio,Http,Dns,Mdns> gui(radio,http,dns,mdns,IPAddress(192,168,4,1));
  assert(!gui.enabled());
  assert(gui.enable("Studio","password","studio"));
  assert(gui.enabled() && http.active && dns.active && mdns.active && radio.current==WIFI_AP);
  auto before=calls.size();assert(gui.enable("Studio","password","studio"));assert(calls.size()==before);
  calls.clear();assert(gui.disable());
  assert((calls==std::vector<std::string>{"http-stop","dns-stop","mdns-stop","disconnect","radio-off"}));
  assert(!gui.enabled() && !http.active && !dns.active && !mdns.active && radio.current==WIFI_OFF);
  assert(gui.disable()); // Repeated launch commands are safe.
  assert(gui.enable("Studio","password","studio"));assert(gui.enabled());
  gui.disable();
  for(int failure=1;failure<=4;failure++){
    radio.fail=failure;dns.ok=failure!=4;
    assert(!gui.enable("Studio","password","studio"));
    assert(!gui.enabled() && !http.active && !dns.active && !mdns.active && radio.current==WIFI_OFF);
  }
  radio.fail=0;dns.ok=true;mdns.ok=false;
  assert(gui.enable("Studio","password","studio"));assert(http.active && dns.active);gui.disable();
  radio.fail=5;assert(!gui.disable()); // Caller must not acknowledge successful radio shutdown.
  std::cout << "PASS: GUI shutdown order, radio off, restart, repeated commands and startup/shutdown failures\n";
}
