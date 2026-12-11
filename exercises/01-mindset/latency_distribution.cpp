// What "the latency of a lookup" looks like when every single lookup is timed.
//
// A table of one million calibration records. Most requests ask for a small set of busy
// channels, the rest for any channel. Writes one line per lookup to stdout, in
// nanoseconds, and a summary to stderr:   ./latency_distribution > lookups.csv

#include "latency_report.h"
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <print>
#include <random>
#include <unordered_map>
#include <vector>

struct calibration {
  double gain = 1.0;
  double offset = 0.0;
};

int main()
{
  constexpr std::uint32_t channels = 1'000'000;
  constexpr std::size_t lookups = 1'000'000;

  std::unordered_map<std::uint32_t, calibration> table;
  for (std::uint32_t id = 0; id < channels; ++id) table.emplace(id * 2654435761u, calibration{});

  // Nine requests out of ten go to one of 1000 busy channels.
  std::mt19937 gen{2026};
  std::bernoulli_distribution busy{0.9};
  std::uniform_int_distribution<std::uint32_t> busy_channel{0, 999};
  std::uniform_int_distribution<std::uint32_t> any_channel{0, channels - 1};
  std::vector<std::uint32_t> requests(lookups);
  for (auto& id : requests) id = (busy(gen) ? busy_channel(gen) : any_channel(gen)) * 2654435761u;

  std::vector<latency> timings;
  timings.reserve(lookups);
  double checksum = 0.0;
  for (const std::uint32_t id : requests) {
    const auto start = std::chrono::steady_clock::now();
    checksum += table.find(id)->second.gain;
    timings.push_back(std::chrono::steady_clock::now() - start);
  }

  for (const latency t : timings) std::println("{}", t.count());
  std::println(stderr, "checksum {}", checksum);
  print_summary(stderr, "lookup", timings);
}
