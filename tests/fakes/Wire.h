#pragma once
#include <stdint.h>
#include <array>
#include <vector>
extern uint32_t testMillis;
inline uint32_t millis() { return testMillis; }
class TwoWire {
public:
  struct Device {bool present=false,shortRead=false;std::array<uint8_t,256> regs{};};
  std::array<Device,128> devices{};
  bool beginOk=true, begun=false;
  int begins=0,ends=0;
  uint8_t address=0, selected=0;
  int sda=-1,scl=-1,timeout=0,reads=0,writes=0;
  uint32_t frequency=0;
  std::vector<uint8_t> tx,rx;
  std::vector<uint8_t> writeRegisters;
  bool begin(int a,int b,uint32_t hz){sda=a;scl=b;frequency=hz;begins++;begun=beginOk;return begun;}
  void end(){ends++;begun=false;}
  void setTimeOut(int ms){timeout=ms;}
  void beginTransmission(uint8_t a){address=a;tx.clear();}
  void write(uint8_t b){tx.push_back(b);}
  int endTransmission(bool=true){
    if(!begun||!devices[address].present)return 2;
    selected=tx[0];
    if(tx.size()>1)writeRegisters.push_back(selected);
    for(unsigned i=1;i<tx.size();i++){devices[address].regs[uint8_t(selected+i-1)]=tx[i];writes++;}
    return 0;
  }
  uint8_t requestFrom(uint8_t a,uint8_t count){
    address=a;reads++;rx.clear();
    if(!begun||!devices[address].present)return 0;
    int n=devices[address].shortRead?1:count;
    for(int i=0;i<n;i++)rx.push_back(devices[address].regs[uint8_t(selected+i)]);
    return uint8_t(rx.size());
  }
  int available(){return int(rx.size());}
  int read(){int b=rx.front();rx.erase(rx.begin());return b;}
};
