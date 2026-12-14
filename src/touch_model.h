#pragma once
#include <stdint.h>
#include <stddef.h>
struct TouchDetents {
  int pending=0,last=50;
  void move(int value){int next=pending+value-last;pending=next>100?100:next< -100?-100:next;last=value;}
  void center(){last=50;}
  void step(int delta){int next=pending+delta;pending=next>100?100:next< -100?-100:next;}
  int direction()const{return pending>0?1:pending<0?-1:0;}
  void accept(){pending-=direction();}
};
inline bool decodePanelTouch(const uint8_t *data,size_t length,int &x,int &y,int maxX=320,int maxY=480){
  if(length<11 || length>74 || (length-4)%7 || maxX<2 || maxY<2)return false;
  for(size_t i=0;i<(length-4)/7;i++){
    const uint8_t *p=data+4+i*7;if(!(p[0]&0x80))continue;
    int rawX=((p[0]&0x3F)<<8)|p[1],rawY=((p[2]&0x3F)<<8)|p[3];
    if(rawX>=maxX || rawY>=maxY)return false;
    x=rawX*320/maxX;y=rawY*480/maxY;return true;
  }
  return false;
}
