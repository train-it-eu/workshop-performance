// Four small kernels, compiled once per set of flags into a namespace of their own.

#include "flag_kernels.h"
#include <algorithm>

namespace FLAGS_VARIANT {

// Library algorithm, lambda, accessor: fast only when all of it is inlined.
std::size_t count_in_range(const std::vector<reading>& readings, double low, double high)
{
  return static_cast<std::size_t>(std::ranges::count_if(readings, [=](const reading& r) {
    return r.celsius() >= low && r.celsius() <= high;
  }));
}

// A loop over contiguous floats: the vectorizer's home ground.
void apply_gain(std::span<float> samples, float gain)
{
  for (float& sample : samples) sample *= gain;
}

// Branchy text processing: the sum of the comma-separated numbers of a line.
std::uint64_t sum_fields(std::string_view line)
{
  std::uint64_t sum = 0, field = 0;
  for (const char c : line) {
    if (c == ',') {
      sum += field;
      field = 0;
    }
    else if (c >= '0' && c <= '9') {
      field = field * 10 + static_cast<std::uint64_t>(c - '0');
    }
  }
  return sum + field;
}

// A loop that is usually short: a window of a handful of samples.
std::int64_t sum_window(std::span<const std::int32_t> window)
{
  std::int64_t sum = 0;
  for (const std::int32_t value : window) sum += value;
  return sum;
}

}  // namespace FLAGS_VARIANT
