// Capstone: the telemetry service misses its requirement
// Solution, pass 7: the fading of the activity map can be vectorized: no member aliased by its own stores (the benchmark is the one of pass 1)
//
//   - the gateway's work (make_batch) is outside of the measured interval
//   - every batch is timed on its own, and the percentiles are reported, not the average
//   - the first batches warm the service up and are not counted
//   - the program checks the requirement and returns it as its exit code
//
//   telemetry [records per batch] [batches] [core of the service] [core of the publisher]

#include "affinity.h"
#include "collector.h"
#include "generate.h"
#include "publisher.h"
#include "service.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <print>
#include <vector>

namespace {

using clock = std::chrono::steady_clock;
using milliseconds = std::chrono::duration<double, std::milli>;

constexpr double required_p99_ms = 2.5;
constexpr std::size_t warm_up_batches = 20;

double percentile(const std::vector<double>& sorted, double p)
{
  const auto rank = static_cast<std::size_t>(p / 100.0 * static_cast<double>(sorted.size() - 1) + 0.5);
  return sorted[rank];
}

}  // namespace

int main(int argc, char* argv[])
{
  const std::size_t records = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 10'000;
  const std::size_t batches = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 500;
  const int service_core = argc > 3 ? std::atoi(argv[3]) : -1;
  const int publisher_core = argc > 4 ? std::atoi(argv[4]) : -1;

  pin_this_thread(service_core);
  auto service = std::make_unique<Service>();
  Collector collector;
  Publisher publisher(service->counters(), collector, std::chrono::milliseconds(10), publisher_core);
  std::mt19937_64 rng(42);

  std::vector<double> samples;
  samples.reserve(batches);
  for (std::size_t i = 0; i < warm_up_batches + batches; ++i) {
    const std::string batch = make_batch(rng, records);
    const auto start = clock::now();
    service->process(batch);
    const milliseconds elapsed = clock::now() - start;
    if (i >= warm_up_batches) samples.push_back(elapsed.count());
  }
  std::ranges::sort(samples);

  const Stats total = service->aggregator().total();
  std::println("{} records, {} keys, sum {:.1f}, above nominal {}, activity {}", total.count,
               service->aggregator().size(), total.sum, total.above, service->activity().total());
  const double p99 = percentile(samples, 99.0);
  std::println("per batch of {}: min {:.3f} ms, p50 {:.3f} ms, p99 {:.3f} ms, max {:.3f} ms", records,
               samples.front(), percentile(samples, 50.0), p99, samples.back());
  std::println("requirement: p99 < {} ms: {}", required_p99_ms, p99 < required_p99_ms ? "MET" : "MISSED");
  return p99 < required_p99_ms ? EXIT_SUCCESS : EXIT_FAILURE;
}
