// Inlining: what a call across a translation unit costs, what the attributes do,
// and where the code of a rare path should live.

#include "calibration.h"
#include <benchmark/benchmark.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <numeric>
#include <span>
#include <string>
#include <vector>

// --- a call the compiler cannot see into, and the same function from a header
[[gnu::noinline]] float average_volts(std::span<const float> raw)
{
  float sum = 0;
  for (const float value : raw) sum += calibrate(value);
  return sum / static_cast<float>(raw.size());
}

[[gnu::noinline]] float average_volts_inline(std::span<const float> raw)
{
  float sum = 0;
  for (const float value : raw) sum += calibrate_inline(value);
  return sum / static_cast<float>(raw.size());
}

// --- a rare path: written inside the hot function, or kept out of line
// A block of samples is appended one value at a time; a full block is rare, and
// closing it (statistics, a line for the journal) is a lot of code.
struct block_summary {
  float min, max, mean;
};

std::vector<std::string> journal;

class sample_block {
  std::array<float, 4096> samples_;
  std::size_t size_ = 0;
public:
  void append(float value)
  {
    if (size_ == samples_.size()) {
      const auto [low, high] = std::ranges::minmax(samples_);
      const float mean = std::reduce(samples_.begin(), samples_.end()) / 4096.0f;
      journal.push_back(std::format("block closed: min {} max {} mean {}", low, high, mean));
      if (journal.size() > 16) journal.erase(journal.begin());
      size_ = 0;
    }
    samples_[size_++] = value;
  }
};

class sample_block_cold {
  std::array<float, 4096> samples_;
  std::size_t size_ = 0;

  [[gnu::cold, gnu::noinline]] void close()
  {
    const auto [low, high] = std::ranges::minmax(samples_);
    const float mean = std::reduce(samples_.begin(), samples_.end()) / 4096.0f;
    journal.push_back(std::format("block closed: min {} max {} mean {}", low, high, mean));
    if (journal.size() > 16) journal.erase(journal.begin());
    size_ = 0;
  }
public:
  void append(float value)
  {
    if (size_ == samples_.size()) close();
    samples_[size_++] = value;
  }
};

template<typename Block>
[[gnu::noinline]] void record(Block& block, std::span<const float> raw)
{
  for (const float value : raw) block.append(calibrate_inline(value));
}

// --- the benchmarks
template<auto Function>
void over_buffer(benchmark::State& state)
{
  std::vector<float> raw(4096, 2000.0f);
  for (auto _ : state) {
    benchmark::DoNotOptimize(raw.data());
    benchmark::DoNotOptimize(Function(raw));
  }
}
BENCHMARK(over_buffer<average_volts>);
BENCHMARK(over_buffer<average_volts_inline>);

template<typename Block>
void record_samples(benchmark::State& state)
{
  std::vector<float> raw(1000, 2000.0f);
  Block block;
  for (auto _ : state) {
    benchmark::DoNotOptimize(raw.data());
    record(block, raw);
    benchmark::DoNotOptimize(&block);
  }
}
BENCHMARK(record_samples<sample_block>);
BENCHMARK(record_samples<sample_block_cold>);
