// Exercise: Make it vectorize
//
// rms() computes the level of a block of raw ADC samples. The loop is as simple as a
// loop gets, and the compiler still processes one sample at a time.
//
// Ask the compiler why, and change as little as possible until it does not. The
// level it reports may differ in the last digits; nothing else may change.
//
//   g++-15     -fopt-info-vec-missed ...
//   clang++-22 -Rpass=loop-vectorize -Rpass-missed=loop-vectorize
//                  -Rpass-analysis=loop-vectorize ...

#include "adc.h"
#include <benchmark/benchmark.h>
#include <cmath>
#include <cstddef>
#include <random>
#include <span>
#include <vector>

[[gnu::noinline]] float rms(std::span<const float> raw)
{
  float sum = 0;
  for (std::size_t i = 0; i < raw.size(); ++i) {
    const float volts = to_volts(raw[i]);
    sum += volts * volts;
  }
  return std::sqrt(sum / static_cast<float>(raw.size()));
}

void block_level(benchmark::State& state)
{
  std::vector<float> raw(4096);
  std::mt19937 gen{42};
  for (float& value : raw) value = static_cast<float>(gen() % 4096);
  for (auto _ : state) {
    benchmark::DoNotOptimize(raw.data());
    benchmark::DoNotOptimize(rms(raw));
  }
}
BENCHMARK(block_level);
