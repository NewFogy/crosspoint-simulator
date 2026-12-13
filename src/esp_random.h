#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>

// Truly random, like the hardware, unless CROSSPOINT_SIM_RANDOM_SEED=<number>
// is set: then the numbers repeat from run to run, so a screenshot with a
// random value on it can be compared with a stored image.
inline uint32_t esp_random() {
  static std::mt19937 *seeded = []() -> std::mt19937 * {
    const char *seed = std::getenv("CROSSPOINT_SIM_RANDOM_SEED");
    return seed && *seed ? new std::mt19937(static_cast<uint32_t>(
                               std::strtoul(seed, nullptr, 10)))
                         : nullptr;
  }();
  return seeded ? static_cast<uint32_t>((*seeded)()) : std::random_device{}();
}

inline void esp_fill_random(void *buffer, size_t length) {
  auto *out = static_cast<uint8_t *>(buffer);
  while (length) {
    const uint32_t value = esp_random();
    const size_t count = length < sizeof(value) ? length : sizeof(value);
    std::memcpy(out, &value, count);
    out += count;
    length -= count;
  }
}
