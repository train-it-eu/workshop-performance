#include "aggregate.h"
#include <algorithm>

void Aggregator::add(std::uint32_t index, double nominal, double value)
{
  Stats& stats = stats_[index];
  ++stats.count;
  stats.sum += value;
  stats.min = std::min(stats.min, value);
  stats.max = std::max(stats.max, value);
  if (value > nominal) {
    ++stats.above;
    stats.excess_above += value - nominal;
  }
  else {
    ++stats.below;
    stats.excess_below += nominal - value;
  }
}

std::size_t Aggregator::size() const
{
  return static_cast<std::size_t>(std::ranges::count_if(stats_, [](const Stats& s) { return s.count != 0; }));
}

Stats Aggregator::total() const
{
  Stats result;
  for (const Stats& stats : stats_) {
    result.count += stats.count;
    result.sum += stats.sum;
    result.min = std::min(result.min, stats.min);
    result.max = std::max(result.max, stats.max);
    result.above += stats.above;
    result.excess_above += stats.excess_above;
    result.below += stats.below;
    result.excess_below += stats.excess_below;
  }
  return result;
}
