#pragma once
constexpr int WIFI_OFF=0, WIFI_AP=2;
struct IPAddress {
  int a,b,c,d;
  IPAddress(int w,int x,int y,int z):a(w),b(x),c(y),d(z){}
};
