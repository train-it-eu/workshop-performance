#include "programs.h"

// A fingerprint of the whole stream, to detect that two gateways delivered the same readings.
std::uint64_t fingerprint(std::span<const record> records, int passes)
{
  std::uint64_t hash = 0xcbf29ce484222325u;
  for (int pass = 0; pass < passes; ++pass) {
    for (const record& r : records) {
      hash = (hash ^ r.value) * 0x100000001b3u;
    }
  }
  return hash;
}
