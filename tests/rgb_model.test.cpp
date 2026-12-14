#include <cassert>
#include <iostream>
#include "../src/rgb_model.h"
int main(){
 uint32_t color;assert(parseColor("#Ff8040",color)&&color==0xFF8040);
 for(const char *bad:{"ff0000","#fff","#1234567","#zz0000",""})assert(!parseColor(bad,color));
 assert(scaleRgb(0xFF8040,100)==0xFF8040 && scaleRgb(0xFF8040,0)==0 && scaleRgb(0xFF8040,50)==0x804020);
 RgbState state;state.begin(512,0x112233,25);assert(!state.on && state.rendered(0)==0);
 state.setOn(true);assert(state.rendered(0)==scaleRgb(0x112233,25));
 for(int n=0;n<100;n++){state.setOn(false);state.setOn(true);}assert(state.pixels[0]==0x112233);
 state.fill(0xFF0000,100);assert(state.uniform() && state.rendered(511)==0xFF0000);
 assert(state.setPixel(10,0x00FF00)&&!state.uniform()&&state.pixels[9]==0xFF0000);
 assert(!state.setPixel(-1,1)&&!state.setPixel(512,1));
 state.fill(0x010203,0);assert(!state.on);state.setOn(true);assert(state.brightness==100 && state.rendered(0)==0x010203);
 int values[5]={};assert(parseRgbFields("255:0:32",values,3,1)&&values[2]==32);
 assert(parseRgbFields("255:0:32:50",values,3,1)&&values[3]==50);
 assert(parseRgbFields("511:0:0:255",values,4));
 for(const char *bad:{"", "1:2", "1:2:3:","1:2:3:4:5", "1:-2:3", "1:2x:3", "1:2.5:3"})assert(!parseRgbFields(bad,values,3,1));
 std::cout<<"PASS: RGB parsing, brightness scaling, retained colors, per-pixel updates and strict serial fields\n";
}
