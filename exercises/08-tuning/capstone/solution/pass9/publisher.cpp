#include "publisher.h"
#include "affinity.h"
#include <format>

Publisher::Publisher(Counters& counters, Collector& collector, std::chrono::milliseconds period, int core)
    : counters_(counters),
      collector_(collector),
      period_(period),
      core_(core),
      thread_([this](std::stop_token stop) { run(stop); })
{
}

void Publisher::run(std::stop_token stop)
{
  pin_this_thread(core_);
  auto next = std::chrono::steady_clock::now() + period_;
  // The snapshot must leave on time, so the publisher does not sleep: it polls the clock.
  while (!stop.stop_requested()) {
    ++counters_.publisher_polls;
    if (std::chrono::steady_clock::now() < next) continue;

    std::uint64_t records = 0;
    std::uint64_t above_nominal = 0;
    {
      std::lock_guard lock(counters_.mutex);   // held for two loads, not for a network round trip
      records = counters_.records;
      above_nominal = counters_.above_nominal;
    }
    collector_.send(std::format("records={} above_nominal={} polls={}", records, above_nominal,
                                counters_.publisher_polls.load()));
    next += period_;
  }
}
