#pragma once
#include <stdlib.h>
constexpr int MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2;
inline bool failAllocation=false;
inline void *heap_caps_malloc(size_t size,int){return failAllocation?nullptr:malloc(size);}
