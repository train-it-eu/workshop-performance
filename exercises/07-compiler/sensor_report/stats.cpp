#include "record.h"
#include <algorithm>

void accumulate(report& into, const record& r)
{
  if (r.what == kind::error) {
    ++into.errors;
    return;
  }
  channel_stats& stats = into.channels[r.channel];
  ++stats.count;
  stats.sum += r.value;
  stats.min = std::min(stats.min, r.value);
  stats.max = std::max(stats.max, r.value);
}

std::uint64_t fingerprint(const report& r)
{
  std::uint64_t result = r.rejected * 31 + r.errors;
  for (const channel_stats& stats : r.channels)
    result = result * 1099511628211u + stats.count + static_cast<std::uint64_t>(stats.sum) +
             static_cast<std::uint64_t>(stats.min) + static_cast<std::uint64_t>(stats.max);
  return result;
}
