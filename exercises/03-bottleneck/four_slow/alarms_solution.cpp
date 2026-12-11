#include "programs.h"
#include <array>

// Solution: the loop was limited by a branch the predictor could not learn: on random readings
// the comparison goes either way with the same probability.
// The condition is now a number that is added, so there is nothing to predict.
std::uint64_t alarms(std::span<const record> records, int passes)
{
  constexpr std::uint16_t limit = 500;
  std::array<std::uint64_t, 16> per_channel{};
  for (int pass = 0; pass < passes; ++pass) {
    for (const record& r : records) {
      per_channel[r.channel] += (r.value >= limit);
    }
  }
  std::uint64_t result = 0;
  for (const std::uint64_t count : per_channel) result = result * 31 + count;
  return result;
}
