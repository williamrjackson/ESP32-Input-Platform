#pragma once
#include <stdint.h>
// Full quadrature cycles; reversing/bouncing transitions cancel each other.
struct Decoder {
  uint8_t previous = 3;
  int accumulator = 0;
  void reset(uint8_t state) { previous = state; accumulator = 0; }
  int update(uint8_t state, int steps) {
    static const int8_t table[16] = {0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
    if ((previous ^ state) == 3) { accumulator = 0; previous = state; return 0; }
    accumulator += table[(previous << 2) | state]; previous = state;
    if (accumulator >= steps) { accumulator = 0; return 1; }
    if (accumulator <= -steps) { accumulator = 0; return -1; }
    return 0;
  }
};
