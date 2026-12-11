#include "programs.h"
#include <array>

// The number of readings above the alarm limit, counted per channel.
std::uint64_t alarms(std::span<const record> records, int passes)
{
  constexpr std::uint16_t limit = 500;
  std::array<std::uint64_t, 16> per_channel{};
  for (int pass = 0; pass < passes; ++pass) {
    for (const record& r : records) {
      if (r.value >= limit) ++per_channel[r.channel];
    }
  }
  std::uint64_t result = 0;
  for (const std::uint64_t count : per_channel) result = result * 31 + count;
  return result;
}
