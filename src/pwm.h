#pragma once
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr int MAX_PWM = 8;
constexpr double MAX_FADE_SECONDS = 86400; // Keep millis arithmetic safely below rollover.
inline bool validPwmRequest(double percent,double seconds) {
  return isfinite(percent) && percent>=0 && percent<=100 &&
    isfinite(seconds) && seconds>=0 && seconds<=MAX_FADE_SECONDS;
}
// Strict decimal fields: never interpret malformed serial input as zero.
inline bool pwmNumber(const char *text,double &out) {
  bool digit=false,dot=false;
  if(!text || !*text)return false;
  for(const char *p=text;*p;p++) {
    if(*p>='0' && *p<='9')digit=true;
    else if(*p=='.' && !dot)dot=true;
    else return false;
  }
  if(!digit)return false;
  out=strtod(text,nullptr);return isfinite(out);
}
inline bool parsePwmValues(const char *text,double &percent,double &seconds) {
  if(!text || strlen(text)>96)return false;
  char copy[97];strcpy(copy,text);char *colon=strchr(copy,':');
  seconds=0;
  if(colon){*colon++=0;if(!pwmNumber(colon,seconds))return false;}
  return pwmNumber(copy,percent) && validPwmRequest(percent,seconds);
}
struct PwmFade {
  double from=0,target=0;
  uint32_t started=0,duration=0;
  double value(uint32_t now) {
    uint32_t elapsed=now-started;
    if(!duration || elapsed>=duration){from=target;duration=0;return target;}
    return from+(target-from)*double(elapsed)/duration;
  }
  bool fading(uint32_t now) const {return duration && uint32_t(now-started)<duration && from!=target;}
  bool set(double percent,double seconds,uint32_t now) {
    if(!validPwmRequest(percent,seconds))return false;
    from=value(now);target=percent;started=now;duration=uint32_t(seconds*1000+0.5);return true;
  }
  uint16_t duty(uint32_t now,bool activeLow,uint16_t maximum=4095) {
    uint16_t duty=uint16_t(value(now)*maximum/100.0+0.5);
    return activeLow ? maximum-duty : duty;
  }
};

// Arduino 2.x binds channel pairs to four timers. Never reconfigure a timer
// already driving an output at a different frequency.
struct OutputChannels {
  int frequencies[4]={},counts[4]={};
  int allocate(int hz) {
    for(int t=0;t<4;t++)if(frequencies[t]==hz && counts[t]<2)return t*2+counts[t]++;
    for(int t=0;t<4;t++)if(!counts[t]){frequencies[t]=hz;counts[t]=1;return t*2;}
    return -1;
  }
};
inline int outputResolution(int hz){return hz==50?13:hz<=19000?12:10;}
inline bool validServoLimits(int minUs,int maxUs){return minUs>=500 && maxUs<=2500 && minUs<maxUs;}
inline int servoPulse(double angle,int minUs,int maxUs){return int(minUs+(maxUs-minUs)*angle/180.0+0.5);}
inline uint16_t servoDuty(int pulseUs){return uint16_t(pulseUs*8192.0/20000.0+0.5);}
