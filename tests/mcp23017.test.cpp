#include <cassert>
#include <iostream>
#include "../src/mcp23017.h"
uint32_t testMillis=0;
int main() {
  TwoWire wire;auto &device=wire.devices[0x27];device.present=true;device.regs[0x12]=0xFE;device.regs[0x13]=0xBF;wire.begin(2,4,100000);wire.setTimeOut(10);
  Mcp23017Inputs mcp(wire);
  assert(!mcp.poll());
  mcp.begin(0x27,0xC181);
  assert(mcp.enabled && mcp.connected && wire.begun);
  assert(wire.sda==2 && wire.scl==4 && wire.frequency==100000 && wire.timeout==10);
  assert(wire.address==0x27);
  assert(device.regs[0]==0x7F && device.regs[1]==0x7F);
  assert(device.regs[0x0C]==1 && device.regs[0x0D]==0x41);
  assert(mcp.levels==0xBFFE); // GPA0 and GPB6 low; byte order matters.
  int reads=wire.reads;testMillis=4;assert(!mcp.poll() && wire.reads==reads);
  testMillis=5;device.regs[0x12]=0xFF;assert(mcp.poll() && mcp.levels==0xBFFF);
  device.present=false;testMillis=10;
  assert(!mcp.poll() && !mcp.connected && mcp.levels==0xBFFF);
  device.present=true;device.regs[0x0C]=0;device.regs[0x0D]=0;
  testMillis=1009;assert(!mcp.poll() && !mcp.connected);
  testMillis=1010;assert(mcp.poll() && mcp.connected);
  assert(device.regs[0x0C]==1 && device.regs[0x0D]==0x41); // Recovery restores pullups.
  device.shortRead=true;testMillis=1015;
  assert(!mcp.poll() && !mcp.connected && wire.available()==0);
  device.shortRead=false;testMillis=2015;assert(mcp.poll());
  mcp.end();assert(!mcp.enabled && !mcp.connected && wire.begun && !mcp.poll());
  device.present=false;mcp.begin(0x27,0xFFFF);assert(mcp.enabled && !mcp.connected);
  device.present=true;testMillis+=1000;assert(mcp.poll() && mcp.connected);
  // Unsigned scheduling survives millis rollover.
  mcp.end();testMillis=0xFFFFFFFD;mcp.begin(0x27,0);
  testMillis=2;assert(mcp.poll());
  assert(wire.begins==1 && wire.ends==0); // Per-board end never stops the shared bus.
  mcp.end();
  Mcp23017Inputs boards[8]={Mcp23017Inputs(wire),Mcp23017Inputs(wire),Mcp23017Inputs(wire),Mcp23017Inputs(wire),Mcp23017Inputs(wire),Mcp23017Inputs(wire),Mcp23017Inputs(wire),Mcp23017Inputs(wire)};
  for(int slot=0;slot<8;slot++){
    auto &d=wire.devices[32+slot];d.present=true;d.regs[0x12]=uint8_t(0xFF^(1<<slot));d.regs[0x13]=0xFF;
    boards[slot].begin(32+slot,uint16_t(1<<slot));
    assert(boards[slot].connected);
    assert(boards[slot].levels==uint16_t(0xFFFF^(1<<slot)));
    assert(d.regs[0x0C]==((1<<slot)&0x7F)); // Output-only pins never get pullups.
  }
  wire.devices[35].present=false;testMillis+=5;
  for(int slot=0;slot<8;slot++)assert(boards[slot].poll()==(slot!=3));
  assert(!boards[3].connected && boards[2].connected && boards[4].connected);
  boards[2].end();assert(wire.begun && boards[4].connected);
  wire.devices[35].present=true;testMillis+=1000;assert(boards[3].poll());
  assert(wire.begins==1 && wire.ends==0);
  mcp.end();device.present=true;
  wire.writeRegisters.clear();
  mcp.begin(0x27,0xFFFF,true,0x8181,0x8001);
  assert(wire.writeRegisters[2]==0x14 && wire.writeRegisters[3]==0); // Latch before output enable.
  assert(device.regs[0]==0x7E && device.regs[1]==0x7E);
  assert(device.regs[0x14]==1 && device.regs[0x15]==0x80); // Both polarities start off.
  assert(device.regs[0x0C]==0x7E && device.regs[0x0D]==0x7E);
  assert(mcp.setOutput(7,true));assert(device.regs[0x14]==0x81);
  device.regs[0x12]=0;testMillis+=5;assert(mcp.poll());
  assert(mcp.setOutput(8,true));assert(device.regs[0x14]==0x81 && device.regs[0x15]==0x81);
  assert(!mcp.setOutput(2,true)); // Inputs cannot be driven.
  device.present=false;assert(!mcp.setOutput(7,false) && !mcp.connected);
  device.present=true;testMillis+=1000;assert(mcp.poll());
  assert(device.regs[0x14]==1 && device.regs[0x15]==0x80); // Recovery never replays ON.
  assert(mcp.setOutput(7,true));mcp.end();assert(device.regs[0x14]==1);
  std::cout << "PASS: MCP23017 register setup, bank reads, polling, failed/short reads, recovery, shared bus isolation, all eight addresses and rollover\n";
}
