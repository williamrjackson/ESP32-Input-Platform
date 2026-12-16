#include <cassert>
#include <iostream>
#include "../src/touch_layout.h"
void check(TouchLayout &layout){
 for(int i=0;i<layout.count;i++){
  auto &r=layout.items[i];assert(r.page>=0&&r.page<layout.pages&&r.x>=0&&r.y>=0&&r.x+r.width<=layout.width&&r.y+r.height<=layout.height);
  if(r.button)assert(r.width==r.height&&r.width>=64);
  int row=0;for(int j=0;j<layout.count;j++)if(layout.items[j].button&&layout.items[j].page==r.page&&layout.items[j].y==r.y)row++;assert(row<=4);
  for(int j=0;j<i;j++){auto &b=layout.items[j];if(b.page==r.page)assert(r.x+r.width<=b.x||b.x+b.width<=r.x||r.y+r.height<=b.y||b.y+b.height<=r.y);}
 }
}
int main(){
 TouchLayout layout;
 for(int i=0;i<3;i++)layout.items[i].button=true;layout.build(3,296,374);check(layout);
 assert(layout.pages==1&&layout.items[0].width==144);
 assert(layout.items[0].y==layout.items[1].y&&layout.items[2].y>layout.items[0].y);
 assert(layout.items[2].x==(layout.width-layout.items[2].width)/2);
 layout.items[3].button=false;layout.build(4,296,374);check(layout);
 assert(layout.pages==1&&layout.items[2].y>layout.items[0].y);
 for(int i=0;i<4;i++)layout.items[i].button=true;layout.build(4);check(layout);
 assert(layout.pages==1&&layout.items[0].width==144&&layout.items[0].y==layout.items[1].y&&layout.items[2].y>layout.items[0].y);
 layout.items[4].button=layout.items[5].button=false;layout.build(6,296,374);check(layout);
 assert(layout.pages==1&&layout.items[0].width>=68);
 // Train Symphony: balancing output pages must not split the intact 4x4 grid.
 for(int i=0;i<32;i++)layout.items[i].button=i<16;layout.build(32,296,330);check(layout);
 assert(layout.pages==4&&layout.items[16].page==1);
 for(int i=0;i<16;i++){
  const auto &r=layout.items[i];assert(r.page==0&&r.width==68);
  assert(r.x==(i%4)*76&&r.y==17+(i/4)*76);
 }
 for(int count=0;count<=262;count++){
  for(int i=0;i<count;i++)layout.items[i].button=true;layout.build(count);check(layout);
  assert(layout.pages==std::max(1,(count+15)/16));
 }
 uint32_t random=1;
 for(int test=0;test<500;test++){
  int count=test%263;for(int i=0;i<count;i++){random=random*1664525+1013904223;layout.items[i].button=(random&7)<5;}
  layout.build(count);check(layout);
 }
 for(int i=0;i<20;i++)layout.items[i].button=true;layout.build(20,296,374);check(layout);assert(layout.pages==1);
 layout.build(20,776,330);check(layout);
 std::cout<<"PASS: responsive square grids, 2x2 preference, dense mixed rows, centering, all mappings and non-overlap\n";
}
