// Exercise: Statistics that slow everybody down
//
// Every worker thread decodes telemetry frames and reports each one to a shared Statistics
// object. A monitoring thread calls totals() about once a second to draw a dashboard, so the
// numbers it gets may be a few frames old, but every frame must be counted in the end.
//
// The decoding is independent work, and still four threads decode fewer frames per second
// than one. Change Statistics so that adding a thread adds throughput. Measure every step.
//
//   taskset -c 2-5 ./frame_stats
#include "frame_stats_measure.h"

#include <mutex>

class Statistics {
  std::mutex mutex_;
  Totals totals_{};
public:
  explicit Statistics(int /*threads*/) {}

  void record(int /*thread*/, std::uint32_t size)
  {
    const std::lock_guard lock(mutex_);
    ++totals_.frames;
    totals_.bytes += size;
    totals_.largest = std::max<std::uint64_t>(totals_.largest, size);
  }

  Totals totals()
  {
    const std::lock_guard lock(mutex_);
    return totals_;
  }
};

int main() { return measure_frame_stats<Statistics>(); }
