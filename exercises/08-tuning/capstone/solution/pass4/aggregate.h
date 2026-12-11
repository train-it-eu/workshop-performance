#pragma once

#include "record.h"
#include <cstdint>
#include <limits>
#include <map>
#include <string>

// The statistics of one metric of one sensor.
struct Stats {
  std::uint64_t count = 0;
  double sum = 0.0;
  double min = std::numeric_limits<double>::max();
  double max = std::numeric_limits<double>::lowest();
  std::uint64_t above = 0;       // samples above the nominal value, and by how much in total
  double excess_above = 0.0;
  std::uint64_t below = 0;       // samples at or below it
  double excess_below = 0.0;
};

class Aggregator {
public:
  void add(const Record& record, const DeviceInfo& info, double value);

  std::size_t size() const { return stats_.size(); }
  Stats total() const;

private:
  std::map<std::string, Stats> stats_;
};
