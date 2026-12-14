#include <cassert>
#include <iostream>
#include "../src/selector.h"
int main(){
 assert(selectorChoice(1,3,1)==0 && selectorChoice(4,3,1)==2 && selectorChoice(0,3,1)==1);
 assert(selectorChoice(0,2,-1)==-1 && selectorChoice(3,3,1)==-1);
 assert(selectorChoice(1u<<15,16,-1)==15);
 SelectorDebounce d;d.reset(0,100);
 assert(!d.update(1,0,105,20));assert(!d.update(0,0,110,20));assert(!d.update(1,0,115,20));
 assert(!d.update(1,0,134,20));assert(d.update(1,0,135,20));
 d.reset(0,0xFFFFFFF0);assert(!d.update(2,0,0xFFFFFFF1,20));assert(d.update(2,0,5,20));
 assert(!d.update(-1,0,100,0));
 std::cout<<"PASS: two/three/multi-position contacts, center-off, invalid combinations, debounce and rollover\n";
}
