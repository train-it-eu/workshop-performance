// Times every single call of a checksum over a 16 KiB frame and writes the samples out,
// one per line, in nanoseconds. A summary goes to stderr.
//
//   ./timing_samples plain > plain.csv
//   ./timing_samples unrolled > unrolled.csv

#include "checksum.h"
#include "latency_report.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <print>
#include <random>
#include <string_view>
#include <vector>

volatile std::uint32_t sink;

template<auto Checksum>
std::vector<latency> collect(std::size_t count)
{
  std::vector<std::uint8_t> frame(16 * 1024);
  std::mt19937 gen{42};
  std::ranges::generate(frame, [&] { return static_cast<std::uint8_t>(gen()); });

  std::vector<latency> samples;
  samples.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    const auto start = std::chrono::steady_clock::now();
    sink = Checksum(frame);
    samples.push_back(std::chrono::steady_clock::now() - start);
  }
  return samples;
}

int main(int argc, char* argv[])
{
  const std::string_view which = argc > 1 ? argv[1] : "plain";
  const std::size_t count = 200'000;
  const auto samples = which == "unrolled" ? collect<checksum_unrolled>(count) : collect<checksum>(count);
  for (const latency sample : samples) std::println("{}", sample.count());

  std::vector<latency> copy = samples;
  std::ranges::sort(copy);
  std::println(stderr, "min {}  median {}  p99 {}  p99.9 {}  max {}", copy.front(), percentile(copy, 0.5),
               percentile(copy, 0.99), percentile(copy, 0.999), copy.back());
}
