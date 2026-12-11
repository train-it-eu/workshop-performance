#include "aggregate.h"
#include <algorithm>
#include <cmath>

void Aggregator::add(std::uint32_t index, double nominal, double value)
{
  Stats& stats = stats_[index];
  ++stats.count;
  stats.sum += value;
  stats.min = std::min(stats.min, value);
  stats.max = std::max(stats.max, value);
  const std::size_t side = value > nominal;   // an index, not a branch
  ++stats.side_count[side];
  stats.side_excess[side] += std::abs(value - nominal);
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
    for (std::size_t side = 0; side < 2; ++side) {
      result.side_count[side] += stats.side_count[side];
      result.side_excess[side] += stats.side_excess[side];
    }
  }
  return result;
}
