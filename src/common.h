#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <cstdio>
#include <cassert>

using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using s8  = int8_t;
using s16 = int16_t;

template<typename T>
inline bool TestBit(T data, int position) {
    T mask = 1 << position;
    return (data & mask) != 0;
}

template<typename T>
inline T BitSet(T data, int position) {
    T mask = 1 << position;
    data |= mask;
    return data;
}

template<typename T>
inline T BitReset(T data, int position) {
    T mask = 1 << position;
    data &= ~mask;
    return data;
}

template<typename T>
inline T BitGetVal(T data, int position) {
    T mask = 1 << position;
    return (data & mask) ? 1 : 0;
}
