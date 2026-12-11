// Exercise: The benchmark and the field disagree
// Solution

#include "signal.h"
#include <benchmark/benchmark.h>
#include <algorithm>

enum class order { as_recorded, sorted };

template<order Order>
void bursts(benchmark::State& state)
{
  // The benchmark replays one recording again and again. A short one is replayed so often
  // that the branch predictor learns it by heart: sweep the length to see where that ends.
  auto samples = record_noise(static_cast<std::size_t>(state.range(0)));

  // The control experiment: the same samples, so the same memory and the same amount of work,
  // in an order that makes every branch predictable at any length.
  if (Order == order::sorted) std::ranges::sort(samples);

  for (auto _ : state) {
    benchmark::DoNotOptimize(samples.data());
    benchmark::DoNotOptimize(find_bursts(samples, 300, 700));
  }
  state.counters["per_sample"] =
    benchmark::Counter(static_cast<double>(state.iterations() * state.range(0)),
                       benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}
BENCHMARK(bursts<order::as_recorded>)->RangeMultiplier(4)->Range(256, 1 << 22);
BENCHMARK(bursts<order::sorted>)->RangeMultiplier(4)->Range(256, 1 << 22);
