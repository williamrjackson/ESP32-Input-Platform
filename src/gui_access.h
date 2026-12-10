#pragma once
#include <WiFi.h>

// Own the complete GUI network lifecycle. Turning the radio off (rather than
// hiding the SSID) disconnects clients and prevents new Wi-Fi connections.
template<class Radio, class Http, class Dns, class Mdns>
class GuiAccess {
  Radio &radio;
  Http &http;
  Dns &dns;
  Mdns &mdns;
  IPAddress ip;
  bool active=false;
public:
  GuiAccess(Radio &r, Http &h, Dns &d, Mdns &m, IPAddress address):
    radio(r),http(h),dns(d),mdns(m),ip(address) {}
  bool enabled() const { return active; }
  bool disable() {
    active=false;
    http.stop(); dns.stop(); mdns.end();
    radio.softAPdisconnect(true);
    return radio.mode(WIFI_OFF);
  }
  bool enable(const char *ssid, const char *password, const char *hostname) {
    if(active) return true;
    if(!radio.mode(WIFI_AP) ||
       !radio.softAPConfig(ip,ip,IPAddress(255,255,255,0)) ||
       !radio.softAP(ssid,password) || !dns.start(53,"*",ip)) {
      disable(); return false;
    }
    // mDNS is optional: the IP and captive DNS remain usable if it fails.
    if(mdns.begin(hostname)) mdns.addService("http","tcp",80);
    http.begin(); active=true; return true;
  }
};
