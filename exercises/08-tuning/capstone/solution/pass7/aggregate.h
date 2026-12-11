#pragma once

#include "record.h"
#include <cstdint>
#include <limits>
#include <vector>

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
  explicit Aggregator(std::size_t keys) : stats_(keys) {}

  void add(std::uint32_t index, double nominal, double value);

  std::size_t size() const;   // the keys seen so far
  Stats total() const;

private:
  std::vector<Stats> stats_;   // indexed by DeviceRegistry::index_of()
};
