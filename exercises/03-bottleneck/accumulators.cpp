// One accumulator: the loop chapter 3 runs through llvm-mca.
//
// total() adds up one block of sensor samples. The block fits in the L1 cache, the loop has no
// branch to mispredict and no call, and still the core is mostly idle while it runs: every
// addition waits for the previous one. Chapter 4 breaks the chain (accumulators_solution.cpp).

#include "samples.h"
#include <benchmark/benchmark.h>
#include <span>

double total(std::span<const double> samples)
{
  double sum = 0.0;
  for (const double s : samples) {
    sum += s;
  }
  return sum;
}

void sum_samples(benchmark::State& state)
{
  const auto samples = make_samples(4096);
  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(total(samples));
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(samples.size()));
}
BENCHMARK(sum_samples);
