#include <cassert>
#include <iostream>
#include <limits>
#include "../src/pwm.h"
int main() {
  PwmFade fade;
  assert(fade.value(0)==0 && fade.duty(0,false)==0 && fade.duty(0,true)==4095);
  assert(fade.set(100,2,100));
  assert(fade.value(100)==0 && fade.value(1100)==50 && fade.fading(1100));
  assert(fade.duty(1100,false)==2048 && fade.duty(1100,true)==2047);
  // A replacement starts from the interpolated value, including a downward fade.
  assert(fade.set(0,1,1100));assert(fade.value(1600)==25);
  assert(fade.value(2100)==0 && !fade.fading(2100));
  assert(fade.set(75,0,2200));assert(fade.value(2200)==75);
  assert(!fade.set(101,1,2200) && fade.value(2200)==75);
  assert(!fade.set(50,-1,2200));assert(!fade.set(50,86401,2200));
  assert(!fade.set(std::numeric_limits<double>::quiet_NaN(),0,2200));
  assert(!fade.set(50,std::numeric_limits<double>::infinity(),2200));
  assert(fade.set(100,0,0));assert(fade.set(0,0.1,0xFFFFFFD0));
  assert(fade.value(2)==50);assert(fade.value(52)==0);
  assert(fade.value(0xFFFFFFD1)==0); // Completed fades cannot restart on a later millis wrap.
  assert(fade.set(100,0.0001,60) && fade.value(60)==100); // Sub-ms duration rounds to immediate.
  PwmFade other;assert(other.set(100,10,100));
  assert(fade.set(0,1,100));assert(fade.value(600)==50 && other.value(600)==5);
  double percent,seconds;
  assert(parsePwmValues("75",percent,seconds) && percent==75 && seconds==0);
  assert(parsePwmValues("12.5:2.75",percent,seconds) && percent==12.5 && seconds==2.75);
  assert(parsePwmValues("0:86400",percent,seconds));
  for(const char *bad:{"",":","no", "50:","50:1:2","101","-1","50:-2","50:86401","NaN","inf","50:nan","1e2","50x","50:2s","50: 2",".:","50:1.2.3"})assert(!parsePwmValues(bad,percent,seconds));
  OutputChannels channels;
  assert(channels.allocate(50)==0 && channels.allocate(25000)==2);
  assert(channels.allocate(50)==1 && channels.allocate(25000)==3);
  assert(channels.allocate(1000)==4 && channels.allocate(1000)==5);
  assert(channels.allocate(40000)==6 && channels.allocate(40000)==7);
  assert(channels.allocate(50)==-1); // Four full timers, no spare channel.
  OutputChannels distinct;for(int hz:{50,1000,2000,25000})assert(distinct.allocate(hz)>=0);
  assert(distinct.allocate(40000)==-1); // Unused channels cannot change another output's frequency.
  assert(distinct.allocate(50)==1);
  assert(outputResolution(50)==13 && outputResolution(1000)==12 && outputResolution(25000)==10);
  assert(validServoLimits(1000,2000) && validServoLimits(500,2500));
  assert(!validServoLimits(499,2000) && !validServoLimits(1000,2501) && !validServoLimits(1500,1000));
  assert(servoPulse(0,1000,2000)==1000 && servoPulse(90,1000,2000)==1500 && servoPulse(180,1000,2000)==2000);
  assert(servoDuty(1000)==410 && servoDuty(1500)==614 && servoDuty(2000)==819);
  fade.set(100,0,0);assert(fade.duty(0,false,1023)==1023 && fade.duty(0,true,1023)==0);
  std::cout<<"PASS: PWM interpolation, interruption, polarity, endpoints, rollover, invalid values and strict serial fields\n";
}
