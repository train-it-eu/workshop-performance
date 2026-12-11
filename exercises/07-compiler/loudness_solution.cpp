// Exercise: Make it vectorize
// Solution
//
// Two things stopped the vectorizer, and the compiler names both:
//   1. to_volts() was defined in another translation unit: a call it cannot see into.
//      The definition moved to the header (adc_solution.h).
//   2. the sum is a chain of float additions, and reordering them changes the rounding.
//      #pragma omp simd reduction() states that the order does not matter here.
//      (-fopenmp-simd enables the pragma, and nothing else of OpenMP.)

#include "adc_solution.h"
#include <benchmark/benchmark.h>
#include <cmath>
#include <cstddef>
#include <random>
#include <span>
#include <vector>

[[gnu::noinline]] float rms(std::span<const float> raw)
{
  float sum = 0;
#pragma omp simd reduction(+ : sum)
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
