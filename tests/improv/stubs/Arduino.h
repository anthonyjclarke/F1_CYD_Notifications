#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>

extern uint32_t fakeMillis;
inline uint32_t millis() { return fakeMillis; }
inline void delay(uint32_t ms) { fakeMillis += ms; }
