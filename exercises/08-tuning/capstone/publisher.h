#pragma once

#include "collector.h"
#include "counters.h"
#include <chrono>
#include <thread>

// Publishes a snapshot of the counters every `period`, from its own thread.
class Publisher {
public:
  Publisher(Counters& counters, Collector& collector, std::chrono::milliseconds period, int core);

private:
  void run(std::stop_token stop);

  Counters& counters_;
  Collector& collector_;
  std::chrono::milliseconds period_;
  int core_;
  std::jthread thread_;   // the last member: it starts when everything above exists
};
