#pragma once
#include <vector>
using gpio_num_t=int;
constexpr int GPIO_MODE_OUTPUT=1;
inline std::vector<int> clearedPins;
inline int gpio_reset_pin(int pin){clearedPins.push_back(pin);return 0;}
inline int gpio_set_direction(int,int){return 0;}
inline int gpio_set_level(int,int){return 0;}
