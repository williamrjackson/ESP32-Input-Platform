#pragma once
#ifdef TOUCH_PANEL
constexpr bool touchProfile=true;
constexpr int builtinRgbPin=40;
inline bool validPin(int p){return p==0 || (p>=43 && p<=46);}
inline bool bootPin(int p){return p==0 || p==45 || p==46;}
inline bool validI2cPins(int sda,int scl){return sda==38 && scl==39;}
#else
constexpr bool touchProfile=false;
constexpr int builtinRgbPin=48;
inline bool validPin(int p){return p>=1 && p<=13;}
inline bool bootPin(int p){return p==3;}
inline bool validI2cPins(int sda,int scl){return validPin(sda)&&validPin(scl)&&sda!=scl;}
#endif
