#include "aggregate.h"
#include "parse.h"
#include <algorithm>

void Aggregator::add(const Record& record, const DeviceInfo& info, double value)
{
  std::string key = info.site + "/" + std::string(record.device) + "/" + to_string(record.metric);
  Stats& stats = stats_[key];
  ++stats.count;
  stats.sum += value;
  stats.min = std::min(stats.min, value);
  stats.max = std::max(stats.max, value);
  if (value > info.nominal) {
    ++stats.above;
    stats.excess_above += value - info.nominal;
  }
  else {
    ++stats.below;
    stats.excess_below += info.nominal - value;
  }
}

Stats Aggregator::total() const
{
  Stats result;
  for (const auto& entry : stats_) {
    result.count += entry.second.count;
    result.sum += entry.second.sum;
    result.min = std::min(result.min, entry.second.min);
    result.max = std::max(result.max, entry.second.max);
    result.above += entry.second.above;
    result.excess_above += entry.second.excess_above;
    result.below += entry.second.below;
    result.excess_below += entry.second.excess_below;
  }
  return result;
}
