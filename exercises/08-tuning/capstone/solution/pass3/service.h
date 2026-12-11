#pragma once

#include "activity.h"
#include "aggregate.h"
#include "counters.h"
#include "registry.h"
#include <string>

// The hot path: one batch of text in, the statistics and the counters updated.
class Service {
public:
  void process(const std::string& batch);

  Counters& counters() { return counters_; }
  const Aggregator& aggregator() const { return aggregator_; }
  const ActivityMap& activity() const { return activity_; }

private:
  DeviceRegistry registry_;
  Aggregator aggregator_;
  ActivityMap activity_;
  Counters counters_;
};
