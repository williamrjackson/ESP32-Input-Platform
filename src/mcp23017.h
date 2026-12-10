#pragma once
#include <Wire.h>

// Mixed input/output MCP23017 driver. Every transaction is checked: a failed read must
// never turn a disconnected board into apparent button presses. The shared
// Wire bus is owned by the application, not by any individual expander.
class Mcp23017Inputs {
  TwoWire &bus;
  uint8_t address = 0x20;
  uint16_t pullups = 0, outputs = 0, offLevels = 0, latch = 0;
  uint32_t lastPoll = 0;
  bool started = false;
  bool write8(uint8_t reg, uint8_t value) {
    bus.beginTransmission(address); bus.write(reg); bus.write(value);
    return bus.endTransmission() == 0;
  }
  bool write16(uint8_t reg, uint16_t value) {
    bus.beginTransmission(address); bus.write(reg);
    bus.write(uint8_t(value)); bus.write(uint8_t(value >> 8));
    return bus.endTransmission() == 0;
  }
  bool read() {
    bus.beginTransmission(address); bus.write(uint8_t(0x12)); // GPIOA/B, BANK=0
    if (bus.endTransmission(false) != 0) return false;
    if (bus.requestFrom(address, uint8_t(2)) != 2) {
      while (bus.available()) bus.read();
      return false;
    }
    uint8_t a=bus.read(), b=bus.read();
    levels=uint16_t(a) | (uint16_t(b) << 8);
    return true;
  }
  bool configure() {
    // 0x05 is IOCONA in BANK=1 or GPINTENB in BANK=0. Clear BANK first,
    // then preload inactive levels before enabling configured outputs.
    latch=offLevels;
    return write8(0x05,0) && write8(0x0A,0) &&
      write16(0x14,latch) && write16(0x00,uint16_t(~(outputs | 0x8080))) && write16(0x02,0) &&
      write16(0x04,0) && write16(0x0C,pullups) && read();
  }
public:
  bool enabled=false, connected=false;
  uint16_t levels=0xFFFF;
  explicit Mcp23017Inputs(TwoWire &wire): bus(wire) {}
  void end() {
    if(started && connected)write16(0x14,offLevels);
    started=false; enabled=false; connected=false;
  }
  void begin(uint8_t addr, uint16_t pulls, bool busStarted=true, uint16_t outputMask=0, uint16_t inactiveLevels=0) {
    enabled=true; address=addr; outputs=outputMask; offLevels=inactiveLevels & outputs;
    pullups=pulls & 0x7F7F & ~outputs;
    started=busStarted;
    connected=started && configure(); lastPoll=millis();
  }
  bool setOutput(uint8_t pin, bool high) {
    if(pin>15 || !(outputs & (1u<<pin)) || !connected)return false;
    uint16_t next=high ? latch | (1u<<pin) : latch & ~(1u<<pin);
    if(!write16(0x14,next)){connected=false;return false;}
    latch=next;return true;
  }
  // Returns true only for a fresh valid sample. Retry a missing expander once
  // per second, with a full reconfiguration so power cycling restores pullups.
  bool poll() {
    if (!enabled || !started) return false;
    uint32_t now=millis();
    if (uint32_t(now-lastPoll) < (connected ? 5u : 1000u)) return false;
    lastPoll=now;
    connected=connected ? read() : configure();
    return connected;
  }
};
