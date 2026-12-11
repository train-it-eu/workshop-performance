// Exercise: Is the deadline met?
// Solution

#include "latency_report.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <numeric>
#include <print>
#include <string_view>
#include <vector>

struct sample {
  std::uint64_t timestamp;
  std::uint32_t channel;
  float value;
};

// Before: the vector grows while the samples arrive.
class growing_logger {
  std::vector<sample> samples_;
public:
  explicit growing_logger(std::size_t) {}
  void store(const sample& s) { samples_.push_back(s); }
  [[nodiscard]] std::size_t size() const { return samples_.size(); }
};

// After: the memory for the whole recording is taken, and touched, before the first sample
// arrives. No call of store() ever has to move the samples recorded so far.
class logger {
  std::vector<sample> samples_;
public:
  explicit logger(std::size_t capacity)
  {
    samples_.resize(capacity);
    samples_.clear();
  }
  void store(const sample& s) { samples_.push_back(s); }
  [[nodiscard]] std::size_t size() const { return samples_.size(); }
};

template<typename Logger>
void run(std::string_view title)
{
  constexpr std::size_t count = 4'000'000;
  constexpr latency deadline = std::chrono::microseconds{10};

  std::vector<latency> timings;
  timings.reserve(count);

  Logger log{count};
  for (std::size_t i = 0; i < count; ++i) {
    const sample s{.timestamp = i * 10, .channel = static_cast<std::uint32_t>(i % 16), .value = 0.5f};
    const auto start = std::chrono::steady_clock::now();
    log.store(s);
    timings.push_back(std::chrono::steady_clock::now() - start);
  }

  // A deadline is about the slowest sample, so the report shows the tail and the maximum...
  std::println("--- {}", title);
  print_summary("store()", timings);
  std::println("{} of {} samples missed the deadline of {}", std::ranges::count_if(timings, [&](latency t) {
    return t > deadline;
  }), log.size(), deadline);

  // ...and which samples were the slowest: their numbers say what they have in common.
  std::vector<std::size_t> slowest(count);
  std::iota(slowest.begin(), slowest.end(), std::size_t{0});
  std::ranges::partial_sort(slowest, slowest.begin() + 8, std::greater{}, [&](std::size_t i) { return timings[i]; });
  for (std::size_t i = 0; i < 8; ++i)
    std::println("  sample {:>8} took {:>10}", slowest[i], timings[slowest[i]]);
}

int main()
{
  run<growing_logger>("before");
  run<logger>("after");
}
