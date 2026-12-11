// Exercise: Is the deadline met?
//
// A data logger stores every sample an acquisition card delivers. The card delivers
// 100 000 samples a second, so a sample has to be stored within 10 microseconds: one
// that takes longer delays the next one, and the card drops data.
//
// The program records how long storing each sample took and reports the result.
// According to the report the logger is several hundred times faster than it has to be.
//
// Decide whether the requirement is met. If it is not, find out which samples miss the
// deadline and why, and fix the logger. latency_report.h has what you need to look at
// the samples.

#include "latency_report.h"
#include <chrono>
#include <cstdint>
#include <numeric>
#include <print>
#include <vector>

struct sample {
  std::uint64_t timestamp;
  std::uint32_t channel;
  float value;
};

class logger {
  std::vector<sample> samples_;
public:
  void store(const sample& s) { samples_.push_back(s); }
  [[nodiscard]] std::size_t size() const { return samples_.size(); }
};

int main()
{
  constexpr std::size_t count = 4'000'000;  // 40 seconds of data
  constexpr latency deadline = std::chrono::microseconds{10};

  std::vector<latency> timings;  // the i-th entry belongs to the i-th sample
  timings.reserve(count);

  logger log;
  for (std::size_t i = 0; i < count; ++i) {
    const sample s{.timestamp = i * 10, .channel = static_cast<std::uint32_t>(i % 16), .value = 0.5f};
    const auto start = std::chrono::steady_clock::now();
    log.store(s);
    timings.push_back(std::chrono::steady_clock::now() - start);
  }

  const latency mean = std::reduce(timings.begin(), timings.end()) / static_cast<long>(timings.size());
  std::println("{} samples stored, {} on average, the deadline is {}", log.size(), mean, deadline);
}
