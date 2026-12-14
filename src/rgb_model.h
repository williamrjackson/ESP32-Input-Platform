#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
constexpr int MAX_STRIPS=8,MAX_STRIP_PIXELS=512,MAX_TOTAL_PIXELS=1024;
inline bool parseColor(const char *text,uint32_t &color){
  if(!text || strlen(text)!=7 || text[0]!='#')return false;
  color=0;for(int i=1;i<7;i++){char c=text[i];int n=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;if(n<0)return false;color=(color<<4)|n;}return true;
}
inline uint32_t scaleRgb(uint32_t color,int brightness){
  uint32_t result=0;for(int shift:{0,8,16})result|=((((color>>shift)&255)*brightness+50)/100)<<shift;return result;
}
struct RgbState {
  std::vector<uint32_t> pixels;
  int brightness=25,lastBrightness=25;bool on=false;
  void begin(int count,uint32_t color,int level){pixels.assign(count,color);brightness=lastBrightness=level;on=false;}
  void fill(uint32_t color,int level){for(auto &pixel:pixels)pixel=color;brightness=level;if(level>0)lastBrightness=level;on=level>0;}
  void setOn(bool enabled){on=enabled;if(on && brightness==0)brightness=lastBrightness>0?lastBrightness:25;}
  bool setPixel(int index,uint32_t color){if(index<0 || index>=int(pixels.size()))return false;pixels[index]=color;on=true;if(brightness==0)brightness=lastBrightness>0?lastBrightness:25;return true;}
  uint32_t rendered(int index)const{return on?scaleRgb(pixels[index],brightness):0;}
  bool uniform()const{for(auto color:pixels)if(color!=pixels[0])return false;return true;}
};
inline bool parseRgbFields(const char *text,int *values,int required,int optional=-1){
  int n=0;if(!text||!*text)return false;
  while(*text){if(n>=required+1)return false;int value=0,digits=0;
    while(*text && *text!=':'){if(*text<'0'||*text>'9'||++digits>4)return false;value=value*10+*text++-'0';}
    values[n++]=value;if(*text==':'){text++;if(!*text)return false;}
  }
  return n==required || (optional>=0 && n==required+1);
}
