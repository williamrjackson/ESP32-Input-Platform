#include <cassert>
#include <algorithm>
#include <iostream>
#include "../src/addressable_outputs.h"
uint32_t grb(int pixel){uint32_t result=0;for(int i=pixel*24;i<(pixel+1)*24;i++){auto &bit=transmitted[i];assert(bit.level0==1&&bit.level1==0&&bit.duration0+bit.duration1==50);result=(result<<1)|(bit.duration0==32);}return result;}
int main(){
 AddressableOutputs outputs;assert(outputs.begin(0,5,3,0xFF0000,100));assert(installed&&transmitted.size()==72&&grb(0)==0);
 outputs.strips[0].state.setOn(true);assert(outputs.show(0)&&grb(0)==0x00FF00&&grb(2)==0x00FF00);
 outputs.strips[0].state.setPixel(1,0x0000FF);assert(outputs.show(0)&&grb(0)==0x00FF00&&grb(1)==0x0000FF);
 assert(outputs.begin(1,6,512,0x00FF00,50));assert(rmtPin==6&&transmitted.size()==512*24&&grb(511)==0);
 outputs.strips[1].state.setOn(true);assert(outputs.show(1)&&grb(511)==0x800000);
 assert(std::find(clearedPins.begin(),clearedPins.end(),5)!=clearedPins.end());
 assert(outputs.show(0)&&rmtPin==5&&grb(1)==0x0000FF);
 failTransfer=true;assert(!outputs.show(0)&&!outputs.strips[0].ready);failTransfer=false;
 outputs.end();assert(!installed&&outputs.items==nullptr&&outputs.itemCapacity==0&&grb(511)==0);
 failAllocation=true;assert(!outputs.begin(0,7,512,0xFFFFFF,100));failAllocation=false;outputs.end();
 std::cout<<"PASS: WS2812 GRB waveform, startup/off frames, pixel isolation, 512 pixels, shared transmitter routing and failures\n";
}
