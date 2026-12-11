#pragma once

#include "activity.h"
#include "aggregate.h"
#include "counters.h"
#include "registry.h"
#include <string_view>
#include <vector>

// The hot path: one batch of text in, the statistics and the counters updated.
class Service {
public:
  void process(std::string_view batch);

  Counters& counters() { return counters_; }
  const Aggregator& aggregator() const { return aggregator_; }
  const ActivityMap& activity() const { return activity_; }

private:
  DeviceRegistry registry_;
  Aggregator aggregator_{registry_.size()};
  ActivityMap activity_;
  Counters counters_;
  std::vector<Record> records_;   // reused by every batch
};
