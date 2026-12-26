#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#define PROGMEM
typedef bool boolean;
typedef uint8_t byte;
class __FlashStringHelper;
class String {
public:
    const char *c_str() const { return ""; }
    unsigned int length() const { return 0; }
};
#define radians(deg) ((deg) * 0.017453292519943295f)
