// Capstone: the telemetry service misses its requirement
//
// The service receives batches of sensor records as text, parses them, looks every sensor up,
// keeps statistics per sensor and metric, and a map of recent activity. A second thread
// publishes its counters.
//
// The requirement: a batch of 10 000 records is processed in less than 2.5 ms at the 99th
// percentile, on one core.
//
// Run the whole loop: state the requirement as something this program can check, measure,
// locate, classify, change one thing, measure again. Keep a table of what every change gave.
// The totals the program prints for a given number of batches must not change.
//
//   telemetry [records per batch] [batches] [core of the service] [core of the publisher]

#include "affinity.h"
#include "collector.h"
#include "generate.h"
#include "publisher.h"
#include "service.h"
#include <chrono>
#include <cstdlib>
#include <memory>
#include <print>

int main(int argc, char* argv[])
{
  const std::size_t records = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 10'000;
  const std::size_t batches = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 200;
  const int service_core = argc > 3 ? std::atoi(argv[3]) : -1;
  const int publisher_core = argc > 4 ? std::atoi(argv[4]) : -1;

  pin_this_thread(service_core);
  auto service = std::make_unique<Service>();
  Collector collector;
  Publisher publisher(service->counters(), collector, std::chrono::milliseconds(10), publisher_core);
  std::mt19937_64 rng(42);

  const auto start = std::chrono::steady_clock::now();
  for (std::size_t i = 0; i < batches; ++i) {
    const std::string batch = make_batch(rng, records);
    service->process(batch);
  }
  const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;

  const Stats total = service->aggregator().total();
  std::println("{} records, {} keys, sum {:.1f}, above nominal {}, activity {}", total.count,
               service->aggregator().size(), total.sum, total.above, service->activity().total());
  std::println("average per batch: {:.3f} ms", elapsed.count() / static_cast<double>(batches));
}
