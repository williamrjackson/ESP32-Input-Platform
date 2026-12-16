#pragma once
#include <stdint.h>
#include <stddef.h>
// Channel zero is the leftmost character, matching the original array order.
struct Bitmask16 {
  uint16_t held=0;
  uint32_t lastReport=0;
  void reset(){held=0;lastReport=0;}
  void set(int index,bool down){if(index<0||index>=16)return;uint16_t mask=uint16_t(1u<<index);if(down)held|=mask;else held&=~mask;}
  void encode(char (&text)[17])const{for(int i=0;i<16;i++)text[i]=(held&(1u<<i))?'1':'0';text[16]=0;}
  static bool decode(const char *text,size_t size,uint16_t &value){
    if(size!=16)return false;uint16_t next=0;
    for(int i=0;i<16;i++){if(text[i]!='0'&&text[i]!='1')return false;if(text[i]=='1')next|=1u<<i;}
    value=next;return true;
  }
  bool due(uint32_t now)const{return uint32_t(now-lastReport)>=20;}
};
