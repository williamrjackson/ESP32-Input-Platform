#pragma once
#include <stdint.h>
inline int selectorChoice(uint16_t active,int count,int fallback){
  int selected=-1;for(int i=0;i<count;i++)if(active&(1u<<i)){if(selected>=0)return -1;selected=i;}
  return selected>=0?selected:fallback;
}
struct SelectorDebounce {
  int candidate=-1;uint32_t changed=0;
  void reset(int value,uint32_t now){candidate=value;changed=now;}
  bool update(int value,int selected,uint32_t now,uint32_t debounce){
    if(value!=candidate){candidate=value;changed=now;}
    return value>=0 && value!=selected && uint32_t(now-changed)>=debounce;
  }
};
