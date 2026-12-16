#include <cassert>
#include <cstring>
#include <iostream>
#include "../src/bitmask_protocol.h"
int main(){
 Bitmask16 state;char text[17];state.encode(text);assert(!strcmp(text,"0000000000000000"));
 state.set(0,true);state.set(1,true);state.set(15,true);state.encode(text);assert(!strcmp(text,"1100000000000001"));
 state.set(1,false);state.encode(text);assert(!strcmp(text,"1000000000000001"));
 state.set(-1,true);state.set(16,true);assert(state.held==0x8001);
 for(unsigned value=0;value<65536;value++){state.held=value;state.encode(text);uint16_t mask=0;assert(Bitmask16::decode(text,16,mask)&&mask==value);}
 uint16_t unchanged=123;for(const char *bad:{"","1","11111111111111111","100000000000000x","100000000000000\n"})assert(!Bitmask16::decode(bad,strlen(bad),unchanged)&&unchanged==123);
 state.lastReport=100;assert(!state.due(119)&&state.due(120));state.lastReport=0xfffffff0;assert(state.due(4));state.reset();assert(!state.held);
 std::cout<<"PASS: simultaneous buttons, release isolation, all 65536 masks, malformed frames, report timing and reset\n";
}
