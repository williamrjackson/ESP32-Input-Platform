#pragma once
#include <Wire.h>

// Input-only MCP23017 driver. Every transaction is checked: a failed read must
// never turn a disconnected board into apparent button presses. The shared
// Wire bus is owned by the application, not by any individual expander.
class Mcp23017Inputs {
  TwoWire &bus;
  uint8_t address = 0x20;
  uint16_t pullups = 0;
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
    // then restore fourteen inputs and hold the two reserved outputs low.
    return write8(0x05,0) && write8(0x0A,0) &&
      write16(0x14,0) && write16(0x00,0x7F7F) && write16(0x02,0) &&
      write16(0x04,0) && write16(0x0C,pullups) && read();
  }
public:
  bool enabled=false, connected=false;
  uint16_t levels=0xFFFF;
  explicit Mcp23017Inputs(TwoWire &wire): bus(wire) {}
  void end() {
    started=false; enabled=false; connected=false;
  }
  void begin(uint8_t addr, uint16_t pulls, bool busStarted=true) {
    enabled=true; address=addr; pullups=pulls & 0x7F7F;
    started=busStarted;
    connected=started && configure(); lastPoll=millis();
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
