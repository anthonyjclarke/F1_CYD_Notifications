#pragma once
#include <cstddef>
#include <cstdint>

// Deterministic entropy substitute; this does not test the ESP32 hardware RNG.
static uint8_t fakeEntropy = 0;
inline void esp_fill_random(void* buffer, size_t length) {
    auto* bytes = static_cast<uint8_t*>(buffer);
    for (size_t i = 0; i < length; ++i) bytes[i] = fakeEntropy++;
}
