#include <cassert>
#include <iostream>
#include "../src/touch_model.h"
int main(){
 TouchDetents d;d.move(53);assert(d.pending==3);d.accept();assert(d.pending==2);
 d.move(49);assert(d.pending==-2);d.center();d.move(50);assert(d.pending==-2);
 d.step(1);assert(d.pending==-1);d.accept();assert(d.pending==0);
 for(int n=0;n<500;n++)d.step(1);assert(d.pending==100);
 uint8_t report[74]={};int x=-1,y=-1;
 assert(!decodePanelTouch(report,74,x,y));report[4]=0x81;report[5]=0x3F;report[6]=1;report[7]=0xDF;
 assert(decodePanelTouch(report,74,x,y) && x==319 && y==479);
 assert(decodePanelTouch(report,11,x,y));assert(!decodePanelTouch(report,10,x,y));assert(!decodePanelTouch(report,73,x,y));report[5]=0x40;assert(!decodePanelTouch(report,74,x,y));
 report[4]=0;report[11]=0x80;report[12]=100;report[13]=0;report[14]=200;
 assert(decodePanelTouch(report,74,x,y) && x==100 && y==200);
 assert(decodePanelTouch(report,74,x,y,640,960) && x==50 && y==100);
 std::cout<<"PASS: bounded detent queue, centering, touch coordinates, invalid and short reports\n";
}
