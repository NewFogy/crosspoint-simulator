// esp_random() is the real hardware random source on the device. In the
// simulator it is random too, unless CROSSPOINT_SIM_RANDOM_SEED is set: then
// the numbers repeat, so a screenshot that shows a random value (the hotspot
// password) can be compared with a stored image.
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "esp_random.h"

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                     \
      std::abort();                                                            \
    }                                                                          \
  } while (0)

namespace {
std::vector<uint32_t> draw(int count) {
  std::vector<uint32_t> values;
  for (int i = 0; i < count; ++i)
    values.push_back(esp_random());
  return values;
}
} // namespace

int main(int argc, char **argv) {
  // The same program is run twice by run-random-seed.sh with the same seed, and
  // once with none.
  const auto first = draw(8);
  for (uint32_t value : first)
    std::printf("%u\n", value);
  CHECK(argc >= 1);
  return 0;
}
