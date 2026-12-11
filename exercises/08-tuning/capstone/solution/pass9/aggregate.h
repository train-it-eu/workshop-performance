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
  // [0]: samples at or below the nominal value, [1]: samples above it, and by how much in total
  std::uint64_t side_count[2] = {0, 0};
  double side_excess[2] = {0.0, 0.0};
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
